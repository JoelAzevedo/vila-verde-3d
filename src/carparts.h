// What the drawings of the cars consist of, and small solids to furnish them with.
#pragma once
#include "bodywork.h"

namespace vv {
namespace body {

struct Post {  // a pillar between the side windows: where it stands on the belt line, where it ends, how wide it is
    float low, high, width;
};
struct Lamp {
    std::vector<vec3> outline;           // round the corner of the car: distance from the middle, height, radius
    std::vector<vec3> eyes;              // projectors: distance, height, radius
    std::vector<std::vector<vec2>> led;  // light strips
};
struct Area {
    std::vector<vec3> outline;
    Look look;
    float in = 0;
    bool mesh = false;
};
struct Design {
    Shape s;
    CarFacts facts;
    float gap = .027f, frame = .045f;  // from the belt line to the glass; roof frame and pillars beside it
    std::vector<vec3> windows;         // the side windows end here
    std::vector<Post> posts;
    bool chrome = false;
    std::vector<std::vector<vec3>> doors;
    std::vector<vec2> handles;
    View screenView = TOP, backView = REAR;
    vec2 screen{.02f, .955f}, back{.05f, .93f};  // which part of its sheet is glass
    float screenSide = .05f, backSide = .07f;
    float darkFrom = -9;  // tinted glass behind this
    bool noBack = false;
    Lamp head;
    std::vector<vec3> tail, tailIn, tailBlink, tailBack;
    std::vector<Area> front, rear, frontWrap, rearWrap, sides;
    std::vector<std::vector<vec3>> lines, frontLines, rearLines;  // more shut lines: side view, round front and rear
    float bonnet = .1f, bonnetSide = .13f;  // its front edge behind the nose, its sides inside the body's
    vec2 plateF{.45f, 0}, plateR{.8f, 0};   // height
    float dash = .3f, seats[2] = {-.05f, -.88f}, hip = .5f;
    bool rails = false, cladding = false, fin = true, wiper = true;
    float spoiler = 0;  // how far the roof runs out over the rear window
    bool rearWiper = false;
    bool guides = false;      // a band of light along the edge of the tail lamps
    float splitter = 0;       // height of the unpainted lip under the front bumper
    bool sensors = false;     // in the bumpers
    float pipes[2] = {0, 0};  // the exhaust, metres to the right of the middle; 0: out of sight
    float badge[2] = {0, 0};  // how high the badge sits in front and at the back; 0: none
    vec2 flap{0, 0};          // the cover over the mouth of the tank, on the right
    int spokes = 5;
    float rim = .68f;
    Look rimLook{M_RIM, {176, 178, 181, 175}};
    bool cover = false;  // plastic wheel cover
    vec3 mirror{0, 0, 0};
    std::function<void(Builder&, Mesh&)> more;

