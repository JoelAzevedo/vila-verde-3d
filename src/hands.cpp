#include "hands.h"

#include "reader.h"

namespace vv {

// ---------------------------------------------------------------- what the hands do
// Both are told in one way: how far a hand is from the top of the wheel, on its own side.
void Hands::begin() {
    for (int s : {0, 1}) {
        hand[s] = {};
        hold[s] = {};
        hold[s].at = hand[s].grip = s ? HOME : -HOME;
    }
    was = spin = 0;
    calm = 1;
    shift = -1;
}
void Hands::move(int s, float to) {
    auto& h = hand[s];
    h.t = 0;
    h.takes = clampv(.38f - .024f * std::fabs(spin), .2f, .38f);
    h.from = hold[s].at;
    h.to = s ? to : -to;
}
bool Hands::change() {
    if (busy() || hand[0].t >= 0 || hand[1].t >= 0 || std::fabs(spin) > 1.6f || std::fabs(was) > 1.5f) return false;
    shift = 0;
    return true;
}
float Hands::lever() const { return shift < 0 ? 0 : smoothst(GO + WAIT, GO + WAIT + PUSH, shift); }

void Hands::step(float turned, float dt) {
    if (dt <= 0) return;
    spin += ((turned - was) / dt - spin) * (1 - std::exp(-dt * 20));
    was = turned;
    calm = std::fabs(spin) < .5f ? calm + dt : 0;
    for (int s : {0, 1}) {
        auto& h = hand[s];
        Grasp& g = hold[s];
        if (h.t < 0) {  // it goes with the wheel; where the arm ends the rim slips through the hand
            const float far = (s ? 1.f : -1.f) * (h.grip + turned);
            g.at = (s ? 1.f : -1.f) * clampv(far, HIGH, LOW);
            h.grip = g.at - turned;
            g.off = std::min(1.f, std::fabs(far - clampv(far, HIGH, LOW)) / dt * .12f) * .35f;
            continue;
        }
        h.t += dt / h.takes;
        g.at = lerp(h.from, h.to, smoothst(.12f, .95f, h.t));
        g.off = smoothst(0, .3f, h.t) * (1 - smoothst(.72f, 1, h.t));
        if (h.t >= 1) h.t = -1, h.grip = g.at - turned;
    }
    if (busy()) {
        const float there = GO + 2 * WAIT + PUSH, all = there + BACK;
        shift += dt;
        Grasp& g = hold[1];
        g.knob = smoothst(0, GO, shift) * (1 - smoothst(there, all, shift));
        g.off = std::min(1.f, 2.4f * std::min(shift / GO, std::max(0.f, (all - shift) / BACK)));
        if (shift > GO) hand[1].grip = HOME - turned;
        if (shift < all) return;  // the other one holds the wheel
        shift = -1;
        g.knob = g.off = 0;
    }
    if (hand[0].t >= 0 || hand[1].t >= 0) return;
    // one at a time: the one that has the least room left
    int next = -1;
    float most = 0, to = HOME;
    for (int s : {0, 1}) {
        const float x = (s ? 1.f : -1.f) * hold[s].at, down = (s ? 1.f : -1.f) * spin;
        const float need = down > .35f ? x - 2.4f : down < -.35f ? .72f - x : calm > .35f ? std::fabs(x - HOME) - .3f : -1;
        if (need > most) most = need, next = s, to = down > .35f ? .95f : down < -.35f ? 2.2f : HOME;
    }
    if (next >= 0) move(next, to);
}

// ---------------------------------------------------------------- and how the arms follow
bool Arms::load(std::string& err) {
    bool there = false;
    const std::string file = findData("driver.bin"), s = file.empty() ? "" : readFile(file, &there);
    Reader in{s};
    in.ok = there;
    char head[4] = {};
    in.some(head, 4);
    const uint32_t bones = in.one<uint32_t>(), V = in.one<uint32_t>(), T = in.one<uint32_t>();
    if (!in.ok || std::memcmp(head, "VVD1", 4) != 0 || bones != uint32_t(EACH) || V > 65535 || size_t(V) + T > s.size()) {
        err = "data/driver.bin is missing or damaged";
        return false;
    }
    in.some(&rim, sizeof rim);
    slant = in.one<float>();
    in.some(pivot, sizeof pivot);
    in.some(rest, sizeof rest);
    for (auto& b : bend) in.some(b + HAND + 1, sizeof(quat) * 15);
    for (int b = HAND + 1; b < EACH; b++) {
        const int over = (b - HAND - 1) % 3 ? b - 1 : HAND;
        along[b] = rest[over].back() * (pivot[b] - pivot[over]);
    }
    v.assign(V, {});
    i.resize(size_t(T) * 3);
    in.columns(V, 3, 2, [&](size_t r, size_t c, uint32_t x) { v[r].p[c] = int16_t(x); });
    in.columns(V, 3, 1, [&](size_t r, size_t c, uint32_t x) { v[r].n[c] = int8_t(x); });
    in.columns(V, 2, 2, [&](size_t r, size_t c, uint32_t x) { v[r].uv[c] = uint16_t(x); });
    in.columns(V, 1, 1, [&](size_t r, size_t, uint32_t x) { v[r].part = uint8_t(x); });
    in.columns(V, 4, 1, [&](size_t r, size_t c, uint32_t x) { v[r].bone[c] = uint8_t(x); });
    in.columns(V, 4, 1, [&](size_t r, size_t c, uint32_t x) { v[r].weight[c] = uint8_t(x); });
    in.columns(T, 3, 2, [&](size_t r, size_t c, uint32_t x) { i[r * 3 + c] = uint16_t(x); });
    if (!in.ok) err = "data/driver.bin is damaged";
    return in.ok;
}

namespace {
vec3 unit(vec3 a) { return a * (1 / std::max(length(a), 1e-6f)); }
quat between(quat a, quat b, float t) {  // the short way
    const float s = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w < 0 ? -t : t, k = 1 - t;
    const quat q{a.x * k + b.x * s, a.y * k + b.y * s, a.z * k + b.z * s, a.w * k + b.w * s};
    const float l = 1 / std::sqrt(std::max(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w, 1e-12f));
    return {q.x * l, q.y * l, q.z * l, q.w * l};
}
struct Wrist {
    vec3 at;
    vec3 x, y, z;  // to the fingers, out of the palm, to the little finger
};
// A left arm: where the elbow is when it swings outwards so far, and how much shoulder, elbow and wrist dislike that.
struct Limb {
    vec3 shoulder;
    float upper, fore;
    vec3 elbow(const vec3& wrist, float swing, float* reach = nullptr) const {
        const vec3 w = wrist - shoulder;
        const float d = length(w), k = std::min(d, upper + fore - .003f);
        const vec3 u = w * (1 / std::max(d, 1e-4f));
        const float x = (k * k + upper * upper - fore * fore) / (2 * k), y = std::sqrt(std::max(upper * upper - x * x, 0.f));
        vec3 down = vec3(0, -1, 0) + u * u.y;
        down = unit(down);
        vec3 out = cross(down, u);
        if (out.x < 0) out = out * -1.f;
        if (reach) *reach = d;
        return shoulder + u * x + (down * std::cos(swing) + out * std::sin(swing)) * y;
    }
    // Degrees by which the hand is turned about the forearm, from where its palm faces along the hinge of the elbow.
    float twist(const Wrist& w, vec3 e) const {
        const vec3 x = unit(w.at - e), z = unit(cross(e - shoulder, w.at - e)) * -1.f, y = cross(z, x);
        return std::atan2(dot(w.y, y), -dot(w.y, z)) * (180 / PI);
    }
    float pain(const Wrist& w, float swing) const {
        float reach;
        const vec3 e = elbow(w.at, swing, &reach), f = unit(w.at - e);
        const float along = dot(f, w.x), back = std::atan2(dot(f, w.y), along) * (180 / PI),
                    aside = std::atan2(-dot(f, w.z), along) * (180 / PI);
        auto sq = [](float a) { return a * a; };
        return sq((back - 14) / 34) + sq((aside - 6) / 24) + sq((swing * (180 / PI) - 38) / 34) + sq(twist(w, e) / 75) +
               std::max(reach - (upper + fore) * .985f, 0.f) * 400;
    }
};
}  // namespace

void Arms::pose(const Seat& s, const Grasp (&g)[2], float dt, float* to) {
    const vec3 up(0, std::cos(s.column), std::sin(s.column)), right(-1, 0, 0), near(0, std::sin(s.column), -std::cos(s.column));
    const float ease = begun && dt > 0 ? 1 - std::exp(-dt * 18) : 1;
    begun = true;
    for (int side = 0; side < 2; side++) {
        auto mirrored = [&](vec3 a) { return side ? vec3(-a.x, a.y, a.z) : a; };
        const Limb arm{mirrored(s.shoulder[side]), length(pivot[FORE] - pivot[UPPER]), length(pivot[HAND] - pivot[FORE])};
        const Grasp& h = g[side];
        const float at = side ? -h.at : h.at;
        const vec3 middle = mirrored(s.wheel), out = up * std::cos(at) + right * std::sin(at),
                   on = right * std::cos(at) - up * std::sin(at);
        // The hand may roll round the rim, and its fingers fit all the same.
        auto hold = [&](float roll) {
            const vec3 T(std::sin(slant), 0, -std::cos(slant)), F(std::cos(slant), 0, std::sin(slant)),
                O = vec3(0, -std::cos(roll), 0) + F * std::sin(roll), A = cross(T, O);
            Wrist w;
            auto axis = [&](float t, float o, float a) { return on * t + out * o + near * a; };
            w.x = axis(T.x, O.x, A.x), w.y = axis(T.y, O.y, A.y), w.z = axis(T.z, O.z, A.z);
            w.at = middle + out * s.rim - (w.x * rim.x + w.y * rim.y + w.z * rim.z) + (out * .5f + near * .8f) * (.05f * h.off);
            return w;
        };
        auto best = [&](auto&& pain, float a0, float a1, int an, float b0, float b1, int bn) {  // of two angles
            vec2 o((a0 + a1) / 2, (b0 + b1) / 2);
            float least = 1e9f, da = (a1 - a0) / float(std::max(an - 1, 1)), db = (b1 - b0) / float(std::max(bn - 1, 1));
            for (int round = 0; round < 6; round++) {
                const vec2 c = o;
                const int n = round ? 3 : an, m = round ? 3 : bn;
                for (int j = 0; j < n; j++)
                    for (int k = 0; k < m; k++) {
                        const vec2 q(c.x + (float(j) - float(n - 1) / 2) * da, c.y + (float(k) - float(m - 1) / 2) * db);
                        if (const float p = pain(q.x, q.y); p < least) least = p, o = q;
                    }
                da *= .5f, db *= .5f;
            }
            return o;
        };
        auto& was = last[side];
        if (h.knob < 1) {
            const vec2 o = best(
                [&](float roll, float swing) {
                    const float r = (roll * (180 / PI) - 30) / 28;
                    return arm.pain(hold(roll), swing) + r * r;
                },
                -.2f, 1.1f, 7, -.6f, 1.6f, 9);
            was.roll += (o.x - was.roll) * ease;
        }
        Wrist w = hold(was.roll);
        if (h.knob > 0) {  // over the lever: the palm down on it, the fingers ahead and a little inwards
            Wrist k;
            k.x = unit(vec3(-.3f, -.42f, .86f));
            k.y = vec3(-.18f, -.9f, -.4f);
            k.y = unit(k.y - k.x * dot(k.x, k.y));
            k.z = cross(k.x, k.y);
            k.at = mirrored(s.knob) - k.x * .083f - k.y * .036f - k.z * .006f;
            const quat q = between(turnTo(w.x, w.y), turnTo(k.x, k.y), h.knob);
            w.x = q * vec3(1, 0, 0), w.y = q * vec3(0, 1, 0), w.z = q * vec3(0, 0, 1);
            w.at = mix(w.at, k.at, h.knob) + vec3(.02f, .03f, -.03f) * std::sin(PI * h.knob);
        }
        const vec2 o = best([&](float, float swing) { return arm.pain(w, swing); }, 0, 0, 1, -.6f, 1.6f, 12);
        was.swing += (o.y - was.swing) * ease;

        // now the bones
        const vec3 e = arm.elbow(w.at, was.swing), hinge = unit(cross(e - arm.shoulder, w.at - e)) * -1.f;
        vec3 p[EACH];
        quat q[EACH];
        auto limb = [&](vec3 along) { return turnTo(along, cross(hinge, along)); };
        const vec3 low = unit(w.at - e);
        p[UPPER] = arm.shoulder, q[UPPER] = limb(unit(e - arm.shoulder));
        const float turn = arm.twist(w, e) * (PI / 180);
        for (int k = 0; k < 3; k++) {
            static constexpr float SHARE[3] = {0, .44f, .8f};
            p[FORE + k] = e;
            q[FORE + k] = turnAbout(low, turn * SHARE[k]) * limb(low);
        }
        p[HAND] = e + low * arm.fore;
        q[HAND] = turnTo(w.x, w.y);
        for (int b = HAND + 1; b < EACH; b++) {
            const int over = (b - HAND - 1) % 3 ? b - 1 : HAND;
            p[b] = p[over] + q[over] * along[b];
            q[b] = q[over] * between(between(bend[0][b], bend[1][b], h.off * (1 - h.knob)), bend[2][b], h.knob);
        }
        for (int b = 0; b < EACH; b++) {
            const quat r = q[b] * rest[b].back();
            const vec3 X = r * vec3(1, 0, 0), Y = r * vec3(0, 1, 0), Z = r * vec3(0, 0, 1), t = p[b] - r * pivot[b];
            const float f = side ? -1.f : 1.f;  // seen in the mirror
            const float m[12] = {X.x, Y.x * f, Z.x * f, t.x * f, X.y * f, Y.y, Z.y, t.y, X.z * f, Y.z, Z.z, t.z};
            std::memcpy(to + (side * EACH + b) * 12, m, sizeof m);
        }
    }
}

}  // namespace vv
