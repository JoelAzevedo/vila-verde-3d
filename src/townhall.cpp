// The town hall: long storeys of granite panels between two drums of dark sheet metal, each with a tall window in a box
// that leans out of it. The offices at the back look through louvres; a tower of glass stands at the south-western
// corner, a white wing with a stair behind glass at the northern end. Corners, joints and heights were worked out from
// street pictures of May 2024 and June 2026 taken from twelve places all round it. All heights are above the sea.
// Places are given along the grid of the square: u northwards along the avenue, v eastwards across it.
#include "carve.h"
#include "facade.h"
#include "hours.h"
#include "text.h"

namespace vv {
static const float OFFICE = hours::mark(hours::usual("office", 1));  // its lamps burn as long as people work there

namespace {

const Color STONE(214, 209, 198), PALE(247, 246, 241), JOINT(150, 146, 137), GRIME(92, 86, 84), SHEET(104, 104, 109),
    SEAM(52, 53, 57), SILVER(190, 194, 196), SILL(150, 154, 154), RIBS(196, 197, 203), PANE(118, 150, 148, 64),
    DARKPANE(64, 80, 84, 255), BLADE(142, 146, 148), POST(98, 102, 104), DECK(150, 150, 146);
constexpr float ROOF = 91.45f, WHITE_ROOF = 91.85f, DRUM = 92.65f, BOX = 93.5f;
vec2 at(float u, float v) { return {u * .29705f + v * .95486f, u * .95486f - v * .29705f}; }
// The corners towards the square, one after another from the southern pavilion to the white block.
const vec2 FRONT[] = {at(-106.3f, 10.45f), at(-103.15f, 10.37f), at(-103.3f, -20.5f), at(-97.75f, -25.45f),
                      at(-74.65f, -25.6f), at(-74.73f, -20.42f), at(-58.92f, -20.94f)};
const vec2 SOUTHDRUM(-23.3f, -114.3f), NORTHDRUM(-42.2f, -42.75f);
constexpr float ROUND = 2.58f;

struct Hall {
    const World& w;
    Mesh& m;
    float up;  // the ground of the model less the ground that was measured
    float lo;
    mutable float shrink = 1;  // the back was measured from places that lay a little nearer than supposed

    float z(float h) const { return (h < 81 ? h : 81 + (h - 81) * shrink) + up; }
    // Dark sheet metal in courses of 49 cm, counted from the top, with the joints of the courses above each other.
    void sheets(const Wall& q, float a, float b, float z0, float z1, float top, float wide = 2.1f) const {
        if (b - a < .02f) return;
        for (float t = top; t > z0; t -= t == top ? .43f : .49f) {
            const float hi = std::min(t, z1), low = std::max(t - (t == top ? .43f : .49f), z0);
            if (hi - low < .01f) continue;
            for (float u = a; u < b - .01f;) {
                const float e = std::min(b, (std::floor(u / wide + 1e-3f) + 1) * wide),
                            tone = .95f + .1f * hash2(int(u * 7), int(t * 10), int(q.a.x * 3));
                q.rect(m, u, e, low, hi, 0, M_PLAIN, SHEET.scale(tone));
                if (e < b - .05f) q.rect(m, e - .004f, e + .004f, low, hi, .003f, M_PLAIN, SEAM);
                u = e;
            }
            if (low > z0 + .02f) q.rect(m, a, b, low - .006f, low + .006f, .003f, M_PLAIN, SEAM);
        }
    }
    // Panels of granite, 1.25 x .6 m, black where the rain runs down from the roof.
    void granite(const Wall& q, float a, float b, float z0, float z1, float rain = 1) const {
        if (b - a < .02f || z1 - z0 < .02f) return;
        q.rect(m, a, b, z0, z1, 0, M_PLASTER, STONE);
        for (float u = std::ceil(a / 1.25f) * 1.25f; u < b - .02f; u += 1.25f)
            if (u > a + .02f) q.rect(m, u - .006f, u + .006f, z0, z1, .004f, M_PLAIN, JOINT);
        for (float v = z1 - .55f; v > z0; v -= .6f) q.rect(m, a, b, v - .006f, v + .006f, .004f, M_PLAIN, JOINT);
        if (rain <= 0) return;
        for (float u = a + .04f; u < b - .15f; u += .1f) {
            const float r = hash2(int(u * 50), int(q.a.x * 10), 5), e = hash2(int(u * 1.3f), int(q.a.x * 10), 6),
                        l = (.1f + (.35f + 1.5f * e) * r * r) * rain;
            q.rect(m, u, std::min(b, u + .05f + .1f * r), std::max(z0, z1 - .05f - l), z1 - .05f, .006f, M_PLASTER,
                   mix(STONE, GRIME, .2f + .65f * e * std::min(1.f, rain)));
        }
        q.slab(m, a, b, z1 - .05f, z1, 0, .03f, M_PLASTER, STONE.scale(.8f));
    }
    void plain(const Wall& q, float a, float b, float z0, float z1) const {
        q.rect(m, a, b, z0, z1, 0, M_PLASTER, PALE);
    }
    // Offices behind louvres: three storeys of glass with ribbed metal between them. The blades hang from thin posts in
    // front of the wall, one post every 2.55 m.
    void louvres(const Wall& q, float a, float b) const {
        static const float AT[] = {80.5f, 82.f, 83.2f, 85.45f, 87.25f, 89.4f, 90.f};
        granite(q, a, b, lo, z(AT[0]), 0);
        for (int k = 0; k < 6; k++) {
            const float z0 = z(AT[k]), z1 = z(AT[k + 1]);
            if (k % 2) {  // smooth sheets of pale aluminium, one to a pair of posts
                for (float u = a; u < b - .01f; u += 2.55f) {
                    const float e = std::min(b, u + 2.55f);
                    q.rect(m, u, e, z0, z1, 0, M_PLAIN, RIBS.scale(.97f + .05f * hash2(int(u * 3), k, 9)));
                    q.rect(m, e - .012f, e, z0, z1, .003f, M_PLAIN, RIBS.scale(.5f));
                }
                continue;
            }
            recess(m, q, a, b, z0, z1, .14f, M_CURTAIN, k == 0 ? Color(96, 112, 112) : Color(132, 158, 172), RIBS);
            for (float u = a; u < b + .01f; u += 1.275f)
                q.slab(m, std::max(a, u - .035f), std::min(b, u + .035f), z0, z1, -.14f, -.08f, M_PLAIN, SILL);
            for (float t : {.3f, .57f})
                if (k) q.slab(m, a, b, lerp(z0, z1, t) - .025f, lerp(z0, z1, t) + .025f, -.14f, -.09f, M_PLAIN, SILL);
        }
        granite(q, a, b, z(AT[6]), ROOF + up, 1);
        const float step = LIGHT ? .27f : .135f, high = LIGHT ? .05f : .024f;
        for (float v = AT[0] + .06f; v < 90.05f; v += step)
            q.slab(m, a - .3f, b, z(v), z(v) + high, .5f, .57f, M_PLAIN, BLADE);
        for (float u = a; u < b + .01f; u += 2.55f) {
            q.slab(m, u - .03f, u + .03f, z(AT[0]) - .15f, z(90.1f), .4f, .5f, M_PLAIN, POST);
            for (float v : {82.6f, 86.3f, 89.7f})
                q.slab(m, u - .025f, u + .025f, z(v), z(v) + .07f, 0, .4f, M_PLAIN, POST);
        }
    }
    // A thing with straight sides that is taller than its surroundings.
    void crown(Ring r, float from, float top, Mat mt, Color c) const {
        makeCCW(r);
        walls(m, r, from, top, mt, c);
        flatRoof(m, r, top - .3f, .3f, c, DECK);
    }