    float console() const { return s.screen.foot.x - dash + .03f; }  // where that between the seats begins, under the dashboard
    vec3 knob() const { return {console() - .375f, hip + .197f, 0}; }
};

// ---- small solids
// A rounded box, a cushion or an egg: e = 1 is an ellipsoid, smaller values have flatter sides.
inline void blob(Mesh& m, vec3 c, vec3 half, float e, const Look& k, int n, float lean = 0, float turn = 0,
                 float taper = 0) {
    auto pw = [](float v, float p) { return (v < 0 ? -1.f : 1.f) * std::pow(std::fabs(v), p); };
    const int U = n * 2, V = n;
    const float cl = std::cos(lean), sl = std::sin(lean), ct = std::cos(turn), st = std::sin(turn);
    const uint32_t b = uint32_t(m.v.size());
    for (int j = 0; j <= V; j++)
        for (int i = 0; i <= U; i++) {
            const float v = PI * (float(j) / float(V) - .5f), u = 2 * PI * float(i) / float(U);
            const float cv = std::cos(v), sv = std::sin(v), cu = std::cos(u), su = std::sin(u);
            vec3 p(half.x * pw(cv, e) * pw(cu, e), half.y * pw(sv, e), half.z * pw(cv, e) * pw(su, e));
            vec3 q = normalize(vec3(pw(cv, 2 - e) * pw(cu, 2 - e) / half.x, pw(sv, 2 - e) / half.y,
                                    pw(cv, 2 - e) * pw(su, 2 - e) / half.z));
            if (taper != 0) {  // smaller towards one end of z
                const float s = 1 - std::fabs(taper) * smoothst(-1, 1, p.z / half.z * (taper < 0 ? -1.f : 1.f));
                p.x *= s;
                p.y *= s;
                q = normalize(q + vec3(0, 0, taper * .5f * (1 - q.z * q.z)));
            }
            auto rot = [&](vec3 a) {
                a = vec3(a.x * cl - a.y * sl, a.x * sl + a.y * cl, a.z);  // leans back
                return vec3(a.x * ct + a.z * st, a.y, a.z * ct - a.x * st);
            };
            put(m, c + rot(p), rot(q), k);
        }
    for (int j = 0; j < V; j++)
        for (int i = 0; i < U; i++) {
            const uint32_t q = b + uint32_t(j * (U + 1) + i), r = q + uint32_t(U) + 1;
            m.tri(q, r, r + 1);
            m.tri(q, r + 1, q + 1);
        }
}
// Turned on a lathe round an axle that points along z; the profile gives radius and z.
inline void lathe(Mesh& m, vec3 c, const std::vector<vec2>& prof, int n, const Look& k, float sz = 1) {
    for (size_t j = 0; j + 1 < prof.size(); j++) {
        const vec2 a = prof[j], b = prof[j + 1], d = normalize(b - a);
        auto dir = [&](size_t at) {  // smooth where the profile bends gently
            vec2 o(d.y, -d.x);
            if (at > 0 && at + 1 < prof.size()) {
                const vec2 u = normalize(prof[at] - prof[at - 1]), v = normalize(prof[at + 1] - prof[at]);
                if (dot(u, v) > .6f) o = normalize(vec2(u.y + v.y, -(u.x + v.x)));
            }
            return o;
        };
        const vec2 na = dir(j), nb = dir(j + 1);
        const uint32_t f = uint32_t(m.v.size());
        for (int i = 0; i <= n; i++) {
            const float w = 2 * PI * float(i) / float(n), co = std::cos(w), si = std::sin(w);
            Look one = k;
            if (k.mat == M_TYRE) one.c.a = uint8_t(255 * i / n);  // the shader draws treads and letters round it
            put(m, c + vec3(co * a.x, si * a.x, sz * a.y), {co * na.x, si * na.x, sz * na.y}, one);
            put(m, c + vec3(co * b.x, si * b.x, sz * b.y), {co * nb.x, si * nb.x, sz * nb.y}, one);
        }
        for (int i = 0; i < n; i++) {
            const uint32_t q = f + uint32_t(i) * 2;
            m.tri(q, q + 2, q + 3);
            m.tri(q, q + 3, q + 1);
        }
    }
}
inline void pipe(Mesh& m, const std::vector<vec3>& p, float r, int n, const Look& k) {
    uint32_t before = 0;
    vec3 side(0, 0, 0);
    for (size_t i = 0; i < p.size(); i++) {
        const vec3 d = normalize((i + 1 < p.size() ? p[i + 1] : p[i]) - (i ? p[i - 1] : p[i]));
        vec3 s = i ? normalize(side - d * dot(side, d))
                   : normalize(cross(d, std::fabs(d.y) < .9f ? vec3(0, 1, 0) : vec3(1, 0, 0)));
        side = s;
        const vec3 t = cross(d, s);
        const uint32_t f = uint32_t(m.v.size());
        for (int j = 0; j <= n; j++) {
            const float w = 2 * PI * float(j) / float(n);
            const vec3 q = s * std::cos(w) + t * std::sin(w);
            put(m, p[i] + q * r, q, k);
        }
        if (i)
            for (int j = 0; j < n; j++) {
                const uint32_t a = before + uint32_t(j), b = f + uint32_t(j);
                m.tri(a, a + 1, b + 1);
                m.tri(a, b + 1, b);
            }
        before = f;
    }
}
inline void sheet(Mesh& m, vec3 a, vec3 b, vec3 c, vec3 d, const Look& k) {
    const vec3 n = normalize(cross(b - a, d - a));
    const uint32_t q = put(m, a, n, k);
    put(m, b, n, k);
    put(m, c, n, k);
    put(m, d, n, k);
    m.tri(q, q + 1, q + 2);
    m.tri(q, q + 2, q + 3);
}
inline void crate(Mesh& m, vec3 lo, vec3 hi, const Look& k) {
    const vec3 p[8] = {{lo.x, lo.y, lo.z}, {hi.x, lo.y, lo.z}, {hi.x, lo.y, hi.z}, {lo.x, lo.y, hi.z},
                       {lo.x, hi.y, lo.z}, {hi.x, hi.y, lo.z}, {hi.x, hi.y, hi.z}, {lo.x, hi.y, hi.z}};
    sheet(m, p[3], p[2], p[6], p[7], k);
    sheet(m, p[1], p[0], p[4], p[5], k);
    sheet(m, p[2], p[1], p[5], p[6], k);
    sheet(m, p[0], p[3], p[7], p[4], k);
    sheet(m, p[7], p[6], p[5], p[4], k);
}

// The glass of a mirror with its middle at c and this rim, turned so that who has the eyes at `eye` looks along `back`
// in it. bend: how much it bulges, 1 / radius. The glass itself stays flat, only what it shows turns.
inline void looking(Mesh& m, vec3 c, const std::vector<vec3>& rim, vec3 eye, vec3 back, float bend, const Look& k) {
    const vec3 n = normalize(normalize(back) - normalize(c - eye));
    auto one = [&](vec3 q) { return put(m, q, normalize(n + (q - c - n * dot(q - c, n)) * bend), k); };
    const uint32_t first = one(c);
    for (vec3 q : rim) one(q);
    for (uint32_t i = 0; i < rim.size(); i++) m.tri(first, first + 1 + i, first + 1 + (i + 1) % uint32_t(rim.size()));
}
// Where the driver's eyes are, for the driver on the left.
inline vec3 eyesIn(const Design& d) { return {d.seats[0] + .1f, d.hip + .62f, -d.s.W * .205f}; }

constexpr float COLUMN = .437f;           // how far the steering wheel leans, radians
void cabin(Builder& b, const Design& d);  // what one sees through the windows, and from the seats: cabin.cpp
// A heart, the sign that lovers here stitched on their handkerchiefs: the badge of all these cars. u and v span its
// plane.
void heart(Mesh& m, vec3 c, vec3 u, vec3 v, float size, const Look& rim, const Look& field);

}  // namespace body
}  // namespace vv
