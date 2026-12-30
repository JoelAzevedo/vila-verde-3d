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
const vec2 LANE0(310.f, 585.2f), LANE1(323.4f, 568.5f);       // the wall along the lane
const Color STONE(196, 186, 168), WORN(172, 163, 146), PLASTER(240, 240, 236), GREY(214, 213, 206), RUST(118, 66, 44),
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
    const float spring = 5.95f, frame = half + .27f, in = .2f;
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
    plate(m, g, pane, {}, 0, 0, M_GLASS, Color(int(half / 2 * 255), int(std::min(h / 4, 1.f) * 255), 4 << 5 | 1 << 3 | 2, 0));
    auto bar = [&](float u0, float u1, float z0, float z1) { plate(m, q, rect(u0, u1, z0, z1), {}, -in, -in + .05f, M_METAL, DARK); };
    bar(u - half, u - half + .06f, sill, spring);
    bar(u + half - .06f, u + half, sill, spring);
    bar(u - half + .06f, u + half - .06f, spring - .2f, spring - .06f);
    bar(u - half + .06f, u + half - .06f, sill, sill + (door ? .1f : .06f));
    if (door) bar(u - .05f, u + .05f, sill + .1f, spring - .2f);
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

void front(const Site& s, const Plane& q) {
    Mesh& m = s.m;
    // the plaster between the stone, up to the curve of the cornice
    Ring face = {{.33f, 3.45f}, {WIDE - .33f, 3.45f}};
    for (vec2 p : curve(WIDE - .33f, .33f, 8.32f, 8.92f, 0, 1.95f, 1.5f, 24)) face.push_back(p);
    std::vector<Ring> gaps;
    for (float u : {2.53f, MID, WIDE - 2.53f})
        gaps.push_back(u == MID ? rect(u - .94f, u + .94f, 3.4f, 7.38f) : rect(u - .91f, u + .91f, 3.4f, 6.84f));
    plate(m, q, face, gaps, 0, 0, M_PLASTER, PLASTER);
    // plinth and corners
    for (vec2 a : {vec2(0, MID - .95f), vec2(MID + .95f, WIDE)}) {
        plate(m, q, rect(a.x, a.y, YARD - .6f, 3.42f), {}, 0, .06f, M_ASHLAR, STONE);
        plate(m, q, rect(a.x, a.y, 3.42f, 3.52f), {}, 0, .085f, M_GRANITE, STONE.scale(1.04f));
    }
    for (float u : {0.f, WIDE - .34f}) plate(m, q, rect(u, u + .34f, 3.52f, 8.24f), {}, 0, .07f, M_ASHLAR, STONE);
    // the three openings
    opening(s, q, 2.53f, .66f, 3.52f, 3.9f, 6.85f, 7.14f, 7.6f, 1.08f, false);
    opening(s, q, WIDE - 2.53f, .66f, 3.52f, 3.9f, 6.85f, 7.14f, 7.6f, 1.08f, false);
    opening(s, q, MID, .7f, YARD, 2.84f, 7.39f, 7.62f, 8.28f, 1.12f, true);
    plate(m, q, rect(MID - .72f, MID + .72f, 7.02f, 7.29f), {}, .05f, .075f, M_PLASTER, Color(232, 230, 222));
    // the cornice that runs up to a point, with the parapet on top of it
    const std::vector<vec2> pro = {{.46f, 0},   {.46f, .36f}, {.4f, .37f}, {.34f, .33f}, {.29f, .24f}, {.22f, .2f},
                                   {.17f, .1f}, {.02f, .085f}, {0, .07f},  {0, 0}};
    const Ring line = curve(WIDE + .06f, -.06f, 8.22f, 8.82f, 0, 1.95f, 1.5f, 24);
    sweep(m, q, line, false, pro, M_GRANITE, STONE);
    ending(m, q, line.back(), pro, true, M_GRANITE, STONE);
    ending(m, q, line.front(), pro, false, M_GRANITE, STONE);
    Ring wall = curve(0, WIDE, 8.6f, 9.2f, 0, 1.95f, 1.5f, 24);
    const Ring crest = curve(WIDE, 0, 9.62f, 10.2f, .5f, 1.6f, 1.9f, 26);
    wall.insert(wall.end(), crest.begin(), crest.end());
    plate(m, q, wall, {}, -.3f, .03f, M_GRANITE, WORN, 1, true);
    const std::vector<vec2> cap = {{.09f, -.34f}, {.09f, .08f}, {.03f, .08f}, {0, .03f}};
    sweep(m, q, crest, false, cap, M_GRANITE, STONE);
    for (float u : {0.f, WIDE}) {
        const float a = u > 0 ? u - .36f : u;
        plate(m, q, rect(a, a + .36f, 8.68f, 9.78f), {}, -.36f, .08f, M_GRANITE, STONE, 1, true);
        s.box(-.14f, a + .18f, .13f, .13f, 9.78f, 9.86f, M_GRANITE, WORN, true);
        vase(s, -.14f, a + .18f,
             {{.13f, 9.86f}, {.14f, 9.9f}, {.07f, 9.96f}, {.075f, 10.02f}, {.17f, 10.14f}, {.22f, 10.36f}, {.2f, 10.52f},
              {.25f, 10.62f}, {.26f, 10.7f}, {.2f, 10.72f}, {.12f, 10.6f}},
             20);
    }
    // the block in the middle and its vase
    s.box(-.14f, MID, .22f, .47f, 10.12f, 10.66f, M_GRANITE, STONE, true);
    plate(m, q, rect(MID - .4f, MID + .4f, 10.36f, 10.62f), {}, .08f, .1f, M_PLASTER, Color(236, 234, 228));
    const auto square = [&](float h, float d) { return Ring{{-.14f - d, MID - h}, {-.14f + d, MID - h}, {-.14f + d, MID + h}, {-.14f - d, MID + h}}; };
    s.loft(square(.34f, .2f), 10.66f, square(.36f, .22f), 10.92f, M_GRANITE, STONE);
    s.loft(square(.36f, .22f), 10.92f, square(.49f, .33f), 11.16f, M_GRANITE, STONE, false, true);
    s.loft(square(.5f, .34f), 11.16f, square(.5f, .34f), 11.28f, M_GRANITE, STONE.scale(1.04f), true, true);
    vase(s, -.14f, MID,
         {{.15f, 11.28f}, {.16f, 11.36f}, {.08f, 11.42f}, {.075f, 11.52f}, {.13f, 11.58f}, {.21f, 11.72f}, {.29f, 11.96f},
          {.31f, 12.14f}, {.25f, 12.24f}, {.29f, 12.3f}, {.27f, 12.36f}, {.12f, 12.42f}, {.06f, 12.5f}, {.085f, 12.57f},
          {.05f, 12.64f}, {.01f, 12.68f}},
         24);
    // the plate of tiles beside the door
    plate(m, q, rect(MID + 1.62f, MID + 2.02f, 4.82f, 5.16f), {}, 0, .025f, M_PLASTER, Color(226, 214, 190));
    plate(m, q, rect(MID + 1.66f, MID + 1.98f, 4.86f, 5.12f), {}, .025f, .028f, M_PLAIN, Color(150, 118, 86));
}

