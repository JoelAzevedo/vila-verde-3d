#include "people.h"

#include "osm.h"

namespace vv {

quat turnAbout(vec3 a, float angle) {
    const float s = std::sin(angle / 2);
    return {a.x * s, a.y * s, a.z * s, std::cos(angle / 2)};
}
quat turnFrom(vec3 a, vec3 b) {
    a = normalize(a);
    b = normalize(b);
    const vec3 c = cross(a, b);
    const float w = 1 + dot(a, b), l = std::sqrt(dot(c, c) + w * w);
    return l < 1e-5f ? quat() : quat{c.x / l, c.y / l, c.z / l, w / l};
}

quat turnTo(vec3 x, vec3 y) {
    const vec3 z = cross(x, y);
    const float m[3][3] = {{x.x, y.x, z.x}, {x.y, y.y, z.y}, {x.z, y.z, z.z}}, all = m[0][0] + m[1][1] + m[2][2];
    if (all > 0) {
        const float s = std::sqrt(all + 1) * 2;
        return {(m[2][1] - m[1][2]) / s, (m[0][2] - m[2][0]) / s, (m[1][0] - m[0][1]) / s, s / 4};
    }
    const int i = m[0][0] > m[1][1] ? (m[0][0] > m[2][2] ? 0 : 2) : (m[1][1] > m[2][2] ? 1 : 2), j = (i + 1) % 3,
              k = (i + 2) % 3;
    const float s = std::sqrt(std::max(m[i][i] - m[j][j] - m[k][k] + 1, 1e-9f)) * 2;
    float q[3];
    q[i] = s / 4;
    q[j] = (m[i][j] + m[j][i]) / s;
    q[k] = (m[i][k] + m[k][i]) / s;
    return {q[0], q[1], q[2], (m[k][j] - m[j][k]) / s};
}

namespace {
struct Reader {
    const std::string& s;
    size_t at = 0;
    bool ok = true;
    template <class T>
    T one() {
        T v{};
        some(&v, sizeof v);
        return v;
    }
    void some(void* to, size_t n) {
        if (at + n > s.size()) ok = false;
        if (!ok) return;
        std::memcpy(to, s.data() + at, n);
        at += n;
    }
    // Columns of whole numbers, kept as the steps from row to row: all low bytes, then all high ones.
    template <class T>
    void columns(size_t rows, size_t n, size_t bytes, T put) {
        const size_t all = rows * n;
        if (at + all * bytes > s.size()) ok = false;
        if (!ok) return;
        const uint8_t* q = reinterpret_cast<const uint8_t*>(s.data()) + at;
        for (size_t c = 0; c < n; c++) {
            uint32_t v = 0;
            for (size_t r = 0; r < rows; r++) {
                const size_t k = c * rows + r;
                v += q[k] + (bytes > 1 ? uint32_t(q[all + k]) << 8 : 0);
                put(r, c, v);
            }
        }
        at += all * bytes;
    }
};
}  // namespace

bool People::load(std::string& err) {
    bool there = false;
    const std::string file = findData("people.bin"), s = file.empty() ? "" : readFile(file, &there);
    Reader in{s};
    in.ok = there;
    char head[4] = {};
    in.some(head, 4);
    const uint32_t n = in.one<uint32_t>(), m = in.one<uint32_t>(), all = in.one<uint32_t>(), known = in.one<uint32_t>();
    if (!in.ok || std::memcmp(head, "VVP2", 4) != 0 || n != uint32_t(FIGURES) || m > 200 || all != uint32_t(BONES) ||
        known != uint32_t(RECORDED)) {
        err = "data/people.bin is missing or damaged";
        return false;
    }
    uint8_t over[BONES];
    in.some(over, sizeof over);
    clips.assign(m, {});
    for (Clip& c : clips) {
        c.woman = in.one<uint8_t>() != 0;
        c.move = std::min<int>(in.one<uint8_t>(), MOVES - 1);
        c.pictures = in.one<uint16_t>();
        c.seconds = in.one<float>();
        c.way = in.one<float>();
        c.leg = in.one<float>();
        const size_t k = size_t(c.pictures);
        c.hips.resize(k * 3);
        c.turns.resize(k * RECORDED * 4);
        in.columns(k, 3, 2, [&](size_t r, size_t i, uint32_t v) { c.hips[r * 3 + i] = int16_t(v); });
        in.columns(k, RECORDED * 4, 2,
                   [&](size_t r, size_t i, uint32_t v) { c.turns[r * RECORDED * 4 + i] = int16_t(v); });
        kinds[c.woman][c.move].push_back(int(&c - clips.data()));
    }
    figures.assign(n, {});
    for (Figure& f : figures) {
        f.woman = in.one<uint8_t>() != 0;
        f.child = in.one<uint8_t>() != 0;
        f.who = in.one<uint16_t>();
        f.height = in.one<float>();
        f.leg = in.one<float>();
        f.ground = in.one<float>();
        in.some(f.mean, sizeof f.mean);
        in.some(f.pivot, sizeof f.pivot);
        in.some(f.rest, sizeof f.rest);
        for (size_t b = 1; b < RECORDED && in.ok; b++) {
            const size_t o = std::min<size_t>(over[b], b - 1);
            f.along[b] = f.rest[o].back() * (f.pivot[b] - f.pivot[o]);
        }
        for (size_t l = 0; l < 3; l++) {
            const uint32_t V = in.one<uint32_t>(), T = in.one<uint32_t>();
            f.solid[l] = in.one<uint32_t>() * 3;
            if (!in.ok || V > 65535 || size_t(V) + T > s.size()) {
                err = "data/people.bin is damaged";
                return false;
            }
            auto& v = f.v[l];
            v.assign(V, {});
            f.i[l].resize(size_t(T) * 3);
            in.columns(V, 3, 2, [&](size_t r, size_t c, uint32_t x) { v[r].p[c] = int16_t(x); });
            in.columns(V, 3, 1, [&](size_t r, size_t c, uint32_t x) { v[r].n[c] = int8_t(x); });
            in.columns(V, 2, 2, [&](size_t r, size_t c, uint32_t x) { v[r].uv[c] = uint16_t(x); });
            in.columns(V, 1, 1, [&](size_t r, size_t, uint32_t x) { v[r].part = uint8_t(x); });
            in.columns(V, 4, 1, [&](size_t r, size_t c, uint32_t x) { v[r].bone[c] = uint8_t(x); });
            in.columns(V, 4, 1, [&](size_t r, size_t c, uint32_t x) { v[r].weight[c] = uint8_t(x); });
            in.columns(T, 3, 2, [&](size_t r, size_t c, uint32_t x) { f.i[l][r * 3 + c] = uint16_t(x); });
        }
    }
    if (!in.ok) err = "data/people.bin is damaged";
    return in.ok;
}

namespace {
constexpr int OVER[RECORDED] = {-1,       B_PELVIS, B_SPINE,  B_SPINE1,   B_SPINE2, B_NECK,   B_SPINE2, B_COLLAR_L,
                                B_ARM_L,  B_FORE_L, B_SPINE2, B_COLLAR_R, B_ARM_R,  B_FORE_R, B_PELVIS, B_THIGH_L,
                                B_CALF_L, B_FOOT_L, B_PELVIS, B_THIGH_R,  B_CALF_R, B_FOOT_R};
struct Spot {  // between two pictures of a recording
    const Clip& c;
    size_t a, b;
    float t;
    Spot(const Clip& clip, float at) : c(clip) {
        const float x = (at - std::floor(at)) * float(c.pictures);
        a = std::min(size_t(x), size_t(c.pictures - 1));
        b = (a + 1) % size_t(c.pictures);
        t = x - float(a);
    }
    vec3 hips(float size) const {
        const int16_t *p = &c.hips[a * 3], *q = &c.hips[b * 3];
        auto v = [&](int k) { return lerp(p[k], q[k], t) / 8192 * size / c.leg; };
        return {v(0), v(1), v(2)};
    }
    void add(quat& to, size_t bone, float w) const {
        const int16_t *p = &c.turns[(a * RECORDED + bone) * 4], *q = &c.turns[(b * RECORDED + bone) * 4];
        const float d = float(p[0]) * q[0] + float(p[1]) * q[1] + float(p[2]) * q[2] + float(p[3]) * q[3],
                    e = (d < 0 ? -t : t) / 8191, f = (1 - t) / 8191;
        const quat r{p[0] * f + q[0] * e, p[1] * f + q[1] * e, p[2] * f + q[2] * e, p[3] * f + q[3] * e};
        if (r.x * to.x + r.y * to.y + r.z * to.z + r.w * to.w < 0) w = -w;
        to.x += r.x * w;
        to.y += r.y * w;
        to.z += r.z * w;
        to.w += r.w * w;
    }
};
quat whole(quat q) {
    const float l = 1 / std::sqrt(std::max(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w, 1e-12f));
    return {q.x * l, q.y * l, q.z * l, q.w * l};
}
struct Body {
    quat q[RECORDED];
    vec3 p[RECORDED];
    const Figure& f;
    explicit Body(const Figure& figure) : f(figure) {}
    void hang(size_t b) { p[b] = p[size_t(OVER[b])] + q[size_t(OVER[b])] * f.along[b]; }
    // Bends a limb, whose second bone is the next and whose end the one after, so that the end comes to a place.
    void reach(size_t b, vec3 to) {
        const vec3 a = p[b], k = p[b + 1], e = p[b + 2];
        const float l1 = length(k - a), l2 = length(e - k),
                    d = clampv(length(to - a), std::fabs(l1 - l2) + .01f, l1 + l2 - .002f);
        const vec3 way = normalize(to - a), old = normalize(e - a);
        vec3 out = k - a - old * dot(k - a, old);  // the knee or the elbow points where it did
        const quat r = turnFrom(old, way);
        out = r * out;
        out = normalize(out - way * dot(out, way));
        const float x = (d * d + l1 * l1 - l2 * l2) / (2 * d), y = std::sqrt(std::max(l1 * l1 - x * x, 0.f));
        const vec3 k2 = a + way * x + out * y, e2 = a + way * d;
        q[b] = turnFrom(k - a, k2 - a) * q[b];
        q[b + 1] = turnFrom(e - k, e2 - k2) * q[b + 1];
        p[b + 1] = k2;
        p[b + 2] = e2;
    }
};
}  // namespace

void People::pose(const Figure& f, const Pose& w, float* to) const {
    Body o(f);
    const Spot now(clips[size_t(w.now.clip)], w.now.at), next(clips[size_t(w.next.clip)], w.next.at),
        arms(clips[size_t(w.arms.clip)], w.arms.at);
    const bool two = w.over > .001f, three = w.busy > .001f;
    const vec3 X(1, 0, 0), Y(0, 1, 0);
    o.p[B_PELVIS] = now.hips(f.leg);
    if (two) o.p[B_PELVIS] = mix(o.p[B_PELVIS], next.hips(f.leg), w.over);
    o.p[B_PELVIS].y += f.ground;
    if (w.seat > 0) o.p[B_PELVIS].y += w.seat - .46f * f.leg / clips[size_t(w.now.clip)].leg;
    if (w.drives) o.p[B_PELVIS] = {0, 0, 0};  // the seat of a car is measured at the hips
    for (size_t b = 0; b < RECORDED; b++) {
        const bool upper = b >= B_SPINE1 && b < B_THIGH_L;
        const float third = three && upper ? w.busy : 0;
        quat r{0, 0, 0, 0};
        if (third < 1) {
            now.add(r, b, (1 - third) * (two ? 1 - w.over : 1));
            if (two) next.add(r, b, (1 - third) * w.over);
        }
        if (third > 0) arms.add(r, b, third);
        r = whole(r);
        if (b) {
            const size_t k = size_t(OVER[b]);
            o.hang(b);
            r = o.q[k] * r;
        }
        // on top of what was recorded: an old back, and where they look
        if (w.stoop != 0) {
            const float s = b == B_SPINE1 ? .45f : b == B_SPINE2 ? .55f : b == B_NECK ? -.35f : b == B_HEAD ? -.35f : 0;
            if (s != 0) r = turnAbout(X, w.stoop * s) * r;
        }
        if (b == B_NECK || b == B_HEAD)
            r = turnAbout(Y, w.look * (b == B_NECK ? .4f : .5f)) * turnAbout(X, w.nod * .5f) * r;
        o.q[b] = r;
    }
    // feet on the ground, which may be steep
    if (w.drives) {
        // the hands at a quarter to three: the palm against the outside of the rim, the thumb up along it
        const vec3 hip = o.p[B_PELVIS], up(0, .906f, .423f), ahead(0, -.423f, .906f);
        auto grip = [&](float sg, float turned, vec3& along, vec3& palm) {
            const float a = turned + sg * 1.32f;
            const vec3 out = X * std::sin(a) + up * std::cos(a), on = (up * std::sin(a) - X * std::cos(a)) * sg;
            along = normalize(ahead * .8f + on * .5f);
            palm = normalize(along * dot(out, along) - out);
            return hip + w.wheel + out * (w.rim + .027f) - along * .098f;
        };
        vec3 along, palm;
        {  // everybody has moved the seat so that the arms stay a little bent
            const float l = length(o.p[B_FORE_L] - o.p[B_ARM_L]) + length(o.p[B_HAND_L] - o.p[B_FORE_L]);
            const vec3 far = grip(1, 0, along, palm) - o.p[B_ARM_L];
            const float move =
                clampv(far.z - std::sqrt(std::max(l * l * .77f - far.x * far.x - far.y * far.y, .01f)), -.05f, .22f);
            for (vec3& p : o.p) p.z += move;
        }
        for (size_t s = 0; s < 2; s++) {
            const float sg = s ? -1.f : 1.f;
            o.reach(s ? size_t(B_THIGH_R) : size_t(B_THIGH_L), hip + vec3(sg * .13f, -.27f, .72f + (s ? .04f : 0)));
            const size_t arm = s ? B_ARM_R : B_ARM_L;
            o.reach(arm, grip(sg, w.steers, along, palm));
            quat &fore = o.q[arm + 1], &hand = o.q[arm + 2];
            hand = turnTo(along, palm);
            // half of the turn of the wrist comes from the forearm
            const quat r = fore.back() * hand * (f.rest[arm + 1].back() * f.rest[arm + 2]).back();
            float twist = 2 * std::atan2(r.x, r.w);
            twist -= 2 * PI * std::round(twist / (2 * PI));
            fore = fore * turnAbout(X, twist * .5f);
        }
    } else if (w.ahead != 0 || w.side != 0 || w.seat > 0) {
        const float drop = w.seat > 0 ? w.seat - .46f * f.leg / clips[size_t(w.now.clip)].leg : 0;
        vec3 at[2];
        float lower = 0;
        for (size_t s = 0; s < 2; s++) {
            const size_t t = s ? B_THIGH_R : B_THIGH_L;
            const vec3 foot = o.p[t + 2];
            at[s] = foot + vec3(0, foot.z * w.ahead + foot.x * w.side - drop, 0);
            const float reach = length(o.p[t + 1] - o.p[t]) + length(foot - o.p[t + 1]) - .004f;
            const vec3 d = at[s] - o.p[t];
            const float flat = d.x * d.x + d.z * d.z, most = std::sqrt(std::max(reach * reach - flat, .01f));
            lower = std::max(lower, -d.y - most);
        }
        if (w.seat <= 0 && lower > 0)
            for (size_t b = 0; b < RECORDED; b++) o.p[b].y -= lower;
        const quat tip = turnAbout(X, -std::atan(w.ahead)) * turnAbout({0, 0, 1}, std::atan(w.side));
        for (size_t s = 0; s < 2; s++) {
            const size_t t = s ? B_THIGH_R : B_THIGH_L;
            o.reach(t, at[s]);
            o.q[t + 2] = tip * o.q[t + 2];
            o.q[t + 3] = tip * o.q[t + 3];
        }
    }
    if (w.drives || w.ahead != 0 || w.side != 0 || w.seat > 0)
        for (size_t b : {B_FOOT_L, B_FOOT_R, B_HAND_L, B_HAND_R}) {  // what hangs on the ends that were moved
            if (b == B_FOOT_L || b == B_FOOT_R) o.hang(b + 1);
        }
    auto put = [&](size_t b, const quat& r, vec3 t) {
        float* m = to + b * 12;
        const float x = r.x, y = r.y, z = r.z, q = r.w;
        const float a[12] = {1 - 2 * (y * y + z * z), 2 * (x * y - z * q),     2 * (x * z + y * q),     t.x,
                             2 * (x * y + z * q),     1 - 2 * (x * x + z * z), 2 * (y * z - x * q),     t.y,
                             2 * (x * z - y * q),     2 * (y * z + x * q),     1 - 2 * (x * x + y * y), t.z};
        std::memcpy(m, a, sizeof a);
    };
    quat head;
    vec3 skull;
    for (size_t b = 0; b < RECORDED; b++) {
        const quat r = o.q[b] * f.rest[b].back();
        const vec3 t = o.p[b] - r * f.pivot[b];
        put(b, r, t);
        if (b == B_HEAD) head = r, skull = t;
    }
    auto onHead = [&](size_t b, const quat& r) { put(b, head * r, head * (f.pivot[b] - r * f.pivot[b]) + skull); };
    onHead(B_JAW, turnAbout(X, w.speech));
    onHead(B_LIDS, turnAbout(X, w.lids));
    const quat gaze = turnAbout(Y, clampv(w.look * .35f, -.3f, .3f));
    onHead(B_EYE_L, gaze);
    onHead(B_EYE_R, gaze);
}

// ---- who wears what
namespace {
struct Tint {
    float r, g, b;
};
using Tints = std::vector<Tint>;
// The colours that suit a garment. The first list is for those that keep theirs.
const Tints& tints(int of) {
    static const Tints ALL[] = {
        {},
        {{.72f, .72f, .7f},
         {.55f, .66f, .78f},
         {.66f, .68f, .6f},
         {.75f, .62f, .58f},
         {.42f, .53f, .66f},
         {.62f, .56f, .46f},
         {.47f, .6f, .5f},
         {.6f, .5f, .62f},
         {.74f, .69f, .52f},
         {.3f, .32f, .35f},
         {.55f, .22f, .24f},
         {.16f, .24f, .4f},
         {.5f, .08f, .07f},
         {.06f, .075f, .12f}},                                                         // shirts, blouses, jerseys
        {{.72f, .72f, .7f}, {.6f, .69f, .8f}, {.76f, .68f, .66f}, {.68f, .7f, .62f}},  // white ones
        {{.03f, .03f, .035f},
         {.03f, .045f, .1f},
         {.1f, .02f, .03f},
         {.035f, .06f, .04f},
         {.07f, .045f, .03f},
         {.09f, .095f, .1f},
         {.055f, .07f, .11f}},  // dark ones
        {{.1f, .09f, .075f},
         {.05f, .055f, .065f},
         {.03f, .04f, .075f},
         {.13f, .095f, .06f},
         {.16f, .15f, .13f},
         {.09f, .03f, .035f},
         {.055f, .07f, .05f}},                                                          // jackets
        {{.2f, .03f, .03f}, {.05f, .08f, .2f}, {.04f, .12f, .07f}, {.16f, .13f, .1f}},  // checked shirts
        {{.6f, .12f, .3f},
         {.1f, .3f, .62f},
         {.7f, .5f, .08f},
         {.12f, .45f, .25f},
         {.62f, .62f, .6f},
         {.55f, .1f, .08f}},
        {{.06f, .09f, .15f},
         {.03f, .045f, .08f},
         {.13f, .19f, .27f},
         {.045f, .046f, .05f},
         {.02f, .022f, .026f}},  // jeans
        {{.32f, .25f, .16f}, {.16f, .13f, .09f}, {.05f, .06f, .09f}, {.12f, .125f, .12f}, {.1f, .11f, .065f}},
        {{.018f, .012f, .009f}, {.035f, .02f, .012f}, {.06f, .034f, .019f}, {.09f, .05f, .026f}},  // brown hair
    };
    return ALL[of];
}
enum : uint8_t { OWN, SHIRT, WHITE, DARK, COAT, CHECK, GAY, JEANS, CHINO, BROWN };
struct Wears {
    uint8_t top, bottom;
};
// In the order of tools/make_people.py.
constexpr Wears WEARS[24] = {{SHIRT, CHINO}, {SHIRT, OWN},   {COAT, OWN},    {CHINO, OWN},   {SHIRT, OWN},
                             {DARK, JEANS},  {SHIRT, CHINO}, {SHIRT, JEANS}, {DARK, OWN},    {WHITE, JEANS},
                             {SHIRT, JEANS}, {CHECK, JEANS}, {SHIRT, JEANS}, {SHIRT, JEANS}, {SHIRT, JEANS},
                             {COAT, OWN},    {DARK, JEANS},  {SHIRT, OWN},   {SHIRT, OWN},   {SHIRT, JEANS},
                             {COAT, OWN},    {COAT, OWN},    {GAY, JEANS},   {GAY, JEANS}};
}  // namespace

float ageOf(const Figure& f, float seed) {
    // the grey-haired men, and women who may be old or not
    static const float OLD[24] = {0, 0,   1, .7f,  0, 0,   .8f, 0, 0, .8f, .1f, 0,
                                  0, .5f, 0, .15f, 0, .1f, 0,   0, 0, 0,   0,   0};
    const float t = seed * 37.77f - std::floor(seed * 37.77f), most = OLD[size_t(f.who) % 24];
    return t < most ? .5f + .5f * (1 - t / most) : 0;
}

Looks looksOf(const Figure& f, float seed) {
    auto dice = [&](float k) {
        const float s = std::sin(seed * 91.17f + k * 17.31f) * 4375.85f;
        return s - std::floor(s);
    };
    Looks o;
    const float tall = dice(1), broad = dice(2), old = ageOf(f, seed);
    // the figures are as tall as models; people here are not
    o.size = f.child ? lerp(.86f, 1.02f, tall) : (f.woman ? .9f : .925f) + .07f * tall - .025f * old;
    o.wide = lerp(.97f, 1.05f, broad * broad) + .04f * old;
    auto put = [&](int k, Tint c, float much) {
        const float v[3] = {c.r, c.g, c.b};
        for (int i = 0; i < 3; i++) o.dye[k][i] = uint8_t(std::sqrt(clampv(v[i], 0.f, 1.f)) * 255 + .5f);
        o.dye[k][3] = uint8_t(much * 255 + .5f);
    };
    auto dyed = [&](int k, int with, float own) {
        const Tints& all = tints(with);
        const float mean = f.mean[k];
        put(k, {}, 0);
        if (all.empty() || mean <= 0 || dice(5.f + float(k)) < own) return;
        Tint c = all[std::min(size_t(dice(9.f + float(k)) * float(all.size())), all.size() - 1)];
        const float light = .2126f * c.r + .7152f * c.g + .0722f * c.b,
                    most = mean * 3.5f;  // dark cloth cannot turn bright
        if (light > most) c = {c.r * most / light, c.g * most / light, c.b * most / light};
        put(k, c, .92f);
    };
    const Wears w = WEARS[size_t(f.who) % 24];
    dyed(0, w.top, .28f);
    dyed(1, w.bottom, .35f);
    put(2, {}, 0);
    if (f.mean[2] > 0) {
        const bool grey = f.who == 2;  // in the library already
        if (old > 0 && !grey) {
            const float g = lerp(.12f, .3f, dice(12)) * (.6f + .4f * old);
            put(2, {g, g * .97f, g * .92f}, .72f);
        } else if (f.mean[2] > .1f && !grey) dyed(2, BROWN, .3f);  // most who are fair in the library are not in Minho
    }
    const float tan = dice(13), t = lerp(1.04f, f.child ? .88f : .78f, tan * tan);
    const float skin[3] = {t, t * lerp(1, .95f, tan), t * lerp(1, .9f, tan)};
    for (int i = 0; i < 3; i++) o.dye[3][i] = uint8_t(clampv(skin[i] * 127.5f, 0.f, 255.f));
    o.dye[3][3] = 0;
    return o;
}

}  // namespace vv