    vec2 onDrum(vec2 c, float compass, float r = ROUND) const {
        const float a = compass * PI / 180;
        return c + vec2(std::sin(a), std::cos(a)) * r;
    }
    // One end of the building: a drum from the compass direction `from` round to `to`, two ribbons of windows and the
    // box window that looks along `axis`. `side` is the sign of the way from `from` to `to`.
    Ring drum(vec2 c, float from, float to, float axis) const {
        const float way = to > from ? 1.f : -1.f;
        const int n = int(std::fabs(to - from) / 9 + .5f);
        Ring line;
        for (int k = 0; k <= n; k++) line.push_back(onDrum(c, lerp(from, to, float(k) / float(n))));
        // three double windows on each storey, 48 degrees wide, thick silver posts between them
        const float first = axis - way * 76.f;  // where the outermost window begins on the side of `from`
        static const float LOW[] = {80.55f, 83.8f}, HIGH[] = {81.42f, 84.75f};
        auto wall = [&](float a, float b, float z0, float z1) {
            const int k = std::max(1, int(std::fabs(b - a) / 9 + .5f));
            for (int i = 0; i < k; i++) {
                const vec2 p = onDrum(c, lerp(a, b, float(i) / float(k))),
                           e = onDrum(c, lerp(a, b, float(i + 1) / float(k)));
                const Wall q = way > 0 ? Wall(e, p) : Wall(p, e);
                sheets(q, 0, q.L, z0, z1, z(DRUM), 9);
            }
        };
        wall(from, to, lo, z(LOW[0]));
        wall(from, to, z(HIGH[0]), z(LOW[1]));
        wall(from, to, z(HIGH[1]), z(87.55f));
        wall(from, axis - way * 29.7f, z(87.55f), z(DRUM));  // open behind the box
        wall(axis + way * 29.7f, to, z(87.55f), z(DRUM));
        auto strip = [&](float a, float b, float r, float z0, float z1, Mat mt,
                         Color col) {  // a piece of the round wall
            const int s = std::max(1, int(std::fabs(b - a) / 8 + .9f));
            for (int k = 0; k < s; k++) {
                const vec2 p = onDrum(c, lerp(a, b, float(k) / float(s)), r),
                           e = onDrum(c, lerp(a, b, float(k + 1) / float(s)), r);
                const Wall q = b > a ? Wall(e, p) : Wall(p, e);
                q.rect(m, 0, q.L, z0, z1, 0, mt, col);
            }
        };
        for (int f = 0; f < 2; f++) {
            const float z0 = z(LOW[f]), z1 = z(HIGH[f]);
            strip(from, to, ROUND - .1f, z0, z1, M_PLAIN, SILVER.scale(.8f));
            strip(from, to, ROUND + .012f, z0 - .04f, z0 + .035f, M_PLAIN, SILVER);
            strip(from, to, ROUND + .012f, z1 - .035f, z1 + .04f, M_PLAIN, SILVER);
            for (int k = 0; k < 3; k++) {
                const float a = first + way * (52.f * float(k)), b = a + way * 46.f, mid = (a + b) / 2;
                strip(a, b, ROUND - .05f, z0, z1, M_CURTAIN, PANE);
                for (float t : {a, mid, b}) strip(t - way, t + way, ROUND + .005f, z0, z1, M_PLAIN, SILVER);
            }
            for (int k = 0; k <= 3; k++) {  // posts
                const float a = first + way * (52.f * float(k) - 6), b = a + way * 6.f;
                strip(k ? a : from, k < 3 ? b : to, ROUND, z0, z1, M_PLAIN, k % 3 ? SILVER : SHEET);
            }
        }
        box(c, axis);
        return line;
    }
    // The leaning box: 2.57 m wide, a frame of sheet metal round six panes one above the other.
    void box(vec2 c, float axis) const {
        const float a = axis * PI / 180, H = 1.285f, z0 = z(87.5f), z1 = z(BOX);
        const vec2 f(std::sin(a), std::cos(a)),
            r(f.y, -f.x);                             // forward, and to the right as seen from outside: r = left?
        auto P = [&](float s, float v, float deep) {  // s across, v 0 below and 1 at the top, deep behind the front
            return toWorld(c + r * (s * H) + f * (lerp(2.4f, 3.25f, v) - deep), lerp(z0, z1, v));
        };
        const vec3 F(f.x, 0, -f.y), R(r.x, 0, -r.y);
        auto face = [&](float s0, float s1, float v0, float v1, float deep, Mat mt, Color col) {
            m.quad(P(s0, v0, deep), P(s1, v0, deep), P(s1, v1, deep), P(s0, v1, deep), normalize(F + vec3(0, -.14f, 0)),
                   mt, col, {s0 * H, lerp(z0, z1, v0)}, {s1 * H, lerp(z0, z1, v1)});
        };
        const float in = .74f, v0 = .02f, v1 = .915f, deep = .42f;
        face(-1, 1, v1, 1, 0, M_PLAIN, SHEET);
        face(-1, 1, 0, v0, 0, M_PLAIN, SHEET);
        face(-1, -in, v0, v1, 0, M_PLAIN, SHEET);
        face(in, 1, v0, v1, 0, M_PLAIN, SHEET);
        for (int k = 1; k < 12; k++) {
            const float v = float(k) / 12;
            for (float s : {-1.f, in}) face(s, s < 0 ? -in : 1.f, v - .0015f, v + .0015f, -.004f, M_PLAIN, SEAM);
        }
        face(-in, in, v0, v1, deep, M_CURTAIN, Color(PANE.r, PANE.g, PANE.b, 255));
        for (int k = 0; k <= 6; k++) {
            const float v = lerp(v0, v1, float(k) / 6);
            face(-in, in, std::max(v0, v - .005f), std::min(v1, v + .005f), deep - .05f, M_PLAIN, SILVER);
        }
        for (float s : {-1.f, 1.f}) {  // inner faces of the frame, then the sides, which run back into the drum
            m.quad(P(s * in, v0, deep), P(s * in, v0, 0), P(s * in, v1, 0), P(s * in, v1, deep), R * -s, M_PLAIN,
                   SHEET.scale(.86f), {0, 0}, {deep, 5});
            const float back = 1.9f;
            const vec3 a0 = P(s, 0, 0), b0 = toWorld(c + r * (s * H) + f * (2.4f - .3f), z0), a1 = P(s, 1, 0),
                       b1 = toWorld(c + r * (s * H) + f * (3.25f - back), z1);
            m.quad(a0, b0, b1, a1, R * s, M_PLAIN, SHEET.scale(.95f), {0, 0}, {1, 6});
            for (int k = 1; k < 12; k++) {
                const float v = float(k) / 12;
                const vec3 g = R * (s * .004f), p = mix(a0, a1, v) + g, e = mix(b0, b1, v) + g, d(0, .009f, 0);
                m.quad(p - d, e - d, e + d, p + d, R * s, M_PLAIN, SEAM, {0, 0}, {1, 1});
            }
        }
        m.quad(P(-in, v1, 0), P(in, v1, 0), P(in, v1, deep), P(-in, v1, deep), {0, -1, 0}, M_PLAIN, SHEET.scale(.7f),
               {0, 0}, {1, 1});
        m.quad(P(-in, v0, 0), P(in, v0, 0), P(in, v0, deep), P(-in, v0, deep), {0, 1, 0}, M_PLAIN, SHEET, {0, 0},
               {1, 1});
        m.quad(P(-1, 1, 0), P(1, 1, 0), P(1, 1, 1.9f), P(-1, 1, 1.9f), {0, 1, 0}, M_PLAIN, SHEET, {0, 0}, {1, 1});
        m.quad(P(-1, 0, 0), P(1, 0, 0), P(1, 0, .3f), P(-1, 0, .3f), {0, -1, 0}, M_PLAIN, SHEET.scale(.7f), {0, 0},
               {1, 1});
    }