void sides(const Site& s) {
    Mesh& m = s.m;
    const float eave = 8.32f;
    const Wall lane(s.at(0, WIDE), s.at(-DEEP, WIDE)), back(s.at(-DEEP, WIDE), s.at(-DEEP, 0)), yard(s.at(-DEEP, 0), s.at(0, 0));
    Trim t;
    t.mat = M_GRANITE, t.col = STONE, t.w = .2f, t.out = .045f, t.depth = .2f, t.glass = 1, t.pane = 1;
    t.reveal = STONE;
    for (const Wall* q : {&lane, &back, &yard}) {
        std::vector<Open> o;
        const bool behind = q == &back;
        for (float u : {3.38f, 7.04f, 9.09f, 11.92f, 15.05f}) {
            if (behind && u > 9) break;
            const float c = q == &yard ? DEEP - u : behind ? (u < 4 ? 3.1f : WIDE - 3.1f) : u;
            o.push_back({c - .55f, c + .55f, s.z + 4.24f, s.z + 6.02f, OK::Window, false, 0, uint32_t(u * 10)});
        }
        pierce(m, *q, s.z + YARD - .6f, s.z + 7.96f, o, M_PLASTER, PLASTER);
        for (auto& e : o) dress(m, *q, e, t);
        const Plane p{q->P(0, s.z), q->D(), {0, 1, 0}, q->N()};
        const std::vector<vec2> pro = {{.26f, 0}, {.26f, .22f}, {.2f, .22f}, {.13f, .12f}, {0, .09f}, {0, 0}};
        sweep(m, p, {{q->L + (q == &yard ? 0.f : .2f), 7.94f}, {q == &lane ? 0.f : -.2f, 7.94f}}, false, pro, M_GRANITE, STONE);
        for (float u : {0.f, q->L - .34f}) q->slab(m, u, u + .34f, s.z + YARD - .6f, s.z + 7.96f, 0, .05f, M_ASHLAR, STONE);
    }
    // the roof: four slopes, the one at the front behind the parapet
    const float o = .46f, r0 = 4.4f, r1 = DEEP - 4.2f, ridge = 10.95f;
    const vec3 A = s.P(-.3f, WIDE + o, eave), B = s.P(-DEEP - o, WIDE + o, eave), C = s.P(-DEEP - o, -o, eave),
               D = s.P(-.3f, -o, eave), R = s.P(-r0, MID, ridge), Q = s.P(-r1, MID, ridge);
    roofQuad(m, A, B, Q, R, CLAY);
    roofQuad(m, C, D, R, Q, CLAY);
    roofTri(m, B, C, Q, CLAY);
    roofTri(m, D, A, R, CLAY);
    for (auto& e : {std::array<vec3, 2>{R, Q}, {A, R}, {B, Q}, {C, Q}, {D, R}}) s.bar(e[0], e[1], .11f, .11f, 7, M_TILE, CLAY.scale(.96f));
    const Color wood(222, 216, 204);
    const vec3 down(0, -.09f, 0);
    for (auto& e : {std::array<vec3, 4>{A, B, s.P(-DEEP, WIDE, eave), s.P(-.3f, WIDE, eave)},
                    {B, C, s.P(-DEEP, 0, eave), s.P(-DEEP, WIDE, eave)},
                    {C, D, s.P(-.3f, 0, eave), s.P(-DEEP, 0, eave)}}) {
        m.quad(e[0] + down, e[3] + down, e[2] + down, e[1] + down, {0, -1, 0}, M_PLASTER, wood, {0, 0}, {4, .5f});
        eaveTiles(m, e[0], e[1], normalize(e[0] - e[3]), CLAY);
    }
    // the red banner of the shop at the corner towards the lane
    const Color red(196, 38, 46), pale(244, 240, 234);
    lane.slab(m, .5f, 1.95f, s.z + 4.3f, s.z + 8.5f, .22f, .26f, M_PLAIN, red);
    lane.rect(m, .66f, 1.79f, s.z + 6.95f, s.z + 8.32f, .264f, M_PLAIN, pale);
    auto words = [&](const char* text, float z, float wide) {
        Mesh none;
        const float h = wide / plainLetters(none, text, {0, 0, 0}, {1, 0, 0}, {0, 1, 0}, 1, pale);
        plainLetters(m, text, lane.P(1.225f - wide / 2, s.z + z, .264f), lane.D(), {0, 1, 0}, h, pale);
    };
    words("aliança", 6.1f, .74f), words("artesanal", 5.9f, .92f), words("LOJA DE VENDA", 5.35f, 1.14f);
}

