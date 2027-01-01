// The house of the Alianca Artesanal on Avenida Dr. Bernardo Brito Ferreira, where the lovers' handkerchiefs are sewn: a
// small white building with a front of granite under a wavy cornice, behind a garden wall with an iron fence. Measured on
// street pictures of June 2026 from two places on the avenue, the outline on the aerial photo of 2025. Heights count from
// the street before it. The two sides that no street has a view of are estimated.
#include "carve.h"
#include "facade.h"
#include "planes.h"

#include <array>

namespace vv {
namespace {

const float STREET = 94.85f;  // metres above the sea
const vec2 LEFT(324.1f, 592.f), RIGHT(315.2f, 584.9f);  // the corners of the front, as seen from the avenue
const float WIDE = 11.385f, DEEP = 17.6f, MID = WIDE / 2, YARD = 2.35f;
const vec2 POST0(321.27f, 599.51f), POST1(309.88f, 587.31f);  // the pillars at both ends of the garden wall
const vec2 KNEE(309.4f, 586.25f), LANE0(308.65f, 584.95f), LANE1(322.85f, 568.1f), LANE2(332.5f, 560.9f),
    LANE3(338.9f, 556.1f);  // the wall along the lane
const Color STONE(196, 184, 162), WORN(174, 164, 146), PLASTER(220, 220, 216), GREY(212, 211, 204), RUST(118, 66, 44),
    FENCE(86, 50, 46), DARK(52, 55, 58), CLAY(188, 92, 62);

// The curve of the front: level on both sides, rising to the middle of it.
float wave(float u, float low, float high, float flat, float reach, float bend) {
    const float t = clampv((reach - std::fabs(u - MID)) / (reach - flat), 0.f, 1.f);
    return low + (high - low) * std::pow(t, bend);
}
Ring curve(float from, float to, float low, float high, float flat, float reach, float bend, int n) {
    Ring r = {{from, wave(from, low, high, flat, reach, bend)}};
    for (int k = 0; k <= n; k++) {
        const float u = MID + (from < to ? -1.f : 1.f) * reach * (1 - 2 * float(k) / float(n));
        r.push_back({u, wave(u, low, high, flat, reach, bend)});
    }
    r.push_back({to, wave(to, low, high, flat, reach, bend)});
    return r;
}
// A moulding that ends in the open needs its own shape as an end.
void ending(Mesh& m, const Plane& q, vec2 at, const std::vector<vec2>& pro, bool left, Mat mt, Color c) {
    const vec3 n = q.x * (left ? -1.f : 1.f);
    const uint32_t k = uint32_t(m.v.size());
    for (vec2 p : pro) m.vert(q.P({at.x, at.y + p.x}, p.y), n, mt, p.y, p.x, c);
    for (uint32_t i = 1; i + 1 < uint32_t(pro.size()); i++) m.tri(k, k + (left ? i + 1 : i), k + (left ? i : i + 1));
}
Ring arch(float u, float half, float foot, float spring, int n = 16) {  // round-headed
    Ring r = {{u + half, foot}};
    for (int k = 0; k <= n; k++) {
        const float a = PI * float(k) / float(n);
        r.push_back({u + half * std::cos(a), spring + half * std::sin(a)});
    }
    r.push_back({u - half, foot});
    return r;
}
void vase(const Site& s, float x, float y, const std::vector<vec2>& line, int n) {
    s.turned(x, y, line, n, M_GRANITE, WORN);
}

// One of the three openings: a frame of two flat pillars with an arch between them, a field above it and a small gable.
void opening(const Site& s, const Plane& q, float u, float half, float foot, float sill, float field, float gable,
             float apex, float reach, bool door) {
    Mesh& m = s.m;
    const float spring = 5.61f, frame = half + .27f, in = .2f;
    const Ring hole = arch(u, half, sill, spring);
    plate(m, q, rect(u - frame, u + frame, foot, field), {hole}, -in, .06f, M_GRANITE, STONE);
    for (float e : {-1.f, 1.f}) {
        const float a = u + e * (half + .135f);  // the stones that carry the arch
        s.box(.045f, a, .055f, .16f, spring - .2f, spring - .06f, M_GRANITE, STONE, true, true);
        s.box(.06f, a, .06f, .18f, spring - .06f, spring + .02f, M_GRANITE, STONE.scale(1.04f), true, true);
    }
    {  // the ring of the arch stands a finger before the field
        Ring band;
        const int n = 18;
        for (int k = 0; k <= n; k++) {
            const float a = PI * float(k) / n;
            band.push_back({u + (half + .19f) * std::cos(a), spring + .02f + (half + .19f) * std::sin(a)});
        }
        for (int k = n; k >= 0; k--) {
            const float a = PI * float(k) / n;
            band.push_back({u + half * std::cos(a), spring + .02f + half * std::sin(a)});
        }
        plate(m, q, band, {}, .06f, .09f, M_GRANITE, STONE.scale(1.03f));
    }
    const float key = spring + half;
    plate(m, q, {{u - .07f, key - .04f}, {u + .07f, key - .04f}, {u + .12f, key + .27f}, {u - .12f, key + .27f}}, {}, .06f,
          .13f, M_GRANITE, STONE.scale(1.05f));
    // the small gable: a moulding below, the field between, two sloping ones
    const std::vector<vec2> pro = {{.2f, 0}, {.2f, .19f}, {.14f, .19f}, {.1f, .13f}, {.04f, .1f}, {0, .08f}, {0, 0}};
    const Ring base = {{u + reach, gable - .2f}, {u - reach, gable - .2f}};
    sweep(m, q, base, false, pro, M_GRANITE, STONE);
    ending(m, q, base[1], pro, true, M_GRANITE, STONE);
    ending(m, q, base[0], pro, false, M_GRANITE, STONE);
    plate(m, q, {{u - reach + .1f, gable}, {u + reach - .1f, gable}, {u, apex - .1f}}, {}, .02f, .09f, M_GRANITE, WORN);
    const std::vector<vec2> slope = {{.14f, 0}, {.14f, .2f}, {.08f, .2f}, {.03f, .13f}, {0, .12f}, {0, 0}};
    sweep(m, q, {{u + reach, gable}, {u, apex - .14f}, {u - reach, gable}}, false, slope, M_GRANITE, STONE);
    ending(m, q, {u - reach, gable}, slope, true, M_GRANITE, STONE);
    ending(m, q, {u + reach, gable}, slope, false, M_GRANITE, STONE);
    // glass in a frame of dark metal
    const Plane g{q.P({u - half, sill}, -in), q.x, q.y, q.t};
    const float h = spring + half - sill;
    Ring pane = hole;
    for (vec2& p : pane) p = p - vec2(u - half, sill);
    plate(m, g, pane, {}, 0, 0, M_GLASS,
          Color(int(half / 2 * 255), int(std::min(h / 4, 1.f) * 255), 4 << 5 | 3 << 3 | 2, 0));
    auto bar = [&](float u0, float u1, float z0, float z1) { plate(m, q, rect(u0, u1, z0, z1), {}, -in, -in + .05f, M_METAL, DARK); };
    bar(u - half, u - half + .06f, sill, spring);
    bar(u + half - .06f, u + half, sill, spring);
    bar(u - half + .06f, u + half - .06f, spring - .3f, spring - .02f);  // a dark field between the two panes
    bar(u - half + .06f, u + half - .06f, sill, sill + (door ? .1f : .06f));
    if (door) {  // two leaves, each in a frame of its own
        bar(u - .1f, u + .1f, sill + .1f, spring - .3f);
        for (float e : {-1.f, 1.f})
            bar(std::min(u + e * (half - .06f), u + e * (half - .13f)),
                std::max(u + e * (half - .06f), u + e * (half - .13f)), sill + .1f, spring - .3f);
        plate(m, q, rect(u - .006f, u + .006f, sill + .1f, spring - .3f), {}, 0, -in + .053f, M_PLAIN,
              Color(16, 17, 18));
    }
    {
        Ring rim;
        for (int k = 0; k <= 16; k++) rim.push_back({u + half * std::cos(PI * float(k) / 16), spring + half * std::sin(PI * float(k) / 16)});
        for (int k = 16; k >= 0; k--)
            rim.push_back({u + (half - .055f) * std::cos(PI * float(k) / 16), spring + (half - .055f) * std::sin(PI * float(k) / 16)});
        plate(m, q, rim, {}, -in, -in + .05f, M_METAL, DARK);
    }
    if (!door) {
        s.box(.05f, u, .1f, half + .04f, sill - .16f, sill, M_GRANITE, STONE.scale(1.06f), true, true);
        s.box(-in / 2, u, in / 2, half, sill - .02f, sill + .005f, M_GRANITE, STONE, true, false);
    }
}

// Cream tiles in a border of dark blue leaves.
void tilePlate(Mesh& m, const Wall& q, float u0, float u1, float z0, float z1, float o) {
    const Color cream(232, 226, 208), blue(44, 46, 82);
    q.slab(m, u0, u1, z0, z1, o, o + .015f, M_PLAIN, blue);
    q.rect(m, u0 + .012f, u1 - .012f, z0 + .012f, z1 - .012f, o + .0165f, M_PLAIN, cream);
    const float w = .062f;  // of the border
    auto leaf = [&](vec2 c, float turn) {
        const vec2 d(std::cos(turn), std::sin(turn)), n(-d.y, d.x);
        auto P = [&](vec2 k) { return q.P(k.x, k.y, o + .018f); };
        const vec2 a = c - d * .024f, b = c + d * .024f, e = c + n * .012f, f = c - n * .012f;
        m.quad(P(a), P(f), P(b), P(e), q.N(), M_PLAIN, blue, {0, 0}, {1, 1});
    };
    for (int k = 0; k < 2; k++) {
        const float y = k ? z1 - w / 2 : z0 + w / 2, x = k ? u1 - w / 2 : u0 + w / 2;
        int i = 0;
        for (float u = u0 + .03f; u < u1 - .02f; u += .042f, i++)
            leaf({u, y + (i & 1 ? .006f : -.006f)}, i & 1 ? .9f : -.9f);
        for (float h = z0 + .06f; h < z1 - .05f; h += .042f, i++)
            leaf({x + (i & 1 ? .006f : -.006f), h}, i & 1 ? .6f : 2.5f);
        q.rect(m, u0 + w, u1 - w, k ? z1 - w - .009f : z0 + w, k ? z1 - w : z0 + w + .009f, o + .018f, M_PLAIN, blue);
        q.rect(m, k ? u1 - w - .009f : u0 + w, k ? u1 - w : u0 + w + .009f, z0 + w, z1 - w, o + .018f, M_PLAIN, blue);
    }
}

// Large smooth blocks: only a fine dark line between one and the next.
void joints(Mesh& m, const Plane& q, const std::vector<std::array<float, 4>>& lines, float out) {
    for (auto& l : lines) plate(m, q, rect(l[0], l[1], l[2], l[3]), {}, out, out + .002f, M_PLAIN, JOINT.scale(1.15f));
}
void front(const Site& s, const Plane& q) {
    Mesh& m = s.m;
    std::vector<std::array<float, 4>> lines;
    auto upright = [&](float u, float z0, float z1) { lines.push_back({u - .005f, u + .005f, z0, z1}); };
    auto level = [&](float u0, float u1, float z) { lines.push_back({u0, u1, z - .005f, z + .005f}); };
    // the plaster between the stone, up to the curve of the cornice
    Ring face = {{.33f, 3.2f}, {WIDE - .33f, 3.2f}};
    for (vec2 p : curve(WIDE - .33f, .33f, 7.86f, 8.3f, 0, 1.4f, 2, 24)) face.push_back(p);
    std::vector<Ring> gaps;
    for (float u : {MID - 3.33f, MID, MID + 3.33f})
        gaps.push_back(u == MID ? rect(u - .98f, u + .98f, 3.15f, 7.01f) : rect(u - .87f, u + .87f, 3.15f, 6.46f));
    plate(m, q, face, gaps, 0, 0, M_PLASTER, PLASTER);
    // plinth and corners
    for (vec2 a : {vec2(0, MID - .99f), vec2(MID + .99f, WIDE)}) {
        plate(m, q, rect(a.x, a.y, YARD - .6f, 3.2f), {}, 0, .06f, M_GRANITE, STONE);
        level(a.x, a.y, 2.78f);
        for (int k = 1; k < 5; k++) upright(a.x + (a.y - a.x) * float(k) / 5, 2.78f, 3.2f);
        for (int k = 0; k < 5; k++) upright(a.x + (a.y - a.x) * (float(k) + .45f) / 5, YARD, 2.78f);
        plate(m, q, rect(a.x, a.y, 3.2f, 3.3f), {}, 0, .085f, M_GRANITE, STONE.scale(1.04f));
    }
    joints(m, q, lines, .06f), lines.clear();
    for (float u : {0.f, WIDE - .38f}) {
        plate(m, q, rect(u, u + .38f, 3.3f, 7.84f), {}, 0, .07f, M_GRANITE, STONE);
        for (float h : {4.21f, 5.14f, 6.07f, 6.98f}) level(u, u + .38f, h);
    }
    joints(m, q, lines, .07f), lines.clear();
    // the three openings
    for (float u : {MID - 3.33f, MID + 3.33f}) opening(s, q, u, .62f, 3.3f, 3.57f, 6.47f, 6.76f, 7.2f, 1.05f, false);
    opening(s, q, MID, .745f, YARD, 2.66f, 7.02f, 7.27f, 7.88f, 1.17f, true);
    plate(m, q, rect(MID - .74f, MID + .74f, 6.7f, 6.97f), {}, .05f, .075f, M_PLASTER, Color(232, 230, 222));
    // the cornice that runs up to a point, with the parapet on top of it
    const std::vector<vec2> pro = {{.54f, 0},    {.54f, .36f}, {.47f, .37f}, {.42f, .32f}, {.37f, .22f}, {.32f, .18f},
                                   {.29f, .11f}, {.25f, .1f},  {.25f, .05f}, {0, .05f},    {0, 0}};
    const Ring line = curve(WIDE + .06f, -.06f, 7.8f, 8.26f, 0, 1.4f, 2, 24);
    sweep(m, q, line, false, pro, M_GRANITE, STONE);
    ending(m, q, line.back(), pro, true, M_GRANITE, STONE);
    ending(m, q, line.front(), pro, false, M_GRANITE, STONE);
    for (float u : {.55f, 1.62f, 2.7f, 3.7f, 4.5f, 5.28f, 6.1f, 6.9f, 7.72f, 8.8f, 9.85f, 10.85f}) {
        const float a = wave(u, 7.8f, 8.26f, 0, 1.4f, 2);
        upright(u, a + .01f, a + .24f);
    }
    joints(m, q, lines, .05f), lines.clear();
    Ring wall = curve(0, WIDE, 8.2f, 8.66f, 0, 1.4f, 2, 24);
    const Ring crest = curve(WIDE, 0, 9.17f, 9.95f, .5f, 1.6f, 1.9f, 26);
    wall.insert(wall.end(), crest.begin(), crest.end());
    plate(m, q, wall, {}, -.3f, .03f, M_GRANITE, WORN, 1, true);
    for (float u : {1.25f, 2.2f, 3.15f, 4.95f, 6.44f, 8.25f, 9.2f, 10.15f})
        upright(u, wave(u, 8.34f, 8.8f, 0, 1.4f, 2), wave(u, 9.17f, 9.95f, .5f, 1.6f, 1.9f));
    level(.36f, MID - 1.62f, 8.74f), level(MID + 1.62f, WIDE - .36f, 8.74f);
    joints(m, q, lines, .03f), lines.clear();
    for (float e : {-1.f, 1.f})  // where the straight part ends stand two flat piers
        plate(m, q, rect(MID + e * 1.47f - .15f, MID + e * 1.47f + .15f, 8.3f, 9.2f), {}, .02f, .07f, M_GRANITE,
              WORN.scale(1.05f));
    const std::vector<vec2> cap = {{.09f, -.34f}, {.09f, .08f}, {.03f, .08f}, {0, .03f}};
    sweep(m, q, crest, false, cap, M_GRANITE, STONE);
    for (float u : {0.f, WIDE}) {
        const float a = u > 0 ? u - .36f : u;
        plate(m, q, rect(a, a + .36f, 8.28f, 9.38f), {}, -.36f, .08f, M_GRANITE, STONE, 1, true);
        s.box(-.14f, a + .18f, .13f, .13f, 9.38f, 9.46f, M_GRANITE, WORN, true);
        vase(s, -.14f, a + .18f,
             {{.13f, 9.46f},
              {.14f, 9.5f},
              {.07f, 9.56f},
              {.075f, 9.62f},
              {.17f, 9.74f},
              {.22f, 9.96f},
              {.2f, 10.12f},
              {.25f, 10.22f},
              {.26f, 10.3f},
              {.2f, 10.32f},
              {.12f, 10.2f}},
             20);
    }
    // the block in the middle and its vase
    s.box(-.14f, MID, .22f, .47f, 9.8f, 10.3f, M_GRANITE, STONE, true);
    plate(m, q, rect(MID - .4f, MID + .4f, 10.0f, 10.26f), {}, .08f, .1f, M_PLASTER, Color(236, 234, 228));
    const auto square = [&](float h, float d) { return Ring{{-.14f - d, MID - h}, {-.14f + d, MID - h}, {-.14f + d, MID + h}, {-.14f - d, MID + h}}; };
    s.loft(square(.34f, .2f), 10.3f, square(.36f, .22f), 10.56f, M_GRANITE, STONE);
    s.loft(square(.36f, .22f), 10.56f, square(.49f, .33f), 10.8f, M_GRANITE, STONE, false, true);
    s.loft(square(.5f, .34f), 10.8f, square(.5f, .34f), 10.92f, M_GRANITE, STONE.scale(1.04f), true, true);
    vase(s, -.14f, MID,
         {{.14f, 10.92f},
          {.149f, 10.991f},
          {.074f, 11.045f},
          {.07f, 11.134f},
          {.121f, 11.188f},
          {.195f, 11.313f},
          {.27f, 11.527f},
          {.288f, 11.688f},
          {.233f, 11.777f},
          {.27f, 11.831f},
          {.251f, 11.884f},
          {.112f, 11.938f},
          {.056f, 12.009f},
          {.079f, 12.072f},
          {.047f, 12.134f},
          {.009f, 12.17f}},
         24);
    // the plate of tiles beside the door, with the name
    const float a = MID + 1.26f, b = MID + 2.01f;
    tilePlate(m, Wall(s.at(0, 0), s.at(0, WIDE)), a, b, s.z + 4.15f, s.z + 4.76f, 0);
    for (auto& [text, z] : {std::pair<const char*, float>{"aliança", 4.5f}, {"artesanal", 4.34f}}) {
        Mesh none;
        const Color ink(64, 66, 82);
        const float wide = plainLetters(none, text, {0, 0, 0}, {1, 0, 0}, {0, 1, 0}, .09f, ink);
        plainLetters(m, text, s.P(.032f, (a + b) / 2 - wide / 2, z), s.D(0, 1), {0, 1, 0}, .09f, ink);
    }
}

void sides(const Site& s) {
    Mesh& m = s.m;
    const float eave = 7.88f;
    const Wall lane(s.at(0, WIDE), s.at(-DEEP, WIDE)), back(s.at(-DEEP, WIDE), s.at(-DEEP, 0)), yard(s.at(-DEEP, 0), s.at(0, 0));
    Trim t;
    t.mat = M_GRANITE, t.col = STONE, t.w = .2f, t.out = .045f, t.depth = .2f, t.glass = 1, t.pane = 1;
    t.reveal = STONE;
    for (const Wall* q : {&lane, &back, &yard}) {
        std::vector<Open> o;
        const bool behind = q == &back;
        struct Hole {
            float a, b;
            bool door;
        };
        for (const Hole& h : {Hole{.82f, 2.01f, false},
                              {2.93f, 4.06f, false},
                              {6.74f, 7.95f, true},
                              {8.82f, 9.97f, false},
                              {11.69f, 12.7f, false},
                              {14.73f, 15.73f, false}}) {
            if (behind && h.b > 9) break;
            float a = h.a, b = h.b;
            if (q == &yard) a = DEEP - h.b, b = DEEP - h.a;
            if (behind && h.door) a = WIDE - 3.7f, b = WIDE - 2.5f;
            o.push_back(
                {a, b, s.z + (h.door ? YARD + .12f : 3.45f), s.z + 5.3f, OK::Window, false, 0, uint32_t(h.a * 10)});
        }
        pierce(m, *q, s.z + YARD - .6f, s.z + 7.52f, o, M_PLASTER, PLASTER);
        for (auto& e : o) dress(m, *q, e, t);
        const Plane p{q->P(0, s.z), q->D(), {0, 1, 0}, q->N()};
        const std::vector<vec2> pro = {{.26f, 0}, {.26f, .22f}, {.2f, .22f}, {.13f, .12f}, {0, .09f}, {0, 0}};
        sweep(m, p, {{q->L + (q == &yard ? 0.f : .2f), 7.5f}, {q == &lane ? 0.f : -.2f, 7.5f}}, false, pro, M_GRANITE,
              STONE);
        for (float u : {0.f, q->L - .34f})
            q->slab(m, u, u + .34f, s.z + YARD - .6f, s.z + 7.52f, 0, .05f, M_GRANITE, STONE);
    }
    // the roof: four slopes, the one at the front behind the parapet
    const float o = .46f, r0 = 4.4f, r1 = DEEP - 4.2f, ridge = 10.5f;
    const vec3 A = s.P(-.3f, WIDE + o, eave), B = s.P(-DEEP - o, WIDE + o, eave), C = s.P(-DEEP - o, -o, eave),
               D = s.P(-.3f, -o, eave), R = s.P(-r0, MID, ridge), Q = s.P(-r1, MID, ridge);
    roofQuad(m, A, B, Q, R, CLAY);
    roofQuad(m, C, D, R, Q, CLAY);
    roofTri(m, B, C, Q, CLAY);
    roofTri(m, D, A, R, CLAY);
    for (auto& e : {std::array<vec3, 2>{R, Q}, {A, R}, {B, Q}, {C, Q}, {D, R}}) s.bar(e[0], e[1], .11f, .11f, 7, M_TILE, CLAY.scale(.96f));
    const vec3 down(0, -.09f, 0);
    for (auto& e : {std::array<vec3, 4>{A, B, s.P(-DEEP, WIDE, eave), s.P(-.3f, WIDE, eave)},
                    {B, C, s.P(-DEEP, 0, eave), s.P(-DEEP, WIDE, eave)},
                    {C, D, s.P(-.3f, 0, eave), s.P(-DEEP, 0, eave)}}) {
        m.quad(e[0] + down, e[3] + down, e[2] + down, e[1] + down, {0, -1, 0}, M_TILE, CLAY.scale(1.1f), {0, 0},
               {length(e[1] - e[0]), .5f});
        eaveTiles(m, e[0], e[1], normalize(e[0] - e[3]), CLAY);
    }
}

// The garden wall: a foot of stone, plaster, a coping that swings up to the pillars, and an iron fence in the hollow.
void gardenWall(const World& w, Mesh& m) {
    const Wall q(POST0, POST1);
    const float z = STREET;
    const Site s(m, POST0, std::atan2(q.n.x, q.n.y) * 180 / PI, z, true);
    const Plane p{q.P(0, z), q.D(), {0, 1, 0}, q.N()};
    auto low = [&](float u) { return w.ter.at(q.at(u, .4f)) - z - .3f; };
    auto pillar = [&](float u, float top) {
        const float half = .195f, foot = low(u);
        const auto ring = [&](float e) {
            return Ring{{-half - e, u - half - e},
                        {half + e, u - half - e},
                        {half + e, u + half + e},
                        {-half - e, u + half + e}};
        };
        s.box(0, u, half, half, foot, top - .41f, M_GRANITE, STONE, false);
        for (float h : {.86f, 1.72f, 2.58f})
            s.box(0, u, half + .002f, half + .002f, h, h + .01f, M_PLAIN, JOINT, false);
        s.loft(ring(.01f), top - .75f, ring(.035f), top - .71f, M_GRANITE, STONE, false, true);
        s.loft(ring(.035f), top - .71f, ring(.035f), top - .675f, M_GRANITE, STONE);
        s.loft(ring(.035f), top - .675f, ring(.01f), top - .65f, M_GRANITE, STONE, true);
        s.loft(ring(.005f), top - .42f, ring(.04f), top - .37f, M_GRANITE, STONE, false, true);
        s.loft(ring(.04f), top - .37f, ring(.13f), top - .31f, M_GRANITE, STONE, false, true);
        s.loft(ring(.16f), top - .31f, ring(.16f), top - .23f, M_GRANITE, STONE.scale(1.03f), false, true);
        s.loft(ring(.16f), top - .23f, ring(.06f), top - .13f, M_GRANITE, WORN);
        s.loft(ring(.06f), top - .13f, ring(-.07f), top, M_GRANITE, WORN, true);
    };
    for (vec2 e : {vec2(.2f, 4.02f), vec2(7.5f, 3.95f), vec2(9.7f, 3.92f), vec2(16.4f, 3.82f)}) pillar(e.x, e.y);
    const float flat = 2.28f, high = 3.2f, run = .95f, thick = .27f;
    for (vec2 e : {vec2(.39f, 7.31f), vec2(9.89f, 16.21f)}) {
        // the line of the coping: up at both ends in a quarter of an ellipse
        Ring top;
        const int n = 9;
        for (int k = 0; k <= n; k++) {
            const float a = PI / 2 * float(k) / n;
            top.push_back({e.x + run * (1 - std::cos(a)), high - (high - flat) * std::sin(a)});
        }
        for (int k = n; k >= 0; k--) {
            const float a = PI / 2 * float(k) / n;
            top.push_back({e.y - run * (1 - std::cos(a)), high - (high - flat) * std::sin(a)});
        }
        auto under = [&](vec2 a) {  // the lower edge of the coping
            const float d = std::min(a.x - e.x, e.y - a.x);
            return vec2(a.x < (e.x + e.y) / 2 ? std::max(e.x, a.x - thick * clampv(1 - d / run, 0.f, 1.f)) : std::min(e.y, a.x + thick * clampv(1 - d / run, 0.f, 1.f)),
                        a.y - thick * (.35f + .65f * clampv(d / run, 0.f, 1.f)));
        };
        Ring face = {{e.y, .64f}, {e.x, .64f}}, stone = top;
        for (vec2 a : top) face.push_back(under(a));
        for (size_t i = top.size(); i-- > 0;) stone.push_back(under(top[i]));
        plate(m, p, face, {}, -.15f, .15f, M_PLASTER, GREY, 1, true, false);
        plate(m, p, stone, {}, -.21f, .21f, M_GRANITE, STONE, 1, true);
        plate(m, p,
              {{e.x, std::min(low(e.x), low(e.y))}, {e.y, std::min(low(e.x), low(e.y))}, {e.y, .66f}, {e.x, .66f}}, {},
              -.18f, .18f, M_GRANITE, WORN, 1, true);
        // the fence
        const float a = e.x + .14f, b = e.y - .14f;
        auto foot = [&](float u) {
            const float d = std::min(u - e.x, e.y - u);
            return d >= run ? flat : high - (high - flat) * std::sqrt(std::max(0.f, 1 - (1 - d / run) * (1 - d / run)));
        };
        s.bar(q.P(a, z + 3.12f), q.P(b, z + 3.12f), .014f, .014f, 5, M_STEEL, FENCE);
        s.bar(q.P(a + .5f, z + flat + .1f), q.P(b - .5f, z + flat + .1f), .012f, .012f, 5, M_STEEL, FENCE);
        const int bars = int((b - a) / .1185f);
        for (int k = 0; k <= bars; k++) {
            const float u = lerp(a, b, float(k) / float(bars)), f = foot(u);
            if (f < 3.08f) s.bar(q.P(u, z + f), q.P(u, z + 3.24f), .009f, .009f, 5, M_STEEL, FENCE);
            s.turned(0, u, {{.009f, 3.23f}, {.022f, 3.26f}, {.024f, 3.29f}, {.013f, 3.33f}, {.002f, 3.38f}}, 6, M_STEEL,
                     FENCE);
            if (k == bars || LIGHT) continue;
            const float half = (b - a) / float(bars) / 2, c = u + half;
            vec3 last = q.P(c - half, z + 2.84f);  // the pointed loops under the rail
            for (int i = 1; i <= 8; i++) {
                const float t = float(i) / 8, x = std::fabs(2 * t - 1);
                const vec3 at =
                    q.P(c - half + 2 * half * t, z + 2.84f + .27f * std::sqrt(1 - x * x * .94f) - (i == 8 ? .066f : 0));
                s.bar(last, at, .006f, .006f, 3, M_STEEL, FENCE);
                last = at;
            }
            if (foot(c) > flat + .02f) continue;
            for (float d : {-1.f, 1.f}) {  // and the curls along its foot
                last = q.P(c + d * half * .5f + .033f, z + flat + .055f);
                for (int i = 1; i <= 7; i++) {
                    const float r = .033f * (1 - .06f * float(i)), g = 2 * PI * float(i) / 7;
                    const vec3 at = q.P(c + d * half * .5f + r * std::cos(g), z + flat + .055f + r * std::sin(g));
                    s.bar(last, at, .005f, .005f, 3, M_STEEL, FENCE);
                    last = at;
                }
            }
        }
    }
    // the plate of tiles with the name
    const Color ink(50, 52, 84);
    tilePlate(m, q, 10.1f, 10.97f, z + 1.16f, z + 1.64f, .15f);
    auto words = [&](const char* text, float h, float wide) {
        Mesh none;
        const float size = wide / plainLetters(none, text, {0, 0, 0}, {1, 0, 0}, {0, 1, 0}, 1, ink);
        plainLetters(m, text, q.P(10.535f - wide / 2, z + h, .17f), q.D(), {0, 1, 0}, size, ink);
    };
    words("aliança", 1.43f, .44f), words("artesanal", 1.27f, .58f);
    // the gate: one half stands open
    for (int k = 0; k < 2; k++) {
        const float hinge = k ? 9.47f : 7.73f, turn = (k ? 84.f : -6.f) * PI / 180, wide = .85f;
        const vec2 at = q.at(hinge), along = q.d * (k ? -1.f : 1.f);
        const vec2 d(along.x * std::cos(turn) + along.y * std::sin(turn), along.y * std::cos(turn) - along.x * std::sin(turn));
        const float base = .5f, mid = 1.55f;
        auto P = [&](float u, float h) { return toWorld(at + d * u, z + h); };
        auto head = [&](float u) { return 2.86f + .36f * std::pow(1 - u / wide, 1.8f); };
        for (float u : {.02f, wide}) s.bar(P(u, base), P(u, head(u) + .05f), .016f, .016f, 6, M_STEEL, FENCE, true);
        for (float h : {base + .02f, base + .3f, mid}) s.bar(P(0, h), P(wide, h), .014f, .014f, 5, M_STEEL, FENCE);
        for (int i = 1; i < 6; i++) {
            const float u = wide * float(i) / 6;
            s.bar(P(u, mid), P(u, head(u)), .008f, .008f, 5, M_STEEL, FENCE);
            s.bar(P(u, head(u)), P(u, head(u) + .12f), .018f, .002f, 5, M_STEEL, FENCE);
        }
        vec3 last = P(0, head(0));
        for (int i = 1; i <= 8; i++) {
            const vec3 now = P(wide * float(i) / 8, head(wide * float(i) / 8));
            s.bar(last, now, .012f, .012f, 5, M_STEEL, FENCE);
            last = now;
        }
        const int rows = LIGHT ? 0 : 5;
        for (int j = 0; j < rows; j++)  // scrolls fill the lower half
            for (int i = 0; i < 4; i++) {
                const vec2 c(wide * (float(i) + .5f) / 4, base + .3f + (mid - base - .3f) * (float(j) + .5f) / 5);
                const float r0 = .085f;
                last = P(c.x + r0, c.y);
                for (int e = 1; e <= 14; e++) {
                    const float a = 2 * PI * 1.4f * float(e) / 14 * ((i + j) & 1 ? 1.f : -1.f), r = r0 * (1 - .05f * float(e));
                    const vec3 now = P(c.x + r * std::cos(a), c.y + r * std::sin(a));
                    s.bar(last, now, .007f, .007f, 3, M_STEEL, FENCE);
                    last = now;
                }
            }
    }
    // the stairs behind it, up to the garden
    const float street = w.ter.at(q.at(8.79f, .5f)) - z + .13f;
    const int count = int(std::ceil((YARD - street) / .172f));
    const float rise = (YARD - street) / float(count), tread = .29f;
    for (int k = 0; k < count; k++)
        s.box(-.32f - tread * (float(k) + .5f) - (float(count - k) * tread) / 2 + tread / 2, 8.79f, (float(count - k) * tread) / 2, .75f, street + rise * float(k), street + rise * float(k + 1),
              M_GRANITE, WORN.scale(1.05f), true);
    s.box(-.16f, 8.79f, .17f, .64f, street - .4f, street + .01f, M_GRANITE, WORN, true);
    for (float y : {8.79f - .87f, 8.79f + .87f}) {
        const float deep = tread * float(count) + .5f, level = 2.16f, rises = .85f;
        s.box(-.2f - deep / 2, y, deep / 2, .11f, street - .3f, level - .1f, M_PLASTER, GREY, true);
        vec2 a(.2f, 3.05f);
        for (int k = 1; k <= 8; k++) {
            const float g = PI / 2 * float(k) / 7;
            const vec2 b = k < 8 ? vec2(.2f + rises * (1 - std::cos(g)), 3.05f - (3.05f - level) * std::sin(g))
                                 : vec2(.2f + deep, level);
            s.loft({{-b.x, y - .15f}, {-a.x, y - .15f}, {-a.x, y + .15f}, {-b.x, y + .15f}}, level - .24f,
                   {{-b.x, y - .15f}, {-a.x, y - .15f}, {-a.x, y + .15f}, {-b.x, y + .15f}}, (a.y + b.y) / 2, M_GRANITE,
                   STONE, true);
            a = b;
        }
    }
}

// The wall along the lane to the shops holds the garden; on its coping stand letters of rusted steel.
void laneWall(const World& w, Mesh& m) {
    const float z = STREET, top = 2.07f;
    const Wall first(POST1, KNEE), knee(KNEE, LANE0), q(LANE0, LANE1), on(LANE1, LANE2), last(LANE2, LANE3);
    for (const Wall* e : {&first, &knee, &q, &on, &last}) {
        const int n = std::max(1, int(e->L / 2));
        for (int k = 0; k < n; k++) {
            const float a = e->L * float(k) / float(n), b = e->L * float(k + 1) / float(n);
            const float foot = std::min(w.ter.at(e->at(a, .4f)), w.ter.at(e->at(b, .4f))) - .4f;
            if (foot > z + top) continue;
            e->slab(m, a, b, foot, z + top, -.3f, 0, M_PLASTER, PLASTER.scale(.97f));
            e->rect(m, a, b, z + YARD - .4f, z + top, 0, M_PLASTER, PLASTER.scale(.97f));
        }
        e->slab(m, 0, e->L, z + top, z + top + .17f, -.36f, .05f, M_GRANITE, WORN);
    }
    for (const Wall* e : {&q, &on, &last}) {
        const Wall inner(e->at(e->L, -.3f), e->at(0, -.3f));
        inner.rect(m, 0, inner.L, z + YARD - .6f, z + top, 0, M_PLASTER, PLASTER.scale(.95f));
    }
    // the red board of the shop stands on the wall, on a stone of its own, and is read from both sides
    const Color red(206, 52, 50), pale(244, 240, 234);
    q.slab(m, .62f, 1.82f, z + top - .1f, z + top + .5f, -.62f, -.2f, M_CONCRETE, Color(176, 172, 162));
    q.slab(m, .73f, 1.69f, z + top + .5f, z + 5.85f, -.55f, -.25f, M_STEEL, red);
    const Wall rear(q.at(2.42f, -.55f), q.at(0, -.55f));
    for (const Wall* e : {&q, &rear}) {
        const float o = e == &q ? -.246f : .004f;
        e->rect(m, .83f, 1.59f, z + 4.75f, z + 5.72f, o, M_PLAIN, pale);
        for (int k = 0; k < 5; k++)  // a heart in cross stitch, of our own design
            for (int i = 0; i < 5; i++) {
                static const char* const HEART[5] = {".x.x.", "xxxxx", "xxxxx", ".xxx.", "..x.."};
                if (HEART[k][i] != 'x') continue;
                const float u = 1.21f + (float(i) - 2) * .12f, h = z + 5.47f - float(k) * .12f;
                e->rect(m, u - .05f, u + .05f, h - .05f, h + .05f, o + .003f, M_PLAIN, red);
            }
        for (auto& [line, h, wide] : {std::tuple<const char*, float, float>{"aliança", 4.42f, .5f},
                                      {"artesanal", 4.27f, .6f},
                                      {"LOJA DE VENDA", 3.86f, .78f},
                                      {"Seja Bem Vindo!", 3.58f, .66f}}) {
            Mesh none;
            const float size = wide / plainLetters(none, line, {0, 0, 0}, {1, 0, 0}, {0, 1, 0}, 1, pale);
            plainLetters(m, line, e->P(1.21f - wide / 2, z + h, o + .003f), e->D(), {0, 1, 0}, size, pale);
        }
    }
    const std::string text = "CENTRO DE DINAMIZAÇÃO ARTESANAL - ALIANÇA ARTESANAL";
    Mesh none;
    const float own = plainLetters(none, text, {0, 0, 0}, {1, 0, 0}, {0, 1, 0}, .36f, RUST), letters = 45, wide = 14.5f;
    plainLetters(m, text, q.P(.78f, z + top + .17f, .04f), q.D(), {0, 1, 0}, .36f, RUST, .15f,
                 (wide - own) / (letters - 1));
    // two small doors of steel near the corner: the meters stand behind them
    const float foot = w.ter.at(q.at(.8f, .4f)) + .1f;
    const Color tin(226, 224, 214), slit(150, 148, 140);
    q.slab(m, .18f, 1.32f, foot, foot + .9f, 0, .018f, M_STEEL, tin);
    q.rect(m, .745f, .755f, foot, foot + .9f, .02f, M_PLAIN, slit.scale(.7f));
    for (float u : {.22f, 1.f})
        for (float h : {.2f, .66f})
            for (int k = 0; k < 3; k++)
                q.rect(m, u, u + .26f, foot + h + .04f * float(k), foot + h + .04f * float(k) + .014f, .02f, M_PLAIN,
                       slit);
    for (float h : {.2f, .7f}) q.rect(m, .5f, .7f, foot + h, foot + h + .1f, .02f, M_PLAIN, Color(34, 34, 36));
    plainLetters(m, "304", q.P(.25f, foot + 1.5f, .004f), q.D(), {0, 1, 0}, .12f, Color(120, 118, 110));
    // the neighbour's wall on the other side
    const Wall far(vec2(338.3f, 578.2f), vec2(326.2f, 592.f));
    far.slab(m, 0, far.L, z + YARD - 1.2f, z + 4.5f, -.12f, .12f, M_PLASTER, Color(232, 230, 222));
    far.slab(m, 0, far.L, z + 4.5f, z + 4.58f, -.2f, .2f, M_TILE, CLAY.scale(.9f));
}

}  // namespace

Ring artisansOutline() {
    const vec2 f = perpR(normalize(RIGHT - LEFT));
    return {LEFT, RIGHT, RIGHT - f * DEEP, LEFT - f * DEEP};
}

void meshArtisans(const World& w, const Building&, Mesh& m) {
    const vec2 f = perpR(normalize(RIGHT - LEFT));
    const Site s(m, LEFT, std::atan2(f.x, f.y) * 180 / PI, STREET, true);
    const Plane q{s.P(0, 0, 0), s.D(0, 1), {0, 1, 0}, s.D(1, 0)};
    front(s, q);
    sides(s);
    gardenWall(w, m);
    laneWall(w, m);
}

}  // namespace vv