    void southPavilion() const {
        const Wall q({-20.92f, -115.33f}, {-17.74f, -104.78f});
        const float top = z(DRUM);
        struct Slit {
            float a, b;
        };
        static const Slit SLITS[] = {{5.65f, 6.08f}, {6.85f, 7.27f}};
        sheets(q, 0, SLITS[0].a, lo, top, top);
        sheets(q, SLITS[0].b, SLITS[1].a, lo, top, top, 9);
        sheets(q, SLITS[1].b, q.L, lo, top, top);
        for (const Slit& s : SLITS) {  // white panels and panes in turn; the roof is notched above them
            const float foot = z(83.7f), head = top - .5f, deep = .16f;
            sheets(q, s.a, s.b, lo, foot, top, 9);
            static const float AT[] = {83.7f, 85.38f, 87.38f, 89.02f};
            for (int k = 0; k < 4; k++) {
                const float a = z(AT[k]), b = k < 3 ? z(AT[k + 1]) : head;
                q.rect(m, s.a, s.b, a, b, -deep, k % 2 ? M_PLASTER : M_CURTAIN, k % 2 ? PALE : DARKPANE);
                q.slab(m, s.a, s.b, b - .02f, b + .02f, -deep, -deep + .03f, M_PLAIN, SEAM);
            }
            for (int k = 0; k < 2; k++) {
                const float u = k ? s.b : s.a, o = k ? -1.f : 1.f;
                m.quad(q.P(u, foot, -deep), q.P(u, foot, 0), q.P(u, top, 0), q.P(u, top, -deep), q.D() * o, M_PLAIN,
                       SHEET.scale(.7f), {0, 0}, {deep, 8});
            }
            m.quad(q.P(s.a, foot, -deep), q.P(s.b, foot, -deep), q.P(s.b, foot, 0), q.P(s.a, foot, 0), {0, 1, 0},
                   M_PLAIN, SHEET, {0, 0}, {1, 1});
        }
        // the end towards the square: white, with two low windows across it in a frame of metal
        const Wall e({-17.74f, -104.78f}, {-20.95f, -103.81f});
        const float in = .34f, cap = z(92.f);
        sheets(e, 0, in, lo, top, top, 9);
        e.slab(m, -.02f, e.L, cap, top, -.02f, .16f, M_PLAIN, SHEET);
        static const float AT[] = {84.62f, 85.07f, 88.45f, 88.95f};
        plain(e, in, e.L, lo, z(AT[0]));
        plain(e, in, e.L, z(AT[1]), z(AT[2]));
        plain(e, in, e.L, z(AT[3]), cap);
        for (int k = 0; k < 4; k += 2) {
            recess(m, e, in, e.L, z(AT[k]), z(AT[k + 1]), .12f, M_CURTAIN,
                   Color(DARKPANE.r, DARKPANE.g, DARKPANE.b, 58), SEAM);
            for (float v : {AT[k], AT[k + 1]}) e.slab(m, in, e.L, z(v) - .035f, z(v) + .035f, 0, .02f, M_PLAIN, SEAM);
        }
        const Ring line = drum(SOUTHDRUM, 113.2f, 272, 196.6f);
        const Wall west({-25.26f, -111.94f}, line.back());
        sheets(west, 0, west.L, lo, top, top, 9);
        Ring r = {{-17.74f, -104.78f}, {-20.95f, -103.81f}, {-23.2f, -107.6f}, {-25.26f, -111.94f}};
        r.insert(r.end(), line.rbegin(), line.rend());
        for (auto [a, b] : {std::pair<vec2, vec2>{r[1], r[2]}, {r[2], r[3]}}) {  // what looks over the other roofs
            const Wall s(a, b);
            s.rect(m, 0, s.L, z(91.3f), top, 0, M_PLAIN, SHEET);
        }
        makeCCW(r);
        flatRoof(m, r, top - .55f, 0, SHEET, DECK);
    }