// The garden wall: a foot of stone, plaster, a coping that swings up to the pillars, and an iron fence in the hollow.
void gardenWall(const World& w, Mesh& m) {
    const Wall q(POST0, POST1);
    const float z = STREET;
    const Site s(m, POST0, std::atan2(q.n.x, q.n.y) * 180 / PI, z, true);
    const Plane p{q.P(0, z), q.D(), {0, 1, 0}, q.N()};
    auto low = [&](float u) { return w.ter.at(q.at(u, .4f)) - z - .3f; };
    auto pillar = [&](float u, float half, float top) {
        const float foot = low(u);
        s.box(0, u, half + .04f, half + .04f, foot, .92f, M_ASHLAR, WORN, true);
        s.box(0, u, half, half, .92f, top - .72f, M_ASHLAR, STONE, false);
        const auto ring = [&](float e) { return Ring{{-half - e, u - half - e}, {half + e, u - half - e}, {half + e, u + half + e}, {-half - e, u + half + e}}; };
        s.loft(ring(.05f), top - .72f, ring(.05f), top - .62f, M_GRANITE, STONE, true, true);
        s.loft(ring(0), top - .62f, ring(.02f), top - .4f, M_GRANITE, STONE);
        s.loft(ring(.02f), top - .4f, ring(.22f), top - .24f, M_GRANITE, STONE, false, true);
        s.loft(ring(.24f), top - .24f, ring(.24f), top - .12f, M_GRANITE, STONE.scale(1.04f), true, true);
        s.loft(ring(.18f), top - .12f, ring(-half * .55f), top, M_GRANITE, WORN, true);
    };
    pillar(.14f, .45f, 4.28f), pillar(7.83f, .32f, 4.22f), pillar(9.75f, .32f, 4.2f), pillar(16.4f, .32f, 4.05f);
    const float flat = 2.55f, high = 3.5f, run = .95f, thick = .27f;
    for (vec2 e : {vec2(.59f, 7.51f), vec2(10.07f, 16.08f)}) {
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
        Ring face = {{e.y, .9f}, {e.x, .9f}}, stone = top;
        for (vec2 a : top) face.push_back(under(a));
        for (size_t i = top.size(); i-- > 0;) stone.push_back(under(top[i]));
        plate(m, p, face, {}, -.15f, .15f, M_PLASTER, GREY, 1, true, false);
        plate(m, p, stone, {}, -.21f, .21f, M_GRANITE, STONE, 1, true);
        plate(m, p, {{e.x, std::min(low(e.x), low(e.y))}, {e.y, std::min(low(e.x), low(e.y))}, {e.y, .93f}, {e.x, .93f}}, {}, -.2f, .2f, M_CONCRETE, WORN.scale(.92f), 1, true);
        // the fence
        const float a = e.x + .14f, b = e.y - .14f;
        auto foot = [&](float u) {
            const float d = std::min(u - e.x, e.y - u);
            return d >= run ? flat : high - (high - flat) * std::sqrt(std::max(0.f, 1 - (1 - d / run) * (1 - d / run)));
        };
        s.bar(q.P(a, z + 3.4f), q.P(b, z + 3.4f), .014f, .014f, 5, M_STEEL, FENCE);
        s.bar(q.P(a + .5f, z + flat + .1f), q.P(b - .5f, z + flat + .1f), .012f, .012f, 5, M_STEEL, FENCE);
        const int bars = int((b - a) / .15f);
        for (int k = 0; k <= bars; k++) {
            const float u = lerp(a, b, float(k) / float(bars)), f = foot(u);
            if (f < 3.36f) s.bar(q.P(u, z + f), q.P(u, z + 3.52f), .009f, .009f, 5, M_STEEL, FENCE);
            s.turned(0, u, {{.009f, 3.5f}, {.024f, 3.54f}, {.018f, 3.6f}, {.002f, 3.67f}}, 6, M_STEEL, FENCE);
            if (k == bars || LIGHT) continue;
            const float half = (b - a) / float(bars) / 2, c = u + half;
            vec3 last = q.P(c - half, z + 3.12f);  // the pointed loops under the rail
            for (int i = 1; i <= 8; i++) {
                const float t = float(i) / 8, x = std::fabs(2 * t - 1);
                const vec3 at = q.P(c - half + 2 * half * t, z + 3.12f + .27f * std::sqrt(1 - x * x * .94f) - (i == 8 ? .066f : 0));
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
    const Color blue(74, 92, 132), ink(70, 78, 100);
    q.slab(m, 10.5f, 11.3f, z + 1.4f, z + 1.94f, .15f, .165f, M_AZULEJO, Color(236, 238, 238));
    for (auto& r : {std::array<float, 4>{10.5f, 11.3f, 1.4f, 1.46f}, {10.5f, 11.3f, 1.88f, 1.94f}, {10.5f, 10.56f, 1.46f, 1.88f}, {11.24f, 11.3f, 1.46f, 1.88f}})
        q.rect(m, r[0], r[1], z + r[2], z + r[3], .167f, M_PLAIN, blue);
    auto words = [&](const char* text, float h, float wide) {
        Mesh none;
        const float size = wide / plainLetters(none, text, {0, 0, 0}, {1, 0, 0}, {0, 1, 0}, 1, ink);
        plainLetters(m, text, q.P(10.9f - wide / 2, z + h, .168f), q.D(), {0, 1, 0}, size, ink);
    };
    words("aliança", 1.69f, .46f), words("artesanal", 1.5f, .58f);
    // the gate: its two halves stand open
    for (int k = 0; k < 2; k++) {
        const float hinge = k ? 9.42f : 8.16f, turn = (k ? 1.f : -1.f) * 88 * PI / 180, wide = .62f;
        const vec2 at = q.at(hinge), along = q.d * (k ? -1.f : 1.f);
        const vec2 d(along.x * std::cos(turn) + along.y * std::sin(turn), along.y * std::cos(turn) - along.x * std::sin(turn));
        const float base = .5f, mid = 1.72f;
        auto P = [&](float u, float h) { return toWorld(at + d * u, z + h); };
        auto head = [&](float u) { return 3.16f + .36f * std::pow(1 - u / wide, 1.8f); };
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
        const int rows = LIGHT ? 0 : 4;
        for (int j = 0; j < rows; j++)  // scrolls fill the lower half
            for (int i = 0; i < 3; i++) {
                const vec2 c(wide * (float(i) + .5f) / 3, base + .3f + (mid - base - .3f) * (float(j) + .5f) / 4);
                const float r0 = .1f;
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
    for (float y : {8.79f - .87f, 8.79f + .87f}) s.box(-.3f - tread * float(count) / 2, y, tread * float(count) / 2 + .1f, .12f, street - .3f, YARD + .1f, M_PLASTER, GREY, true);
}

// The wall along the lane to the shops holds the garden; on its coping stand letters of rusted steel.
void laneWall(const World& w, Mesh& m) {
    const float z = STREET, top = 2.8f;
    const Wall first(POST1, LANE0), q(LANE0, LANE1);
    for (const Wall* e : {&first, &q}) {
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
    const Wall inner(q.at(q.L, -.3f), q.at(0, -.3f));
    inner.rect(m, 0, inner.L, z + YARD - .4f, z + top, 0, M_PLASTER, PLASTER.scale(.95f));
    plainLetters(m, "CENTRO DE DINAMIZAÇÃO ARTESANAL", q.P(.75f, z + top + .17f, .02f), q.D(), {0, 1, 0}, .34f, RUST, .07f, .035f);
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
