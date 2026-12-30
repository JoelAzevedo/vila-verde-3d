// The inside of the cars: what one sees through the windows, and from the driver's seat.
#include "carparts.h"

namespace vv {
namespace body {
namespace {

const Look HARD{M_TRIM, {30, 31, 33, 60}}, SOFT{M_TRIM, {21, 21, 23, 40}}, PALE{M_TRIM, {96, 93, 88, 40}},
    SEAT{M_TRIM, {58, 60, 66, 20}}, SIDES{M_TRIM, {29, 30, 33, 45}}, SILVER{M_ALLOY, {150, 152, 156, 150}},
    PIANO{M_TRIM, {9, 9, 11, 240}}, PIT{M_TRIM, {3, 3, 4, 10}}, MIRROR{M_ALLOY, {150, 156, 162, 255}};
// Things that shine by themselves: the shader knows them by this gloss.
Look lit(int r, int g, int b) { return {M_TRIM, {uint8_t(r), uint8_t(g), uint8_t(b), 251}}; }
Look moving(Mat m, Look k) {  // turns with the steering wheel, or is a needle
    k.mat = m;
    return k;
}

// A sheet that is drawn sideways: its profile runs over the top and down on the side of the driver.
void sweep(Mesh& m, const std::vector<vec2>& p, float z0, float z1, const Look& k) {
    std::vector<vec2> d;
    for (size_t i = 0; i + 1 < p.size(); i++) d.push_back(normalize(p[i + 1] - p[i]));
    for (size_t i = 0; i < d.size(); i++) {
        auto facing = [&](size_t at) {  // smooth where it bends gently
            vec2 t = d[i];
            if (at > 0 && at < d.size() && dot(d[at - 1], d[at]) > .45f) t = normalize(d[at - 1] + d[at]);
            return vec3(t.y, -t.x, 0);
        };
        const vec3 na = facing(i), nb = facing(i + 1);
        const uint32_t a = put(m, {p[i].x, p[i].y, z0}, na, k), b = put(m, {p[i + 1].x, p[i + 1].y, z0}, nb, k),
                       c = put(m, {p[i + 1].x, p[i + 1].y, z1}, nb, k), e = put(m, {p[i].x, p[i].y, z1}, na, k);
        m.tri(a, b, c);
        m.tri(a, c, e);
    }
}

// Something flat to draw on: u to the right and v up as one looks at it, n towards whoever looks.
struct Board {
    Mesh& m;
    vec3 c, u, v, n;
    vec3 at(float a, float b, float out) const { return c + u * a + v * b + n * out; }
    void quad(vec2 a, vec2 b, vec2 d, vec2 e, float out, const Look& k) const {
        const uint32_t q = put(m, at(a.x, a.y, out), n, k);
        put(m, at(b.x, b.y, out), n, k);
        put(m, at(d.x, d.y, out), n, k);
        put(m, at(e.x, e.y, out), n, k);
        m.tri(q, q + 1, q + 2);
        m.tri(q, q + 2, q + 3);
    }
    void box(float x0, float y0, float x1, float y1, float out, const Look& k) const {
        quad({x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}, out, k);
    }
    void line(vec2 a, vec2 b, float w, float out, const Look& k) const {
        const vec2 o = perpL(normalize(b - a)) * (w / 2);
        quad(a - o, b - o, b + o, a + o, out, k);
    }
    void ring(vec2 o, float r0, float r1, float from, float to, float out, const Look& k, int steps = 24) const {
        for (int i = 0; i < steps; i++) {
            const float a = lerp(from, to, float(i) / float(steps)), b = lerp(from, to, float(i + 1) / float(steps));
            const vec2 p(std::cos(a), std::sin(a)), q(std::cos(b), std::sin(b));
            quad(o + p * r1, o + p * r0, o + q * r0, o + q * r1, out, k);
        }
    }
};

// A number of straight strokes, h high, its middle at p.
void number(const Board& f, vec2 p, float h, int value, const Look& k) {
    static const char* const ON[10] = {"abcdef", "bc",     "abged", "abgcd",   "fgbc",
                                       "afgcd",  "afgecd", "abc",   "abcdefg", "abfgcd"};
    const std::string s = std::to_string(value);
    const float w = h * .5f, t = h * .16f, step = h * .78f;
    for (size_t i = 0; i < s.size(); i++) {
        const vec2 o = p + vec2((float(i) - float(s.size() - 1) / 2) * step, 0);
        for (const char* c = ON[s[i] - '0']; *c; c++) {
            const float x = *c == 'b' || *c == 'c' ? w / 2 : -w / 2, y = *c == 'a' ? h / 2 : *c == 'd' ? -h / 2 : 0;
            if (*c == 'a' || *c == 'd' || *c == 'g') f.line(o + vec2(-w / 2, y), o + vec2(w / 2, y), t, .0025f, k);
            else {
                const float low = *c == 'c' || *c == 'e' ? -h / 2 : 0;
                f.line(o + vec2(x, low), o + vec2(x, low + h / 2), t, .0025f, k);
            }
        }
    }
}
void dial(const Board& f, float x, bool speed) {
    const vec2 o(x, 0);
    constexpr float R = .06f;
    f.ring(o, 0, R, 0, 2 * PI, .001f, Look{M_TRIM, {17, 18, 21, 60}});
    f.ring(o, R, R + .004f, 0, 2 * PI, .003f, SILVER, 32);
    f.ring(o, R * .5f, R * .52f, 0, 2 * PI, .0015f, lit(44, 70, 104), 32);
    const int n = speed ? 22 : 16;
    for (int i = 0; i <= n; i++) {  // from the lower left over the top to the lower right
        const float a = PI * (1.25f - 1.5f * float(i) / float(n));
        const vec2 d(std::cos(a), std::sin(a));
        const bool main = i % 2 == 0, red = !speed && i > 12;
        const Look k = red ? lit(235, 44, 30) : lit(240, 243, 248);
        f.line(o + d * (main ? R * .82f : R * .89f), o + d * (R * .97f), main ? .0028f : .0016f, .002f, k);
        if (speed ? i % 4 == 0 : main) number(f, o + d * (R * .68f), .0072f, speed ? i * 10 : i / 2, k);
    }
    const float a = PI * 1.25f;  // where it points at rest; the shader turns it
    const vec2 d(std::cos(a), std::sin(a)), s(-d.y, d.x);
    f.quad(o - d * .01f - s * .0022f, o + d * (R * .86f) - s * .0009f, o + d * (R * .86f) + s * .0009f,
           o - d * .01f + s * .0022f, .004f, moving(M_NEEDLE, lit(255, 74, 26)));
    f.ring(o, 0, .009f, 0, 2 * PI, .005f, PIANO, 14);
}

// The town on the screen between the seats: streets round the square, and the way that the car takes.
void chart(const Board& f, float w, float h) {
    f.box(-w, -h, w, h, .0045f, lit(15, 20, 28));
    f.box(-w, -h, -w + .03f, h, .005f, lit(9, 12, 17));
    for (int i = 0; i < 5; i++)
        f.box(-w + .0095f, h - .021f - .026f * float(i), -w + .0205f, h - .010f - .026f * float(i), .0055f,
              i == 1 ? lit(70, 150, 235) : lit(150, 158, 168));
    const Look street = lit(78, 86, 98), park = lit(26, 52, 36), way = lit(60, 160, 250);
    auto P = [&](float x, float y) { return vec2(-w + .034f + x * (2 * w - .038f), -h + .004f + y * (2 * h - .008f)); };
    f.quad(P(.38f, .5f), P(.6f, .45f), P(.66f, .72f), P(.44f, .78f), .005f, park);
    f.quad(P(.02f, .08f), P(.2f, .04f), P(.24f, .3f), P(.05f, .33f), .005f, park);
    const std::vector<std::vector<vec2>> streets = {{P(0, .42f), P(.36f, .47f), P(.64f, .4f), P(1, .46f)},
                                                    {P(.34f, 0), P(.36f, .47f), P(.45f, 1)},
                                                    {P(.62f, 0), P(.64f, .4f), P(.7f, .75f), P(.68f, 1)},
                                                    {P(.45f, .82f), P(.7f, .75f), P(1, .84f)},
                                                    {P(0, .75f), P(.41f, .8f)},
                                                    {P(.8f, .43f), P(.86f, 0)}};
    for (const auto& s : streets)
        for (size_t i = 0; i + 1 < s.size(); i++) f.line(s[i], s[i + 1], .0042f, .0055f, street);
    const std::vector<vec2> on = {P(.35f, .02f), P(.36f, .47f), P(.64f, .4f), P(.7f, .75f), P(.98f, .83f)};
    for (size_t i = 0; i + 1 < on.size(); i++) f.line(on[i], on[i + 1], .005f, .006f, way);
    f.ring(on[1], 0, .007f, 0, 2 * PI, .007f, lit(245, 248, 252), 14);
    f.ring(on[1], 0, .0045f, 0, 2 * PI, .0075f, way, 14);
}

void vent(const Board& f, float w, float h) {
    f.box(-w, -h, w, h, .0005f, PIT);
    const int n = 4;
    for (int i = 0; i < n; i++) {
        const float y = lerp(-h, h, (float(i) + .5f) / n), t = h * .16f;
        const uint32_t q = put(f.m, f.at(-w, y - t, .004f), normalize(f.n + f.v * .6f), HARD);
        put(f.m, f.at(w, y - t, .004f), normalize(f.n + f.v * .6f), HARD);
        put(f.m, f.at(w, y + t, .0012f), normalize(f.n + f.v * .6f), HARD);
        put(f.m, f.at(-w, y + t, .0012f), normalize(f.n + f.v * .6f), HARD);
        f.m.tri(q, q + 1, q + 2);
        f.m.tri(q, q + 2, q + 3);
    }
    f.box(-.004f, -h * .4f, .004f, h * .4f, .007f, SILVER);  // the tab that turns it
    const float t = .0035f;
    f.box(-w - t, -h - t, w + t, -h, .005f, SILVER);
    f.box(-w - t, h, w + t, h + t, .005f, SILVER);
    f.box(-w - t, -h, -w, h, .005f, SILVER);
    f.box(w, -h, w + t, h, .005f, SILVER);
}

void chair(Mesh& m, float x, float y, float z, float w, bool bench) {
    constexpr float LEAN = .3f;
    const float cl = std::cos(LEAN), sl = std::sin(LEAN);
    blob(m, {x + .16f, y - .1f, z}, {.28f, .1f, w * .8f}, .38f, SEAT, 7, .1f);
    blob(m, {x - .14f, y + .27f, z}, {.075f, .33f, w * .78f}, .38f, SEAT, 8, LEAN);
    if (bench) {
        blob(m, {x + .16f, y - .115f, z}, {.29f, .095f, w}, .42f, SIDES, 7, .1f);
        blob(m, {x - .155f, y + .25f, z}, {.075f, .33f, w}, .42f, SIDES, 7, LEAN);
    } else
        for (float s : {-1.f, 1.f}) {  // they hold whoever sits there in a bend
            blob(m, {x + .15f, y - .085f, z + s * w * .84f}, {.29f, .1f, .055f}, .55f, SIDES, 6, .1f);
            blob(m, {x - .115f, y + .24f, z + s * w * .84f}, {.095f, .3f, .05f}, .6f, SIDES, 7, LEAN);
        }
    const int heads = bench ? 3 : 1;
    for (int i = 0; i < heads; i++) {
        const float h = z + (bench ? float(i - 1) * w * .66f : 0.f), low = bench ? .03f : 0.f;
        blob(m, {x - .29f, y + .675f - low, h}, {.048f, .082f, .125f}, .48f, SIDES, 6, .2f);
        for (float s : {-.05f, .05f})
            pipe(m, {{x - .235f, y + .54f, h + s}, {x - .235f - sl * .12f, y + .54f + cl * .1f - low, h + s}}, .006f, 5,
                 SILVER);
    }
}

void steering(Mesh& m, vec3 c, float r) {
    const vec3 u(0, 0, 1), v(std::sin(COLUMN), std::cos(COLUMN), 0), n(-std::cos(COLUMN), std::sin(COLUMN), 0);
    auto P = [&](float a, float b, float out) { return c + u * a + v * b + n * out; };
    const Look skin = moving(M_STEER, Look{M_TRIM, {19, 19, 20, 75}}),
               pad = moving(M_STEER, Look{M_TRIM, {26, 27, 29, 45}}),
               metal = moving(M_STEER, Look{M_TRIM, {128, 131, 136, 170}}), key = moving(M_STEER, PIANO),
               sign = moving(M_STEER, Look{M_TRIM, {196, 200, 206, 245}});
    std::vector<vec3> ring;
    for (int i = 0; i <= 40; i++) {
        const float a = 2 * PI * float(i) / 40;
        ring.push_back(P(std::sin(a) * r, std::cos(a) * r, 0));
    }
    pipe(m, ring, .0165f, 9, skin);
    // the cushion in the middle, set back a little, and what joins it to the rim
    blob(m, P(0, -.004f, -.022f), {.026f, .058f, .076f}, .55f, pad, 7, -COLUMN);
    auto arm = [&](vec2 a, vec2 b, float w0, float w1, const Look& k, float lift) {
        const vec2 s = perpL(normalize(b - a));
        const float za = -.022f + lift, zb = -.004f + lift;
        const vec3 p[4] = {P(a.x - s.x * w0, a.y - s.y * w0, za), P(b.x - s.x * w1, b.y - s.y * w1, zb),
                           P(b.x + s.x * w1, b.y + s.y * w1, zb), P(a.x + s.x * w0, a.y + s.y * w0, za)};
        const uint32_t q = put(m, p[0], n, k);
        for (int i = 1; i < 4; i++) put(m, p[i], n, k);
        m.tri(q, q + 1, q + 2);
        m.tri(q, q + 2, q + 3);
        for (int i : {0, 2}) {  // its thickness
            const vec3 e = p[i], g = p[i + 1], w = normalize(cross(n, g - e)) * -1.f, down = n * -.014f;
            const uint32_t o = put(m, e, w, k);
            put(m, g, w, k);
            put(m, g + down, w, k);
            put(m, e + down, w, k);
            m.tri(o, o + 1, o + 2);
            m.tri(o, o + 2, o + 3);
        }
    };
    for (float s : {-1.f, 1.f}) {
        arm({s * .05f, .004f}, {s * (r - .006f), .012f}, .026f, .019f, pad, 0);
        arm({s * .066f, .006f}, {s * (r - .018f), .013f}, .016f, .010f, metal, .003f);
        const Board keys{m, P(s * .098f, .010f, -.009f), u, v, n};
        keys.box(-.021f, -.012f, .021f, .012f, 0, key);
        keys.box(-.013f, -.0012f, -.005f, .0012f, .001f, sign);
        keys.box(.005f, -.0012f, .013f, .0012f, .001f, sign);
        keys.box(.0078f, -.004f, .0102f, .004f, .001f, sign);
        arm({s * .022f, -.045f}, {s * .034f, -(r - .006f)}, .009f, .009f, metal, 0);
    }
    heart(m, P(0, 0, .0062f), u, v, .036f, sign, moving(M_STEER, Look{M_TRIM, {120, 8, 16, 200}}));
    // the column and its levers stay where they are
    blob(m, c + vec3(.145f, -.062f, 0), {.15f, .036f, .046f}, .5f, HARD, 6, -.2f);
    for (float s : {-1.f, 1.f}) {
        const vec3 a = c + vec3(.055f, -.02f, s * .035f), b = c + vec3(.06f, .012f, s * .15f);
        pipe(m, {a, mix(a, b, .5f) + vec3(-.006f, 0, 0), b}, .0062f, 6, HARD);
        blob(m, b, {.009f, .009f, .02f}, .7f, HARD, 5);
    }
}

}  // namespace

void heart(Mesh& m, vec3 c, vec3 u, vec3 v, float size, const Look& rim, const Look& field) {
    const vec3 n = cross(u, v);
    constexpr int N = 32;
    auto at = [&](int i, float s) {
        const float t = 2 * PI * float(i) / N, q = std::sin(t);
        const vec2 p(16 * q * q * q,
                     13 * std::cos(t) - 5 * std::cos(2 * t) - 2 * std::cos(3 * t) - std::cos(4 * t) + 2.5f);
        return p * (s * size / 33);
    };
    const float h = size * .055f;
    auto put_ = [&](vec2 p, float out, vec3 d, const Look& k) { return put(m, c + u * p.x + v * p.y + n * out, d, k); };
    for (int i = 0; i < N; i++) {
        const int j = i + 1;
        const vec2 a = at(i, 1), b = at(j, 1), e = normalize(b - a + vec2(1e-6f, 0));
        const vec3 side = u * -e.y + v * e.x, slope = normalize(n + side * .5f);
        // the edge, the bevelled rim, and the enamel within
        uint32_t q = put_(a, 0, side, rim);
        put_(b, 0, side, rim), put_(b, h, side, rim), put_(a, h, side, rim);
        m.tri(q, q + 1, q + 2), m.tri(q, q + 2, q + 3);
        q = put_(a, h, slope, rim);
        put_(b, h, slope, rim), put_(at(j, .8f), h * 1.5f, slope, rim), put_(at(i, .8f), h * 1.5f, slope, rim);
        m.tri(q, q + 1, q + 2), m.tri(q, q + 2, q + 3);
        q = put_({0, 0}, h * 1.3f, n, field);
        put_(at(i, .8f), h * 1.15f, n, field), put_(at(j, .8f), h * 1.15f, n, field);
        m.tri(q, q + 1, q + 2);
    }
}

void cabin(Builder& b, const Design& d) {
    Mesh& m = b.out.body;
    const Shape& f = d.s;
    const float half = std::min(f.W / 2, f.cab(f.screen.foot.x - .1f) + .04f) - .12f, floor_ = f.sill + .1f;
    const float front = f.screen.foot.x - d.dash, back = d.backView == TOP ? f.back.foot.x : f.back.foot.x + .05f;
    // behind the engine is a wall, and it all has to stay within the body
    float wall = front + .5f, wide = half + .03f;
    while (wall > front + .2f && f.bodyOnly(wall, floor_, 0) > -.12f) wall -= .02f;
    while (wide > .3f && f.bodyOnly(wall, floor_ + .1f, wide) > -.03f) wide -= .02f;
    sheet(m, {back, floor_, half + .03f}, {wall, floor_, wide}, {wall, floor_, -wide}, {back, floor_, -half - .03f},
          HARD);
    sheet(m, {wall, floor_, -wide}, {wall, floor_, wide}, {wall, f.deck(wall) - .06f, wide},
          {wall, f.deck(wall) - .06f, -wide}, HARD);
    const float side = -f.W * .205f, top = f.deck(f.screen.foot.x) - .035f;

    // the doors: soft above, cloth in the middle, an arm rest with the handle and the switches, a pocket below
    for (float sz : {1.f, -1.f}) {
        const float from = std::max(back, d.seats[1] > -8 ? d.seats[1] - .1f : d.seats[0] - .5f), to = wall;
        constexpr int N = 12;
        for (int i = 0; i < N; i++) {
            const float x0 = lerp(from, to, float(i) / N), x1 = lerp(from, to, float(i + 1) / N);
            auto P = [&](float x, float t) {
                return vec3(x, lerp(floor_, f.deck(x) - .012f, t), sz * (half + .02f * (1 - t)));
            };
            const vec3 a = P(x0, 1), c = P(x1, 1), e(x0, a.y, sz * (f.side(x0, a.y) - .02f)),
                       g(x1, c.y, sz * (f.side(x1, c.y) - .02f));
            const float cuts[4] = {0, .46f, .8f, 1};
            const Look* what[3] = {&HARD, &SEAT, &SOFT};
            for (int k = 0; k < 3; k++) {
                if (sz > 0) sheet(m, P(x1, cuts[k]), P(x0, cuts[k]), P(x0, cuts[k + 1]), P(x1, cuts[k + 1]), *what[k]);
                else sheet(m, P(x0, cuts[k]), P(x1, cuts[k]), P(x1, cuts[k + 1]), P(x0, cuts[k + 1]), *what[k]);
            }
            sheet(m, a, c, g, e, SOFT);
        }
        for (int row = 0; row < (d.seats[1] > -8 ? 2 : 1); row++) {
            const float x = d.seats[row] + .28f, y = d.hip + .16f, z = sz * (half - .015f);
            blob(m, {x, y, z}, {.27f, .032f, .05f}, .4f, HARD, 7);
            const Board on{m, {x + .13f, y + .0325f, z - sz * .012f}, {0, 0, 1}, {1, 0, 0}, {0, 1, 0}};
            on.box(-.02f, -.055f, .02f, .055f, 0, PIANO);
            for (int i = 0; i < 4; i++)
                blob(m, on.at(i & 1 ? .009f : -.009f, i < 2 ? .02f : -.02f, .003f), {.013f, .004f, .006f}, .5f, HARD,
                     4);
            const float hx = x + .2f, hy = y + .09f;
            pipe(m,
                 {{hx + .03f, hy, z + sz * .012f},
                  {hx + .02f, hy + .004f, z - sz * .016f},
                  {hx - .05f, hy + .006f, z - sz * .016f},
                  {hx - .06f, hy + .002f, z + sz * .012f}},
                 .006f, 6, SILVER);
            lathe(m, {x + .24f, floor_ + .2f, sz * (half + .012f)}, {{.075f, 0}, {.07f, .008f}, {.066f, .009f}}, 22,
                  SILVER, -sz);
            lathe(m, {x + .24f, floor_ + .2f, sz * (half + .012f)}, {{.066f, .007f}, {.001f, .004f}}, 22, PIT, -sz);
        }
    }

    // the dashboard: soft on top, a strip of metal, its face towards the knees
    const float X0 = f.screen.foot.x + .02f;
    sweep(m,
          {{X0, top - .02f},
           {front + .2f, top + .004f},
           {front + .08f, top + .01f},
           {front + .02f, top + .004f},
           {front - .008f, top - .01f},
           {front - .013f, top - .026f},
           {front - .004f, top - .042f},
           {front + .016f, top - .052f}},
          -half - .03f, half + .03f, SOFT);
    sweep(m,
          {{front + .016f, top - .052f},
           {front + .012f, top - .06f},
           {front + .014f, top - .112f},
           {front + .02f, top - .118f}},
          -half - .03f, half + .03f, Look{M_TRIM, {104, 107, 112, 120}});
    sweep(m,
          {{front + .02f, top - .118f},
           {front + .018f, top - .14f},
           {front + .03f, top - .2f},
           {front + .07f, top - .28f},
           {front + .16f, top - .36f},
           {front + .3f, top - .42f}},
          -half - .03f, half + .03f, HARD);
    {  // the lid of the glove box
        const Board lid{m,
                        {front + .024f, top - .185f, -side},
                        {0, 0, 1},
                        normalize(vec3(-.12f, .6f, 0)),
                        normalize(vec3(-.98f, -.2f, 0))};
        lid.line({-.2f, .055f}, {.2f, .055f}, .003f, .004f, PIT);
        lid.box(-.03f, .02f, .03f, .034f, .006f, PIANO);
    }
    const vec3 R(0, 0, 1), U(0, 1, 0), B(-1, 0, 0);
    for (float z : {-half + .095f, half - .095f, -.077f, .077f})
        vent({m, {front + .0115f, top - .086f, z}, R, U, B}, std::fabs(z) > .2f ? .055f : .062f, .019f);

    {  // the instruments in their housing, which stands on the dashboard
        const float w = .185f, x0 = front - .074f, x1 = front + .17f, at = front - .022f;
        constexpr int N = 14, K = 5;
        for (int shell = 0; shell < 2; shell++) {  // its hood, and a little lower the inside of that
            const float in = shell ? .008f : 0;
            std::vector<uint32_t> before;
            for (int k = 0; k <= K; k++) {
                const float t = float(k) / K, x = lerp(x0, x1, t), h = (.1f - in) * (1 - .83f * t * t);
                std::vector<uint32_t> now;
                for (int i = 0; i <= N; i++) {
                    const float a = PI * float(i) / N, ca = std::cos(a), sa = std::sin(a);
                    const vec3 p(x + .05f * (1 - sa) * (1 - t), top - .02f + h * std::pow(sa, .5f),
                                 side + (w - in) * ca),
                        n = normalize(vec3(.12f, std::pow(sa, .7f) + .05f, ca * .6f)) * (shell ? -1.f : 1.f);
                    now.push_back(put(m, p, n, shell ? PIT : SOFT));
                }
                for (int i = 0; i < N && k; i++) {
                    m.tri(before[size_t(i)], now[size_t(i)], now[size_t(i) + 1]);
                    m.tri(before[size_t(i)], now[size_t(i) + 1], before[size_t(i) + 1]);
                }
                before = now;
            }
        }
        blob(m, {front + .04f, top - .055f, side}, {.056f, .045f, w}, .25f, SOFT, 6);
        const vec3 v = normalize(vec3(.32f, .95f, 0)), n(-v.y, v.x, 0);
        const Board f_{m, {at, top, side}, R, v, n};  // the shader turns the needles about places that depend on this
        f_.box(-w + .008f, -.068f, w - .008f, .062f, 0, PIANO);
        dial(f_, -.083f, false);
        dial(f_, .083f, true);
        f_.box(-.0185f, -.034f, .0185f, .034f, .002f, lit(18, 26, 38));
        f_.box(-.013f, .014f, .013f, .018f, .003f, lit(120, 170, 220));
        for (int i = 0; i < 5; i++)
            f_.box(-.0145f + .0062f * float(i), -.026f, -.010f + .0062f * float(i), -.018f, .003f,
                   i < 4 ? lit(110, 200, 130) : lit(50, 58, 66));
        steering(m, {front - .28f, top - .02f, side}, .185f);
    }

    {  // the screen
        const vec3 v = normalize(vec3(.2f, 1, 0)), n(-v.y, v.x, 0);
        const Board s{m, {front - .03f, top + .035f, 0}, R, v, n};
        blob(m, s.at(0, 0, -.006f), {.011f, .079f, .131f}, .16f, PIANO, 7, -.197f);
        chart(s, .12f, .068f);
    }
    {  // what stands between the seats
        const float x1 = d.console(), x0 = d.seats[0] - .3f, y = d.hip + .05f, w = .105f;
        const std::vector<vec2> p = {
            {x1 - .012f, top - .118f}, {x1 - .03f, top - .2f}, {x1 - .06f, std::max(y + .06f, top - .27f)},
            {x1 - .1f, y + .012f},     {x1 - .15f, y},         {x0 + .2f, y}};
        sweep(m, p, -w, w, HARD);
        for (float s : {-1.f, 1.f})  // its walls
            for (size_t i = 0; i + 1 < p.size(); i++) {
                const vec3 a(p[i].x, p[i].y, s * w), c(p[i + 1].x, p[i + 1].y, s * w), g(p[i + 1].x, floor_, s * w),
                    e(p[i].x, floor_, s * w);
                if (s > 0) sheet(m, a, c, g, e, HARD);
                else sheet(m, c, a, e, g, HARD);
            }
        const Board knobs{
            m, {x1 - .0205f, top - .166f, 0}, R, normalize(vec3(.21f, .97f, 0)), normalize(vec3(-.97f, .21f, 0))};
        knobs.box(-.098f, -.026f, .098f, .026f, .001f, PIANO);
        for (float z : {-.066f, 0.f, .066f}) {
            knobs.ring({z, 0}, 0, .0175f, 0, 2 * PI, .016f, HARD, 18);
            knobs.ring({z, 0}, .0175f, .0205f, 0, 2 * PI, .013f, SILVER, 18);
            knobs.line({z, .006f}, {z, .016f}, .002f, .0165f, lit(226, 230, 236));
        }
        blob(m, {x0 + .12f, y + .085f, 0}, {.17f, .035f, .085f}, .35f, SOFT, 6);  // the box to rest an arm on
        {                                                                         // the gear lever in its bag
            const vec3 g = d.knob();
            const Look bag = moving(M_LEVER, SOFT), rod = moving(M_LEVER, SILVER), ball = moving(M_LEVER, PIANO);
            blob(m, {g.x + .015f, y + .012f, 0}, {.048f, .034f, .043f}, .8f, bag, 8);
            pipe(m, {{g.x + .015f, y + .03f, 0}, g - vec3(0, .012f, 0)}, .007f, 8, rod);
            blob(m, g - vec3(0, .031f, 0), {.012f, .006f, .012f}, .8f, rod, 6);
            blob(m, g, {.0235f, .029f, .022f}, .82f, ball, 10);
            const vec3 u(0, 0, 1), v(1, 0, 0), t = g + vec3(0, .0292f, 0);  // which way the gears lie
            const Look line = moving(M_LEVER, lit(206, 212, 220));
            const Board on{m, t, u, v, {0, 1, 0}};
            for (float z : {-.008f, 0.f, .008f}) on.line({z, -.008f}, {z, .008f}, .0014f, .0002f, line);
            on.line({-.008f, 0}, {.008f, 0}, .0014f, .0003f, line);
        }
        const vec3 h0(x1 - .62f, y + .01f, .05f), h1(x1 - .45f, y + .05f, .05f);  // the hand brake
        pipe(m, {h0, h1}, .011f, 7, HARD);
        pipe(m, {mix(h0, h1, .4f), h1 + vec3(.02f, .005f, 0)}, .0155f, 8, SOFT);
        for (float x : {x1 - .195f, x1 - .272f})  // for a cup of coffee
            for (int i = 0; i < 20; i++) {
                const float a = 2 * PI * float(i) / 20, c = 2 * PI * float(i + 1) / 20;
                const vec3 o(x, y + .0015f, -.042f), p0(std::cos(a) * .036f, 0, std::sin(a) * .036f),
                    p1(std::cos(c) * .036f, 0, std::sin(c) * .036f);
                const uint32_t q = put(m, o, {0, 1, 0}, PIT);
                put(m, o + p1, {0, 1, 0}, PIT), put(m, o + p0, {0, 1, 0}, PIT);
                m.tri(q, q + 1, q + 2);
                sheet(m, o + p1 + U * .002f, o + p1 * 1.08f + U * .002f, o + p0 * 1.08f + U * .002f, o + p0 + U * .002f,
                      SILVER);
            }
    }

    chair(m, d.seats[0], d.hip, side, .25f, false);
    chair(m, d.seats[0], d.hip, -side, .25f, false);
    if (d.seats[1] > -8) {
        chair(m, d.seats[1], d.hip, 0, half - .06f, true);
        const float shelf = f.deck(back) - .03f, from = d.seats[1] - .27f;
        if (from > back + .1f)
            sheet(m, {back, shelf, half}, {from, shelf, half}, {from, shelf, -half}, {back, shelf, -half}, HARD);
    }
    // the mirror behind the windscreen, on its foot, and the visors
    const vec2 t = f.screen.foot + f.st * (f.sl * .84f);
    const vec3 c(t.x - .07f, t.y - .025f, 0);
    blob(m, c, {.016f, .034f, .115f}, .45f, PIANO, 6);
    pipe(m, {c + vec3(.01f, .01f, 0), c + vec3(.045f, .05f, 0)}, .009f, 5, HARD);
    std::vector<vec3> rim;
    for (vec2 q : bar(0, 0, .108f, .028f, .018f)) rim.push_back(c + vec3(-.0163f, q.y, q.x));
    looking(m, c + vec3(-.0163f, 0, 0), rim, eyesIn(d), {-1, -.04f, 0}, 0, MIRROR);
    for (float z : {side, -side}) {
        const float x = f.screen.top.x - .1f;
        const Spot r = b.lift(TOP, x, std::fabs(z)), e = b.lift(TOP, x + .07f, std::fabs(z) + .15f);
        if (r.ok && e.ok)
            blob(m, {x, std::min(r.p.y - .045f, e.p.y - .03f), z}, {.07f, .008f, .17f}, .3f, PALE, 5, -.16f);
    }
}

}  // namespace body
}  // namespace vv