    void northEnd() const {
        const float top = z(DRUM), white = z(91.9f);
        // the stair behind glass, under the end of the white roof
        {
            const Wall q({-35.97f, -48.65f}, {-40.96f, -47.15f});
            const float head = z(91.4f), foot = z(80.95f), deep = .3f, room = 2.6f;
            q.rect(m, 0, q.L, lo, foot, 0, M_PLASTER, PALE.scale(.84f));
            q.slab(m, -.02f, q.L, head, z(WHITE_ROOF), -.4f, .06f, M_PLASTER, PALE);
            const Color inside(206, 206, 200), step(172, 172, 168);
            q.rect(m, 0, q.L, foot, head, -room, M_PLASTER, inside);
            for (float u : {0.f, q.L})
                m.quad(q.P(u, foot, -room), q.P(u, foot, -deep), q.P(u, head, -deep), q.P(u, head, -room),
                       q.D() * (u > 0 ? -1.f : 1.f), M_PLASTER, inside, {0, 0}, {room, 10});
            m.quad(q.P(0, foot, -room), q.P(q.L, foot, -room), q.P(q.L, foot, 0), q.P(0, foot, 0), {0, 1, 0}, M_GRANITE,
                   step, {0, 0}, {q.L, room});
            for (int k = 0; k < 3; k++) {  // two flights a storey, landings at both ends
                const float a = foot + 3.5f * float(k), half = a + 1.75f;
                for (int s = 0; s < 2; s++) {
                    const float o0 = s ? -room + .1f : -1.45f, o1 = s ? -1.55f : -deep - .15f, y0 = s ? half : a,
                                y1 = s ? a + 3.5f : half, u0 = s ? q.L - 1.1f : 1.1f, u1 = s ? 1.1f : q.L - 1.1f;
                    if (y1 > head - .4f) continue;
                    const vec3 A = q.P(u0, y0, o0), B = q.P(u1, y1, o0), C = q.P(u1, y1, o1), D = q.P(u0, y0, o1),
                               t(0, .22f, 0);
                    m.quad(A, D, C, B, {0, 1, 0}, M_GRANITE, step, {0, 0}, {3, 1});
                    m.quad(A - t, B - t, C - t, D - t, {0, -1, 0}, M_PLASTER, inside, {0, 0}, {3, 1});
                    m.quad(D - t, C - t, C + t, D + t, q.N(), M_PLASTER, inside, {0, 0}, {3, .4f});
                }
                q.slab(m, q.L - 1.1f, q.L - .02f, half - .2f, half, -room, -deep - .15f, M_PLASTER, inside);
                q.slab(m, .02f, 1.1f, a + 3.3f, std::min(a + 3.5f, head), -room, -deep - .15f, M_PLASTER, inside);
            }
            q.rect(m, 0, q.L, foot, head, -.12f, M_RAIL, Color(120, 156, 156, 60));
            for (int k = 0; k <= 3; k++) {
                const float u = clampv(q.L * float(k) / 3, .035f, q.L - .035f);
                q.slab(m, u - .035f, u + .035f, foot, head, -.14f, -.04f, M_PLAIN, POST);
            }
            for (int k = 0; k <= 16; k++) {
                const float v = lerp(foot + .03f, head - .03f, float(k) / 16);
                q.slab(m, 0, q.L, v - .025f, v + .025f, -.14f, -.05f, M_PLAIN, POST);
            }
        }
        // the drum
        {
            const Wall q({-40.96f, -47.15f}, {-39.62f, -42.93f});
            sheets(q, 0, q.L, lo, top, top);
            const Ring line = drum(NORTHDRUM, 94, -66, 17);
            const Wall s(line.back(), {-45.10f, -43.22f});
            sheets(s, 0, s.L, lo, top, top, 9);
            Ring r = {{-45.10f, -43.22f}, {-46.1f, -46.4f}, {-40.96f, -47.15f}};
            r.insert(r.end(), line.begin(), line.end());
            const Wall b({-46.1f, -46.4f}, {-40.96f, -47.15f});
            b.rect(m, 0, b.L, z(91.3f), top, 0, M_PLAIN, SHEET);
            makeCCW(r);
            flatRoof(m, r, top - .3f, 0, SHEET, DECK);
        }
        shrink = .963f;
        // the white end with slits of glass and a shop window on both sides of the corner
        for (int k = 0; k < 2; k++) {
            const Wall q =
                k ? Wall({-50.96f, -41.45f}, {-52.74f, -47.31f}) : Wall({-45.10f, -43.22f}, {-50.96f, -41.45f});
            const float a = k ? 3.7f : 2.1f, b = k ? 6.06f : 5.6f, s0 = k ? 3.62f : 1.85f, s1 = k ? 6.08f : 5.75f;
            static const float AT[] = {79.75f, 82.f, 84.85f, 85.2f, 87.42f, 87.8f, 89.9f, 90.28f};
            float at = lo;
            for (int i = 0; i < 8; i += 2) {
                const float u0 = i ? a : s0, u1 = i ? b : s1, z0 = std::max(z(AT[i]), lo + .1f), z1 = z(AT[i + 1]);
                plain(q, 0, q.L, at, z0);
                plain(q, 0, u0, z0, z1);
                plain(q, u1, q.L, z0, z1);
                recess(m, q, u0, u1, z0, z1, .1f, i ? M_CURTAIN : M_PLAIN,
                       Color(DARKPANE.r, DARKPANE.g, DARKPANE.b, 255), SEAM);
                if (!i)
                    m.quad(q.P(u0, z0, -.08f), q.P(u1, z0, -.08f), q.P(u1, z1, -.08f), q.P(u0, z1, -.08f), q.N(),
                           M_SHOP, Color(int((u1 - u0) / 4 * 255), int((z1 - z0) / 4 * 255), 70 + 60 * k, 255),
                           {0, OFFICE}, {u1 - u0, OFFICE + z1 - z0});
                for (float v : {z0, z1}) q.slab(m, u0 - .05f, u1 + .05f, v - .04f, v + .04f, 0, .03f, M_PLAIN, SEAM);
                for (float u : {u0, u1}) q.slab(m, u - .04f, u + .04f, z0, z1, 0, .03f, M_PLAIN, SEAM);
                at = z1;
            }
            plain(q, 0, q.L, at, white);
            if (k) q.rect(m, 3.45f, 3.47f, z(79.9f), white, .003f, M_PLAIN, PALE.scale(.72f));
        }
        const vec2 g[] = {{-52.74f, -47.31f}, {-53.63f, -47.05f}, {-54.09f, -48.56f}},
                   s[] = {{-56.12f, -55.22f}, {-56.82f, -57.55f}, {-55.93f, -57.82f}};
        for (int k = 0; k < 2; k++) {
            const Wall a(g[k], g[k + 1]), b(s[k], s[k + 1]);
            granite(a, 0, a.L, lo, white, .8f);
            granite(b, 0, b.L, lo, white, 1.3f);
        }
        const Wall over({-54.09f, -48.56f}, {-56.12f, -55.22f});  // above the block of metal in front of it
        granite(over, 0, over.L, z(91.2f), white, 1);
        Ring r = {{-45.10f, -43.22f}, {-50.96f, -41.45f}, {-52.74f, -47.31f}, {-53.63f, -47.05f}, {-54.09f, -48.56f},
                  {-56.12f, -55.22f}, {-56.82f, -57.55f}, {-55.93f, -57.82f}, {-52.9f, -56.9f},   {-47.3f, -50.2f}};
        for (size_t k = 7; k < 10; k++) {
            const Wall q(r[k], r[(k + 1) % 10]);
            q.rect(m, 0, q.L, z(91.3f), white, 0, M_PLASTER, PALE);
        }
        makeCCW(r);
        flatRoof(m, r, white - .3f, 0, PALE, DECK);
        // the block with the big window towards Rua do Municipio
        {
            const vec2 p[] = {{-54.09f, -48.56f}, {-55.89f, -48.01f}, {-57.92f, -54.68f}, {-56.12f, -55.22f}};
            const float head = z(91.75f), v0 = z(83.33f), v1 = z(89.3f), u0 = 1.31f, u1 = 5.75f, deep = .5f;
            for (int k = 0; k < 3; k += 2) {
                const Wall q(p[k], p[k + 1]);
                sheets(q, 0, q.L, lo, head, head, 9);
            }
            const Wall q(p[1], p[2]);
            sheets(q, 0, q.L, lo, v0, head);
            sheets(q, 0, u0, v0, v1, head, 9);
            sheets(q, u1, q.L, v0, v1, head, 9);
            sheets(q, 0, q.L, v1, head, head);
            recess(m, q, u0, u1, v0, v1, deep, M_CURTAIN, Color(PANE.r, PANE.g, PANE.b, 255), SHEET.scale(.86f));
            for (int k = 0; k <= 8; k++) {
                const float v = lerp(v0, v1, float(k) / 8);
                q.slab(m, u0, u1, std::max(v0, v - .025f), std::min(v1, v + .025f), -deep, -deep + .06f, M_PLAIN,
                       SILVER);
            }
            for (float u : {u0 + .025f, (u0 + u1) / 2, u1 - .025f})
                q.slab(m, u - .025f, u + .025f, v0, v1, -deep, -deep + .06f, M_PLAIN, SILVER);
            Ring o(std::begin(p), std::end(p));
            makeCCW(o);
            flatRoof(m, o, head - .02f, 0, SHEET, SHEET);
        }
        shrink = 1;
    }

    void backs() const {
        shrink = .963f;
        const Wall west({-55.93f, -57.82f}, {-63.11f, -81.49f}), south({-52.39f, -103.78f}, {-25.26f, -111.94f});
        const float turn = 19.2f, tall = z(92.15f);
        louvres(part(west, 0, turn), 0, turn);
        louvres(south, 0, south.L);
        // a white wall closes the western front; under it one walks in from the side
        {
            const float out = .4f;
            const Wall q = part(west, turn, west.L, out);
            plain(q, 0, q.L, lo, tall);
            const Wall n(west.at(turn), west.at(turn, out)), s(west.at(west.L, out), {-59.77f, -82.49f});
            plain(n, 0, n.L, lo, tall);
            const float u0 = .55f, u1 = 3.2f, head = z(82.15f);
            plain(s, 0, s.L, head, z(83.6f));
            plain(s, 0, u0, lo, head);
            plain(s, u1, s.L, lo, head);
            recess(m, s, u0, u1, lo + .3f, head, .9f, M_CURTAIN, Color(DARKPANE.r, DARKPANE.g, DARKPANE.b, 62), PALE);
            static const float AT[] = {83.6f, 84.9f, 87.f, 88.4f};
            for (int k = 0; k < 4; k += 2) {
                const float a = z(AT[k]), b = z(AT[k + 1]), next = k ? tall : z(AT[2]);
                plain(s, 0, .5f, a, b);
                plain(s, 1.4f, s.L, a, b);
                recess(m, s, .5f, 1.4f, a, b, .12f, M_CURTAIN, Color(DARKPANE.r, DARKPANE.g, DARKPANE.b, 255), PALE);
                plain(s, 0, s.L, b, next);
            }
            crown({west.at(turn, out), west.at(west.L, out), {-59.77f, -82.49f}, west.at(turn, -3.4f)}, z(91.3f), tall,
                  M_PLASTER, PALE);
        }
        // granite all round the south-western corner
        const float stone = z(92.2f);
        const vec2
            a[] = {{-59.77f, -82.49f}, {-60.24f, -84.04f}, {-61.79f, -83.58f}, {-62.44f, -85.72f}, {-59.97f, -90.63f}},
            b[] = {{-58.05f, -94.47f}, {-55.59f, -99.36f}, {-52.65f, -100.25f}, {-52.18f, -98.69f}, {-50.95f, -99.06f}};
        for (int k = 0; k < 4; k++) {
            const Wall p(a[k], a[k + 1]), q(b[k], b[k + 1]);
            granite(p, 0, p.L, lo, stone, 1.2f);
            granite(q, 0, q.L, lo, k < 2 ? stone : ROOF + up, 1.1f);
        }
        const Wall end({-50.95f, -99.06f}, {-52.39f, -103.78f});  // the end of the southern front, with a door
        {
            const float u0 = 2.f, u1 = 3.85f, head = z(82.f);
            granite(end, 0, end.L, head, ROOF + up, 1);
            granite(end, 0, u0, lo, head, 0);
            granite(end, u1, end.L, lo, head, 0);
            recess(m, end, u0, u1, lo, head, .1f, M_PLAIN, Color(126, 130, 134), STONE);
            end.slab(m, (u0 + u1) / 2 - .012f, (u0 + u1) / 2 + .012f, lo, head, -.1f, -.095f, M_PLAIN, SEAM);
            for (float u : {u0, u1}) end.slab(m, u - .05f, u + .05f, lo, head, -.02f, .02f, M_PLAIN, SILL);
            end.slab(m, u0, u1, head - .05f, head + .04f, -.02f, .02f, M_PLAIN, SILL);
        }
        crown({a[1], a[2], a[3], a[4], b[0], b[1], b[2], {-52.2f, -97.f}, {-57.f, -85.5f}}, z(91.3f), stone, M_PLASTER,
              STONE);
        // the tower of glass between two fins of metal
        {
            const vec2 p[] = {{-59.97f, -90.63f}, {-63.72f, -92.51f}, {-61.80f, -96.34f}, {-58.05f, -94.47f}};
            const float top = z(93.3f), v0 = z(81.f), v1 = z(92.85f);
            for (int k = 0; k < 3; k += 2) {
                const Wall q(p[k], p[k + 1]);
                sheets(q, 0, q.L, lo, top, top, 2.2f);
            }
            const Wall q(p[1], p[2]);
            const float u0 = .35f, u1 = q.L - .37f;
            sheets(q, 0, u0, lo, top, top, 9);
            sheets(q, u1, q.L, lo, top, top, 9);
            sheets(q, u0, u1, v1, top, top, 9);
            recess(m, q, u0, u1, v0, v1, .22f, M_CURTAIN, Color(PANE.r, PANE.g, PANE.b, 255), SHEET.scale(.8f));
            for (int k = 0; k <= 10; k++) {
                const float v = lerp(v0, v1, float(k) / 10);
                q.slab(m, u0, u1, std::max(v0, v - .03f), std::min(v1, v + .03f), -.22f, -.12f, M_PLAIN, SILVER);
            }
            // doors with slats below
            q.rect(m, u0, u1, lo, v0, -.05f, M_PLAIN, SILVER.scale(.8f));
            for (int k = 0; k < 4; k++) {
                const float a0 = lerp(u0, u1, float(k) / 4) + .03f, a1 = lerp(u0, u1, float(k + 1) / 4) - .03f;
                q.slab(m, a0, a1, z(79.f), v0 - .06f, -.05f, 0, M_SLATS, Color(226, 228, 228, 14));
            }
            Ring o(std::begin(p), std::end(p));
            const Wall back(p[3], p[0]);
            back.rect(m, 0, back.L, z(91.3f), top, 0, M_PLAIN, SHEET);
            makeCCW(o);
            flatRoof(m, o, top - .25f, .25f, SHEET, DECK);
        }
        shrink = 1;
    }
};

// Slabs of marble, veined aslant and opened like the pages of a book: every other page mirrors the one beside it.
void marble(Mesh& m, const Wall& q, float z0, float z1, float fold, const std::vector<Open>& holes) {
    const float PAGE = 1.55f, LEAN = 2.f, H = z1 - z0;
    auto noise = [](float x, int seed) {
        const float f = std::floor(x), t = x - f, k = t * t * (3 - 2 * t);
        return lerp(hash2(int(f), seed, 71), hash2(int(f) + 1, seed, 71), k);
    };
    const Color grey(210, 209, 203), beige(207, 196, 178), brown(182, 166, 144), pale(224, 223, 217);
    Paths gaps;
    for (auto& o : holes)
        gaps.push_back(toPath({{o.u0, o.z0 - z0}, {o.u1, o.z0 - z0}, {o.u1, o.z1 - z0}, {o.u0, o.z1 - z0}}));
    const Paths wall = subtract({toPath({{0, 0}, {q.L, 0}, {q.L, H}, {0, H}})}, gaps);
    for (int k = -8; k < 16; k++) {
        const float c = fold + 2 * PAGE * float(k);
        if (c + PAGE < 0 || c - PAGE > q.L) continue;
        Rng g(uint64_t(900 + k));
        for (float n = -LEAN * PAGE; n < H;) {
            const float e = n + g.range(.02f, .075f) * (LIGHT ? 4.f : 1.f), mid = (n + e) / 2;
            const float broad = noise(mid * .9f, k), fine = noise(mid * 4.3f, k + 50), hair = noise(mid * 17, k + 90);
            Color col = mix(mix(grey, pale, fine), beige, smoothst(.42f, .85f, broad * .7f + fine * .35f));
            if (hair > .72f) col = mix(col, brown, (hair - .72f) * 2.2f * (.25f + .75f * broad));
            for (int s = -1; s <= 1; s += 2) {
                const float w = c + float(s) * PAGE;
                Ring r = {{c, n}, {w, n + LEAN * PAGE}, {w, e + LEAN * PAGE}, {c, e}};
                makeCCW(r);
                for (const Poly& p : toPolys(intersect({toPath(r)}, wall))) {
                    Ring v;
                    std::vector<uint32_t> ix;
                    triangulate(p, v, ix);
                    const uint32_t f = uint32_t(m.v.size());
                    for (vec2 a : v) m.vert(q.P(a.x, z0 + a.y, .004f), q.N(), M_PLASTER, a.x, a.y, col);
                    for (uint32_t i : ix) m.i.push_back(f + i);
                }
            }
            n = e;
        }
        q.rect(m, clampv(c - .004f, 0.f, q.L), clampv(c + .004f, 0.f, q.L), z0, z1, .0055f, M_PLAIN,
               JOINT.scale(1.15f));
        const float w = c + PAGE;
        q.rect(m, clampv(w - .004f, 0.f, q.L), clampv(w + .004f, 0.f, q.L), z0, z1, .0055f, M_PLAIN,
               JOINT.scale(1.15f));
    }
}

}  // namespace

// The outline on the map lies up to two metres from the building: it was corrected from the street pictures, corner by
// corner towards the square and as a whole at the back.
vec2 townHallPlan(vec2 p) {
    static const std::pair<vec2, int> CORNER[] = {
        {{-20.95f, -103.81f}, 0}, {{-19.98f, -100.65f}, 1}, {{-48.8f, -91.96f}, 2},  {{-48.3f, -92.12f}, 2},
        {{-52.45f, -84.7f}, 3},   {{-45.6f, -62.12f}, 4},   {{-40.52f, -63.65f}, 5}, {{-35.97f, -48.65f}, 6}};
    for (auto& c : CORNER)
        if (length(p - c.first) < .25f) return FRONT[c.second];
    const float u = p.x * .29705f + p.y * .95486f, v = p.x * .95486f - p.y * .29705f;
    return at(.98368f * u + .00325f * v - 2.7564f, -.00306f * u + 1.00912f * v - .91567f);
}

void meshTownHall(const World& w, const Building& b, Mesh& m) {
    float low, high;
    w.ter.range(b.fp, low, high);
    const float up = w.floorAt(at(-85, -12)) - 80.9f;
    Mesh old;  // what is drawn on the uncorrected plan
    const Hall h{w, m, up, low - .8f}, back{w, old, up, low - .8f};
    auto z = [&](float v) { return h.z(v); };
    const Color glass(146, 186, 176, 120), dark(DARKPANE.r, DARKPANE.g, DARKPANE.b, 255);

    // ---- the storeys towards the square: ribbons of green glass in granite
    struct Ribbon {
        float a, b, z0, z1;
    };
    auto storeys = [&](const Wall& q, const std::vector<Ribbon>& at, bool stone, float rain, float pane,
                       float from = 0) {
        float v = from > 0 ? z(from) : h.lo;
        auto fill = [&](float a, float e, float z0, float z1, float r) {
            stone ? h.granite(q, a, e, z0, z1, r) : h.plain(q, a, e, z0, z1);
        };
        for (const Ribbon& g : at) {
            const float z0 = z(g.z0), z1 = z(g.z1);
            fill(0, q.L, v, z0, 0);
            fill(0, g.a, z0, z1, 0);
            fill(g.b, q.L, z0, z1, 0);
            recess(m, q, g.a, g.b, z0, z1, .13f, M_CURTAIN, glass.withA(255), stone ? STONE : PALE);
            for (float u = g.a; u < g.b + .3f; u += pane)
                q.slab(m, std::max(g.a, u - .03f), std::min(g.b, u + .03f), z0, z1, -.13f, -.08f, M_PLAIN, SILL);
            if (g.z1 - g.z0 > 1.2f) {
                const float bar = lerp(z0, z1, .46f);
                q.slab(m, g.a, g.b, bar - .03f, bar + .03f, -.13f, -.08f, M_PLAIN, SILL);
            }
            for (float e : {z0, z1}) q.slab(m, g.a, g.b, e - .025f, e + .025f, -.1f, .02f, M_PLAIN, SILL);
            v = z1;
        }
        fill(0, q.L, v, z(stone ? ROOF : WHITE_ROOF), rain);
    };
    const vec2 middle = at(-77.45f, -25.4f), joint = at(-77.45f, -25.6f);
    storeys(Wall(FRONT[0], FRONT[1]), {}, true, .7f, 1);
    storeys(Wall(FRONT[1], FRONT[2]),
            {{.35f, 23.f, 81.27f, 81.68f}, {.35f, 29.9f, 82.9f, 85.02f}, {.35f, 29.95f, 87.4f, 89.f}}, true, .7f,
            2.467f);
    storeys(Wall(FRONT[2], FRONT[3]), {{2.45f, 4.95f, 87.65f, 90.05f}}, true, 1, 1.25f,
            85.5f);  // over the entrance hall
    storeys(Wall(FRONT[3], middle), {{.15f, 19.87f, 87.62f, 89.2f}}, true, 1.9f, 2.465f, 85.5f);
    {  // the joint to the white wing: ribbed metal with dark glass
        const Wall q(joint, FRONT[4]);
        static const float AT[] = {83.69f, 84.55f, 87.64f, 88.48f};
        float v = h.lo;
        for (int k = 0; k < 4; k += 2) {
            q.rect(m, 0, q.L, v, z(AT[k]), 0, M_METAL, RIBS);
            recess(m, q, 0, q.L, z(AT[k]), z(AT[k + 1]), .1f, M_CURTAIN, dark, RIBS);
            v = z(AT[k + 1]);
        }
        q.rect(m, 0, q.L, v, z(ROOF) - .02f, 0, M_METAL, RIBS);
        m.tube(q.P(.1f, h.lo, .08f), q.P(.1f, z(ROOF) - .1f, .08f), .05f, .05f, 8, M_PLAIN, SILL);
    }
    storeys(Wall(FRONT[4], FRONT[5]), {}, false, 0, 1);
    storeys(Wall(FRONT[5], FRONT[6]), {{0, 10.1f, 83.6f, 84.5f}, {0, 10.1f, 87.55f, 88.47f}}, false, 0, 1.683f);
    for (float u : {-72.f, -67.4f, -64.7f, -62.f}) {  // roof lights
        const vec2 p = at(u, -21.6f), e = at(u, -20.85f), g = at(0, 1);
        m.tube(toWorld(p, z(WHITE_ROOF)), toWorld(e, z(WHITE_ROOF) + .4f), .018f, .018f, 5, M_PLAIN, Color(60, 62, 62));
        m.box(at(u, -20.75f), normalize(g), .16f, .11f, z(WHITE_ROOF) + .34f, z(WHITE_ROOF) + .44f, M_PLAIN,
              Color(60, 62, 62), true, true);
    }
    // the ends and corners are taller than the rest and have roofs of their own
    auto cut = [](Ring r) {
        for (vec2& p : r) p = townHallPlan(p);
        return toPath(r);
    };
    const Ring white = {at(-74.65f, -26), FRONT[5], FRONT[6], at(-58.95f, -26)};
    const Paths tall = {cut({{-17.74f, -104.78f},
                             {-20.95f, -103.81f},
                             {-23.2f, -107.6f},
                             {-25.26f, -111.94f},
                             {-26.2f, -118},
                             {-19, -118}}),
                        cut({{-40.96f, -47.15f},
                             {-47.3f, -50.2f},
                             {-52.9f, -56.9f},
                             {-55.93f, -57.82f},
                             {-60, -56},
                             {-55, -40},
                             {-40, -38},
                             {-38, -42}}),
                        cut({{-61.5f, -76.26f},
                             {-58.25f, -77.25f},
                             {-59.77f, -82.49f},
                             {-57, -85.5f},
                             {-52.2f, -97},
                             {-52.65f, -100.25f},
                             {-56, -101},
                             {-66, -96},
                             {-65, -76}}),
                        toPath(white)};
    for (const Poly& p : toPolys(subtract({toPath(b.fp)}, tall)))
        if (areaOf(p.outer) > 20) flatRoof(m, p.outer, z(ROOF) - .45f, .45f, STONE, Color(236, 236, 232));
    flatRoof(m, white, z(WHITE_ROOF) - .45f, .45f, PALE, Color(240, 240, 236));

    back.southPavilion();
    back.northEnd();
    back.backs();
    for (vec2 p : {vec2(-56.7f, -78), vec2(-42.7f, -101), vec2(-32.7f, -104)})  // machines on the roof
        old.box(p, normalize(vec2(.957f, -.29f)), 1.7f, 1.1f, z(ROOF) - .5f, z(ROOF) + .75f, M_METAL,
                Color(196, 198, 196));
    old.box({-55.2f, -90.4f}, normalize(vec2(-3.6f, 7.3f)), 4.1f, 2.2f, z(ROOF) - .5f, z(ROOF) + 1.f, M_PLASTER, STONE);
    old.tube(toWorld({-55.2f, -90.4f}, z(ROOF)), toWorld({-55.2f, -90.4f}, z(ROOF) + 8.f), .035f, .015f, 6, M_STEEL,
             Color(150, 152, 152));
    for (auto& v : old.v) {
        const vec2 p = townHallPlan({v.p.x, -v.p.z});
        v.p.x = p.x, v.p.z = -p.y;
    }
    m.append(old);

    // ---- the entrance hall: a stair of thirteen steps that goes round the corner, a deep opening, a wall of marble
    // with three small windows, all under one thin white slab
    const Wall q(at(-103.2f, -20.75f), at(-76.2f, -20.72f));
    const float floor = z(82.66f), under = z(85.42f), slab = .47f, in0 = .35f, in1 = 7.05f, deep = 2.6f, end = 25.89f,
                front = 1.95f, landing = 5.42f;
    const Color red(96, 44, 40), frame(46, 46, 48), step(236, 228, 210);
    q.rect(m, in0, in1 + 1.6f, floor, under, -deep, M_CURTAIN, Color(64, 74, 74, 110));
    for (float u : {in0, 1.45f, 2.68f, 3.9f, 5.25f, 6.9f, 8.6f})
        q.slab(m, u - .045f, u + .045f, floor, under, -deep, -deep + .12f, M_PLAIN, frame);
    q.slab(m, in0, in1 + 1.6f, under - .3f, under, -deep, -deep + .1f, M_PLAIN, frame);
    q.slab(m, 1.45f, 3.9f, floor + 2.25f, floor + 2.31f, -deep, -deep + .12f, M_PLAIN, frame);
    m.quad(q.P(in0, floor, 0), q.P(in1 + 1.6f, floor, 0), q.P(in1 + 1.6f, floor, -deep), q.P(in0, floor, -deep),
           {0, 1, 0}, M_GRANITE, STONE, {0, 0}, {in1 + 1.6f - in0, deep});
    {
        // the slab rests on a wall, white at its end and dark red inside
        const Wall l(q.at(in0, -deep), q.at(in0, front - .1f)), r(q.at(in1, 0), q.at(in1, -deep));
        l.rect(m, 0, l.L, floor, under, 0, M_PLASTER, red);
        q.slab(m, -.15f, in0, floor - .3f, under, front - .4f, front - .1f, M_PLASTER, PALE);
        r.rect(m, 0, deep, floor, z(84.78f), 0, M_PLASTER, PALE);
        // a long trough of wood with a small tree in it, and on its other end a bird painted like the kerchiefs that
        // the girls of the Minho embroidered for their sweethearts (a bird of our own, not the one that stands there)
        const float t0 = 5.15f, t1 = 8.3f, top = floor + .59f;
        q.slab(m, t0, t1, floor, top, .05f, .68f, M_WOOD, Color(112, 66, 46));
        q.slab(m, t0 + .05f, t1 - .05f, top - .06f, top + .004f, .1f, .63f, M_SOIL, Color(120, 92, 70));
        Rng g(5);
        const vec3 foot = q.P(5.98f, top - .05f, .36f), along = q.D(), out = q.N();
        const Color bark(110, 92, 76);
        const vec3 a = foot + along * .1f + vec3(0, .45f, 0), c = foot - along * .12f + vec3(0, .85f, 0);
        m.tube(foot, a, .07f, .055f, 7, M_BARK, bark);
        m.tube(a, c, .055f, .04f, 7, M_BARK, bark);
        const vec3 at[] = {vec3(0, .8f, 0) - along * .55f, vec3(0, .95f, 0) + along * .5f,
                           vec3(0, 1.2f, 0) - along * .1f};
        for (int k = 0; k < 3; k++) {
            m.tube(k < 2 ? a : c, foot + at[k], .035f, .02f, 5, M_BARK, bark);
            for (int i = -1; i <= 1; i++)
                bush(m, g, foot + at[k] + along * (.24f * float(i)) - vec3(0, .06f, 0), .3f, .2f, 6, 60, .13f);
        }
        const vec3 at0 = q.P(7.35f, top, .36f);
        struct Part {
            float x, y, r;
        };
        static const Part BIRD[] = {{.62f, .5f, .02f},  {.42f, .46f, .1f},   {.2f, .4f, .2f},    {-.05f, .37f, .245f},
                                    {-.28f, .44f, .2f}, {-.42f, .56f, .14f}, {-.52f, .62f, .1f}, {-.62f, .6f, .02f}};
        const Color white_(240, 238, 232), hues[] = {Color(196, 44, 44), Color(38, 94, 150), Color(214, 160, 40),
                                                     Color(58, 130, 70), Color(196, 44, 44)};
        for (size_t k = 0; k + 1 < 8; k++)
            m.tube(at0 + along * BIRD[k].x + vec3(0, BIRD[k].y, 0),
                   at0 + along * BIRD[k + 1].x + vec3(0, BIRD[k + 1].y, 0), BIRD[k].r, BIRD[k + 1].r, 14, M_PLASTER,
                   white_);
        for (int k = 0; k < 26; k++) {  // flowers and hearts, here only spots of colour
            const float x = -.38f + .74f * hash2(k, 3, 1), a_ = (hash2(k, 3, 2) - .35f) * 2.4f,
                        r = .02f + .035f * hash2(k, 3, 4);
            const vec3 n = out * std::cos(a_) + vec3(0, std::sin(a_), 0);
            size_t i = 0;
            while (i + 2 < 8 && x < BIRD[i + 1].x) i++;
            const float f = (x - BIRD[i].x) / (BIRD[i + 1].x - BIRD[i].x);
            const vec3 p = at0 + along * x + vec3(0, lerp(BIRD[i].y, BIRD[i + 1].y, f), 0) +
                           n * (lerp(BIRD[i].r, BIRD[i + 1].r, f) + .003f),
                       s = along * r, t = normalize(cross(n, along)) * r;
            m.quad(p - s - t, p + s - t, p + s + t, p - s + t, n, M_PLAIN, hues[size_t(k) % 5], {0, 0}, {1, 1});
        }
        m.tube(at0 - along * .62f + vec3(0, .6f, 0), at0 - along * .74f + vec3(0, .57f, 0), .03f, .004f, 6, M_PLAIN,
               hues[2]);
        for (float x : {-.08f, .1f})
            m.tube(at0 + along * x, at0 + along * x + vec3(0, .2f, 0), .02f, .02f, 6, M_PLAIN, hues[0]);
        for (int k = -1; k <= 1; k++)
            m.quad(at0 + along * .5f + vec3(0, .42f, 0) + out * (.03f * float(k)),
                   at0 + along * .5f + vec3(0, .55f, 0) + out * (.03f * float(k)),
                   at0 + along * .86f + vec3(0, .62f + .1f * float(k), 0) + out * (.09f * float(k)),
                   at0 + along * .86f + vec3(0, .44f + .1f * float(k), 0) + out * (.09f * float(k)), out, M_PLAIN,
                   Color(40, 150, 150), {0, 0}, {1, 1});
    }
    // steps of the stair: each one reaches farther to the right than the one above it and goes round the corner; half
    // way up lies a broad one on that side
    static const float REACH[] = {8.65f,  9.f,    9.38f, 9.76f,  10.14f, 10.55f, 12.01f,
                                  12.41f, 12.83f, 13.2f, 13.61f, 13.99f, 14.39f};
    for (int k = 0; k < 13; k++) {
        const float rise = .1335f, top = floor - rise * float(k), out = landing + .333f * float(k), a = -.15f,
                    e = REACH[k], foot = k < 12 ? top - rise - .005f : h.lo;
        const Color c = step.scale(.96f + .08f * hash2(k, 3, 9));
        const float o0 = k ? out - .333f - .02f : 0, e0 = k ? REACH[k - 1] - .02f : a;
        m.quad(q.P(a, top, o0), q.P(e, top, o0), q.P(e, top, out), q.P(a, top, out), {0, 1, 0}, M_GRANITE, c, {a, o0},
               {e, out});
        if (k)
            m.quad(q.P(e0, top, 0), q.P(e, top, 0), q.P(e, top, o0), q.P(e0, top, o0), {0, 1, 0}, M_GRANITE, c, {e0, 0},
                   {e, o0});
        m.quad(q.P(a, foot, out), q.P(e, foot, out), q.P(e, top, out), q.P(a, top, out), q.N(), M_GRANITE,
               c.scale(.82f), {a, foot}, {e, top});
        m.quad(q.P(e, foot, out), q.P(e, foot, 0), q.P(e, top, 0), q.P(e, top, out), q.D(), M_GRANITE, c.scale(.82f),
               {0, foot}, {out, top});
        // the shadow under each edge
        q.rect(m, a, e, top - .02f, top + .003f, out + .004f, M_PLAIN, Color(120, 110, 94));
    }
    railing(m, q.P(.12f, floor, landing - .1f), q.P(.12f, floor - 1.73f, landing + 4.1f), .92f, Color(150, 154, 154));
    // the wall of marble and the glass above it
    {
        const float foot = h.lo, sole = z(80.95f), head = z(84.78f);
        const Color marble_(222, 219, 210);
        std::vector<Open> holes;
        for (float u : {12.85f, 17.9f, 23.12f})
            holes.push_back({u - .615f - in1, u + .615f - in1, z(82.65f), z(83.92f), OK::Void, false, 0, 0});
        const Wall face = part(q, in1, end);
        face.rect(m, 0, face.L, foot, sole, 0, M_PLASTER, marble_.scale(.9f));
        pierce(m, face, sole, head, holes, M_PLASTER, marble_);
        marble(m, face, sole, head, 1.35f + 2.7f + 1.55f, holes);
        for (auto& o : holes) {
            recess(m, face, o.u0, o.u1, o.z0, o.z1, .32f, M_SOLAR, Color(16, 19, 20), marble_);
            const float c = (o.u0 + o.u1) / 2;
            for (float u : {o.u0 + .03f, c, o.u1 - .03f})
                face.slab(m, u - .022f, u + .022f, o.z0, o.z1, -.31f, -.27f, M_PLAIN, frame);
        }
        // the council's parishes, carved into a smoother slab
        const float m0 = 1.35f, m1 = 4.05f, s0 = z(82.88f), px = .01644f;
        face.slab(m, m0, m1, s0, head - .01f, 0, .018f, M_PLASTER, Color(212, 206, 194));
        static const std::vector<std::vector<vec2>> LINES = {
            {{98, 7},  {131, 7},  {134, 26}, {117, 37}, {116, 47}, {108, 55}, {104, 68}, {95, 77}, {86, 85},
             {76, 91}, {71, 103}, {60, 107}, {54, 121}, {44, 125}, {35, 118}, {33, 103}, {38, 90}, {32, 78},
             {35, 67}, {44, 64},  {42, 47},  {53, 35},  {51, 25},  {62, 20},  {78, 23},  {88, 11}, {98, 7}},
            {{62, 20}, {66, 33}, {60, 42}, {53, 35}},
            {{66, 33}, {80, 38}, {88, 28}, {86, 16}},
            {{88, 28}, {104, 30}, {108, 18}, {117, 37}},
            {{80, 38}, {84, 52}, {98, 50}, {104, 30}},
            {{98, 50}, {108, 55}},
            {{84, 52}, {76, 60}, {64, 56}, {60, 42}},
            {{64, 56}, {54, 60}, {42, 47}},
            {{54, 60}, {52, 72}, {44, 64}},
            {{52, 72}, {62, 78}, {76, 60}},
            {{62, 78}, {74, 80}, {86, 85}},
            {{74, 80}, {84, 66}, {84, 52}},
            {{84, 66}, {104, 68}},
            {{62, 78}, {56, 92}, {38, 90}},
            {{52, 72}, {35, 78}},
            {{56, 92}, {76, 91}},
            {{56, 92}, {50, 106}, {60, 107}},
            {{50, 106}, {33, 103}}};
        for (auto& l : LINES)
            for (size_t k = 0; k + 1 < l.size(); k++) {
                const vec2 a(m0 + l[k].x * px, head - .02f - l[k].y * px),
                    e(m0 + l[k + 1].x * px, head - .02f - l[k + 1].y * px), n = perpL(normalize(e - a)) * .0055f;
                m.quad(face.P(a.x - n.x, a.y - n.y, .021f), face.P(e.x - n.x, e.y - n.y, .021f),
                       face.P(e.x + n.x, e.y + n.y, .021f), face.P(a.x + n.x, a.y + n.y, .021f), face.N(), M_PLAIN,
                       Color(146, 140, 130), {0, 0}, {1, 1});
                m.quad(face.P(a.x + n.x, a.y + n.y, .021f), face.P(e.x + n.x, e.y + n.y, .021f),
                       face.P(e.x - n.x, e.y - n.y, .021f), face.P(a.x - n.x, a.y - n.y, .021f), face.N(), M_PLAIN,
                       Color(146, 140, 130), {0, 0}, {1, 1});
            }
        m.quad(face.P(0, head, 0), face.P(face.L, head, 0), face.P(face.L, head, -.5f), face.P(0, head, -.5f),
               {0, 1, 0}, M_PLASTER, marble_, {0, 0}, {face.L, .5f});
        face.rect(m, 0, face.L, head, under, -.5f, M_CURTAIN, Color(92, 122, 118, 122));
        for (float u : {7.2f, 10.45f, 15.4f, 20.5f, 25.5f})
            q.slab(m, u - .06f, u + .06f, head, under, -.5f, -.38f, M_PLAIN, frame);
        for (float u : {8.4f, 12.9f, 17.95f, 23.f})
            q.slab(m, u - .02f, u + .02f, head, under, -.5f, -.44f, M_PLAIN, frame);
        const Wall side(q.at(end), q.at(end, -.5f)), last(q.at(end - .15f, -.5f), at(-77.6f, -25.5f));
        side.rect(m, 0, side.L, foot, head, 0, M_PLASTER, marble_);
        last.rect(m, 0, last.L, foot, under, 0, M_CURTAIN, Color(92, 122, 118, 120));
        // the name on the wall, letters far apart
        const std::vector<Letter> text = letterShapes("Município de Vila Verde", "TownSignSerif.ttf");
        const float size = .45f, from = 12.25f, to = 23.75f;
        if (!text.empty()) {
            const float gap = (to - from - text.back().to * size) / float(text.size() - 1);
            for (size_t k = 0; k < text.size(); k++)
                for (auto& p : text[k].shape) {
                    Ring v;
                    std::vector<uint32_t> ix;
                    triangulate(p, v, ix);
                    const uint32_t f = uint32_t(m.v.size());
                    for (vec2 a : v)
                        m.vert(q.P(from + a.x * size + gap * float(k), z(82.1f) + a.y * size, .03f), q.N(), M_PLAIN,
                               a.x, a.y, Color(158, 138, 104));
                    for (uint32_t i : ix) m.i.push_back(f + i);
                }
        }
    }
    // the slab over everything
    Ring cover = {q.at(-.15f, front), q.at(26.35f, front), at(-76.85f, -25.62f), FRONT[3], FRONT[2]};
    makeCCW(cover);
    walls(m, cover, under, under + slab, M_PLASTER, PALE);
    flatRoof(m, cover, under + slab, 0, PALE, DECK);
    level(m, {toPath(cover)}, under, false, M_PLASTER, PALE);
}

}  // namespace vv
