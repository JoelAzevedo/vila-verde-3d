// Terraces of restaurants: square parasols, tables with cloths, woven chairs, timber decks behind rails, sails, an
// arbour of bent steel, boxes with flowering shrubs, benches of planks. Seen on pictures of April and May 2024 and on
// the aerial photo of 2025. One model serves them all; data/traced.geojson says how long it is, what it stands on and
// what colours it has.
#include "carve.h"
#include "facade.h"
#include "front.h"

namespace vv {
namespace {

const Color POLE(38, 38, 40), WOVEN(44, 40, 41), IRON(56, 50, 48);

Color tinted(const GeoFeature* f, const char* key, Color usual) {
    Color c = usual;
    if (f) isColour(f->get(key), c);
    return c;
}
Rng dice(const Site& s) { return Rng(mix64(uint64_t(int64_t(s.c.x * 50)) << 20 ^ uint64_t(int64_t(s.c.y * 50)))); }

// Four faces that hang a little between eight ribs, a short valance, a dark pole on a weight.
void parasol(const Site& s, float x, float y, float half, float up, Color cloth) {
    const float rise = half * .24f, drop = .13f;
    s.bar(s.P(x, y, 0), s.P(x, y, up + rise + .06f), .032f, .032f, s.fine ? 10 : 5, M_STEEL, POLE);
    s.box(x, y, .34f, .34f, 0, .08f, M_CONCRETE, Color(92, 90, 88));
    const vec2 q[4] = {{half, -half}, {half, half}, {-half, half}, {-half, -half}};
    const vec3 T = s.P(x, y, up + rise);
    for (int k = 0; k < 4; k++) {
        const vec2 a = q[k], b = q[(k + 1) & 3], m = (a + b) * .5f;
        const vec3 A = s.P(x + a.x, y + a.y, up), B = s.P(x + b.x, y + b.y, up),
                   M = s.P(x + m.x * .985f, y + m.y * .985f, up + .03f);
        for (int half_ = 0; half_ < 2; half_++) {
            const vec3 L = half_ ? M : A, R = half_ ? B : M, n = normalize(cross(R - L, T - L));
            for (int e = 0; e < 2; e++) {  // from above and from below
                const Color c = e ? cloth.scale(.72f) : cloth;
                const uint32_t i = s.m.vert(e ? R : L, e ? -n : n, M_CLOTH, 0, 0, c);
                s.m.vert(e ? L : R, e ? -n : n, M_CLOTH, half, 0, c);
                s.m.vert(T, e ? -n : n, M_CLOTH, half / 2, half, c);
                s.m.tri(i, i + 1, i + 2);
            }
            const vec3 down(0, -drop, 0), o = normalize(cross(R - L, vec3(0, 1, 0)));
            const vec3 no = dot(o, (L + R) * .5f - T) < 0 ? -o : o;
            s.m.quad(L + down, R + down, R, L, no, M_CLOTH, cloth.scale(.94f), {0, 0}, {half, drop});
            s.m.quad(R + down, L + down, L, R, -no, M_CLOTH, cloth.scale(.7f), {0, 0}, {half, drop});
        }
        if (s.fine)  // ribs, and the stretchers that hold them
            for (vec2 r : {a, m}) {
                const vec3 e = s.P(x + r.x, y + r.y, up + (r.x == m.x && r.y == m.y ? .03f : 0));
                s.bar(T - vec3(0, .03f, 0), e - vec3(0, .02f, 0), .011f, .009f, 4, M_STEEL, POLE);
                s.bar(s.P(x, y, up - .5f), T + (e - T) * .5f - vec3(0, .03f, 0), .009f, .009f, 4, M_STEEL, POLE);
            }
    }
}
// A chair of woven strands with low arms.
void wovenChair(const Site& s, Color c) {
    if (!s.fine) {
        s.box(0, 0, .22f, .22f, .36f, .45f, M_CLOTH, c);
        s.box(-.21f, 0, .02f, .22f, .45f, .84f, M_CLOTH, c);
        return;
    }
    for (float u : {-.2f, .2f})
        for (float v : {-.2f, .2f}) s.bar(s.P(u, v, 0), s.P(u, v, .4f), .016f, .018f, 5, M_PLAIN, c.scale(.8f));
    s.box(0, 0, .23f, .23f, .38f, .45f, M_CLOTH, c, true, true);
    s.solid({{-.24f, -.23f}, {-.2f, -.23f}, {-.17f, 0}, {-.2f, .23f}, {-.24f, .23f}, {-.215f, 0}}, .45f, .84f, M_CLOTH,
            c.scale(1.08f));
    for (float v : {-.23f, .23f}) {
        s.bar(s.P(-.22f, v, .66f), s.P(.18f, v, .64f), .02f, .02f, 5, M_CLOTH, c);
        s.bar(s.P(.18f, v, .64f), s.P(.2f, v, .42f), .018f, .018f, 5, M_CLOTH, c);
    }
}
// One of white plastic, with holes in its back like leaves.
void plasticChair(const Site& s, Color c) {
    for (float u : {-.2f, .2f})
        for (float v : {-.2f, .2f})
            s.bar(s.P(u * 1.1f, v * 1.1f, 0), s.P(u * .9f, v * .9f, .43f), .018f, .02f, s.fine ? 6 : 4, M_PLAIN, c);
    s.box(0, 0, .22f, .22f, .42f, .455f, M_PLAIN, c, true, true);
    const int n = s.fine ? 4 : 1;
    for (int k = 0; k < n; k++) {  // bars with gaps between them
        const float y = n > 1 ? lerp(-.18f, .18f, float(k) / float(n - 1)) : 0, w = n > 1 ? .035f : .2f;
        s.box(-.215f, y, .012f, w, .45f, .83f, M_PLAIN, c.scale(.97f));
    }
    s.box(-.215f, 0, .014f, .215f, .8f, .85f, M_PLAIN, c);
}
void foldingChair(const Site& s, Color wood, Color cloth) {  // the kind that directors of films sit on
    for (float v : {-.24f, .24f}) {
        s.bar(s.P(-.2f, v, 0), s.P(.2f, v, .44f), .016f, .016f, 4, M_WOOD, wood);
        s.bar(s.P(.2f, v, 0), s.P(-.2f, v, .44f), .016f, .016f, 4, M_WOOD, wood);
        s.bar(s.P(-.22f, v, .42f), s.P(-.24f, v, .88f), .016f, .016f, 4, M_WOOD, wood);
        s.box(0, v, .24f, .022f, .6f, .625f, M_WOOD, wood, true, true);
    }
    s.box(0, 0, .19f, .235f, .43f, .445f, M_CLOTH, cloth, true, true);
    s.box(-.235f, 0, .006f, .245f, .68f, .86f, M_CLOTH, cloth);
}
// A table with its chairs. kind: "cloth" (a cloth down to half its height), "wood", "plain".
void dining(const Site& s, float x, float y, float turn, const std::string& kind, const std::string& seat, Color top,
            Color chairs, int seats) {
    const Site t(s.m, s.at(x, y), std::atan2(s.f.x, s.f.y) * 180 / PI + turn, s.z, s.fine);
    if (kind == "cloth") {
        t.box(0, 0, .41f, .41f, .44f, .755f, M_CLOTH, top);
        if (t.fine)
            for (int k = 0; k < 4; k++) {  // glasses and plates
                const float a = float(k) * PI / 2, c = std::cos(a), q = std::sin(a);
                t.turned(.24f * c, .24f * q, {{0, .757f}, {.1f, .757f}, {.115f, .768f}}, 12, M_PLAIN,
                         Color(238, 236, 232));
                t.turned(.24f * c - .15f * q, .24f * q + .15f * c,
                         {{.026f, .757f}, {.006f, .765f}, {.006f, .82f}, {.03f, .85f}, {.027f, .92f}}, 8, M_PLAIN,
                         Color(204, 212, 214));
            }
    } else t.box(0, 0, .39f, .39f, .715f, .745f, kind == "wood" ? M_WOOD : M_PLAIN, top, true, true);
    for (float u : {-.33f, .33f})
        for (float v : {-.33f, .33f})
            t.bar(t.P(u, v, 0), t.P(u, v, .72f), .02f, .02f, 4, kind == "wood" ? M_WOOD : M_STEEL,
                  kind == "wood" ? top.scale(.8f) : IRON);
    for (int k = 0; k < seats; k++) {
        const float a = (seats == 2 ? 180.f : 90.f) * float(k), r = .66f + .06f * std::sin(float(k) * 2.1f + x * 3 + y),
                    w = a * PI / 180;
        const vec2 p(std::cos(w) * r, std::sin(w) * r);
        const Site c(s.m, t.at(p.x, p.y),
                     std::atan2(-(t.f * p.x + t.r * p.y).x, -(t.f * p.x + t.r * p.y).y) * 180 / PI +
                         7 * std::sin(float(k) * 5 + y),
                     s.z, s.fine);
        if (seat == "white") plasticChair(c, chairs);
        else if (seat == "folding") foldingChair(c, top, chairs);
        else wovenChair(c, chairs);
    }
}
// Wires between posts, a board below: what keeps people from stepping off a deck.
void meshRail(const Site& s, vec2 a, vec2 b, float h, Color c) {
    const float L = length(b - a);
    const int n = std::max(1, int(L / 3.4f + .5f));
    const vec2 d = (b - a) / L;
    for (int k = 0; k <= n; k++) {
        const vec2 p = a + d * (L * float(k) / float(n));
        s.box(p.x, p.y, .03f, .03f, -.05f, h, M_WOOD, c);
    }
    for (float z : {.02f, h - .05f})
        s.bar(s.P(a.x, a.y, z + .02f), s.P(b.x, b.y, z + .02f), .022f, .022f, 4, M_WOOD, c);
    if (!s.fine) return;
    for (float z = .1f; z < h - .08f; z += .075f)
        s.bar(s.P(a.x, a.y, z), s.P(b.x, b.y, z), .0032f, .0032f, 3, M_STEEL, IRON);
    for (float u = .15f; u < L; u += .15f) {
        const vec2 p = a + d * u;
        s.bar(s.P(p.x, p.y, .04f), s.P(p.x, p.y, h - .04f), .0032f, .0032f, 3, M_STEEL, IRON);
    }
}
void picketRail(const Site& s, vec2 a, vec2 b, float h, Color c) {
    const float L = length(b - a);
    const vec2 d = (b - a) / L;
    for (float z : {.2f, h - .2f}) s.bar(s.P(a.x, a.y, z), s.P(b.x, b.y, z), .03f, .03f, 4, M_WOOD, c.scale(.8f));
    const float step = s.fine ? .13f : .3f;
    for (float u = .05f; u < L; u += step) {
        const vec2 p = a + d * u, w = d * (step * .33f), o = perpR(d) * .035f;
        s.solid({p - w + o, p + w + o, p + w + o * 1.5f, p - w + o * 1.5f}, .04f, h, M_WOOD,
                c.scale(.94f + .1f * hash2(int(u * 40), int(L * 10), 3)));
    }
}
void shrubs(const Site& s, float half, float deep, float h, Color box,
            bool bloom) {  // a long box with flowering shrubs
    Rng g = dice(s);
    const int n = s.fine ? 4 : 1;
    for (int k = 0; k < n; k++) {
        const float z = h * float(k) / float(n);
        s.box(0, 0, deep, half, z + (s.fine ? .012f : 0), z + h / float(n), M_WOOD, box.scale(1 - .05f * float(k & 1)),
              false);
    }
    s.box(0, 0, deep - .03f, half - .03f, h - .12f, h - .05f, M_SOIL, Color(120, 98, 78));
    for (int k = 0, m = std::max(2, int(half / .34f)); k < m; k++) {
        const float y = lerp(-half + .25f, half - .25f, m > 1 ? float(k) / float(m - 1) : .5f);
        const vec3 foot = s.P(g.range(-.12f, .12f), y, h - .1f);
        const float r = g.range(.42f, .58f), up = g.range(.62f, .95f);
        bush(s.m, g, foot, r, up, 15, s.fine ? 190 : 24, s.fine ? .16f : .36f);
        if (bloom && s.fine)
            for (int j = 0; j < 9; j++) {
                const float a = g.f() * 2 * PI, t = g.range(.25f, .95f),
                            q = r * std::sin(PI * std::min(.93f, t)) * 1.02f;
                flowerHead(s.m, g, foot + vec3(q * std::cos(a), up * t, q * std::sin(a)), .05f, Color(214, 92, 128),
                           true);
            }
    }
}
// Bent tubes that carry a flat pale roof and come down on both sides; palings of plain wood between them, with boxes of
// plants hung along their top, and a few tables inside. The end at the left of its heading is open.
void arbour(const Site& s, float half, float deep, float up) {
    const Color frame(150, 142, 130), roof(206, 202, 192), pale(196, 142, 100), tub(112, 112, 110);
    const float R = .42f;
    for (float y : {-half, half}) {
        std::vector<vec2> way = {{-deep, 0}, {-deep, up - R}};
        for (int k = 1; k <= 6; k++)
            way.push_back(
                {-deep + R - R * std::cos(PI / 2 * float(k) / 6), up - R + R * std::sin(PI / 2 * float(k) / 6)});
        for (int k = 0; k <= 6; k++)
            way.push_back(
                {deep - R + R * std::sin(PI / 2 * float(k) / 6), up - R + R * std::cos(PI / 2 * float(k) / 6)});
        way.push_back({deep, 0});
        for (size_t k = 0; k + 1 < way.size(); k++) {
            const vec2 a = way[k], b = way[k + 1], d = normalize(b - a), n = perpL(d) * .07f;
            for (float w : {-.055f, .055f}) {
                const vec3 A = s.P(a.x + n.x, y + w, a.y + n.y), B = s.P(b.x + n.x, y + w, b.y + n.y),
                           E = s.P(b.x - n.x, y + w, b.y - n.y), F = s.P(a.x - n.x, y + w, a.y - n.y);
                const vec3 N = s.D(0, w < 0 ? -1 : 1);
                s.m.quad(w < 0 ? B : A, w < 0 ? A : B, w < 0 ? F : E, w < 0 ? E : F, N, M_STEEL, frame, {0, 0},
                         {1, .14f});
            }
            for (float e : {1.f, -1.f}) {
                const vec3 A = s.P(a.x + n.x * e, y - .055f, a.y + n.y * e),
                           B = s.P(b.x + n.x * e, y - .055f, b.y + n.y * e), up_(0, 0, 0);
                const vec3 E = s.P(b.x + n.x * e, y + .055f, b.y + n.y * e),
                           F = s.P(a.x + n.x * e, y + .055f, a.y + n.y * e), N = normalize(s.D(n.x * e, 0, n.y * e));
                (void)up_;
                s.m.quad(e > 0 ? A : F, e > 0 ? B : E, e > 0 ? E : B, e > 0 ? F : A, N, M_STEEL, frame, {0, 0},
                         {1, .11f});
            }
        }
    }
    for (float x : {-deep + .5f, deep - .5f}) s.box(x, 0, .05f, half, up - .1f, up + .02f, M_STEEL, frame, true, true);
    s.box(0, 0, deep - .3f, half + .06f, up - .02f, up + .06f, M_STEEL, roof, true, true);
    Rng g = dice(s);
    auto paling = [&](bool side, float at, float from, float to) {  // along a long side, or across an end
        const float L = to - from, tall = 1.06f;
        auto put = [&](float c, float h, float out, float w, float z0, float z1, Mat mt, Color col) {
            if (side) s.box(at + out, c, w, h, z0, z1, mt, col, true, true);
            else s.box(c, at + out, h, w, z0, z1, mt, col, true, true);
        };
        const float away = at > 0 ? 1.f : -1.f;
        for (float z : {.2f, .84f}) put((from + to) / 2, L / 2, -away * .03f, .016f, z, z + .07f, M_WOOD, pale.scale(.9f));
        const int n = s.fine ? int(L / .125f) : 1;
        for (int k = 0; k < n; k++)
            put(from + L * (float(k) + .5f) / float(n), s.fine ? .046f : L / 2, 0, .011f, .07f, tall, M_WOOD,
                s.fine ? pale.scale(g.range(.86f, 1.08f)) : pale.scale(.82f));
        const int boxes = std::max(1, int(L / .95f));
        for (int k = 0; k < boxes; k++) {
            const float c = from + L * (float(k) + .5f) / float(boxes);
            put(c, .25f, away * .13f, .1f, tall - .2f, tall + .02f, M_PLAIN, tub);
            const vec3 foot = side ? s.P(at + away * .13f, c, tall - .02f) : s.P(c, at + away * .13f, tall - .02f);
            bush(s.m, g, foot, .13f, g.range(.16f, .32f), 15, s.fine ? 34 : 6, s.fine ? .12f : .26f);
        }
    };
    for (float x : {-deep, deep}) paling(true, x, -half + .1f, half - .1f);
    paling(false, -half, -deep + .1f, deep - .1f);
    for (float y : {-half * .45f, half * .35f}) {  // tables with their chairs, seen between the palings
        s.box(0, y, .38f, .38f, .7f, .74f, M_PLAIN, Color(70, 64, 60), true, true);
        s.box(0, y, .04f, .04f, 0, .7f, M_STEEL, Color(52, 50, 50), false);
        for (float e : {-1.f, 1.f}) {
            s.box(e * .66f, y, .2f, .2f, .42f, .46f, M_PLAIN, Color(46, 44, 46), true, true);
            s.box(e * .85f, y, .02f, .2f, .46f, .84f, M_PLAIN, Color(46, 44, 46), true, true);
            for (float q : {-.17f, .17f}) s.box(e * .66f, y + q, .16f, .016f, 0, .42f, M_STEEL, Color(46, 44, 46), false);
        }
    }
    clippedBlock(s, g, 0, half, {deep - .3f, .2f}, .16f, 1.12f, 5.f, 15, Color(70, 92, 56), 46);
    for (float y : {-half * .55f, half * .2f}) dining(s, 0, y, 45, "wood", "woven", Color(120, 84, 58), WOVEN, 4);
}
// A white cloth held by three posts.
void sails(const Site& s, float half, float deep, int count, Color cloth) {
    for (int k = 0; k < count; k++) {
        const float a = lerp(-half, half, float(k) / float(count)), b = lerp(-half, half, float(k + 1) / float(count)),
                    m = (a + b) / 2;
        const vec3 p[3] = {s.P(-deep, k & 1 ? a : b, 3.3f), s.P(-deep, k & 1 ? b : a, 2.95f),
                           s.P(deep, k & 1 ? b : a, 2.55f + .35f * float(k & 1))};
        const int n = s.fine ? 8 : 2;
        const vec3 mid = (p[0] + p[1] + p[2]) / 3;
        auto at = [&](int i, int j) {  // the edges are cut hollow, the middle hangs
            const float u = float(i) / float(n), v = float(j) / float(n), w = 1 - u - v;
            const vec3 q = p[0] * u + p[1] * v + p[2] * w;
            const float edge = u * v + v * w + w * u;
            return q + (mid - q) * (.18f * (1 - std::min(1.f, edge * 3))) * (1 - std::max(u, std::max(v, w))) -
                   vec3(0, .5f * u * v * w * 3, 0);
        };
        vec3 no = normalize(cross(p[1] - p[0], p[2] - p[0]));
        if (no.y < 0) no = -no;
        for (int i = 0; i < n; i++)
            for (int j = 0; i + j < n; j++)
                for (int h = 0; h < 2 && i + j + h < n; h++) {
                    const vec3 A = h ? at(i + 1, j + 1) : at(i, j), B = at(i + 1, j), C = at(i, j + 1);
                    for (int e = 0; e < 2; e++) {
                        const vec3 N = e ? -no : no;
                        const bool turn = dot(cross(B - A, C - A), N) < 0;
                        const uint32_t q = s.m.vert(A, N, M_CLOTH, 0, 0, e ? cloth.scale(.86f) : cloth);
                        s.m.vert(turn ? C : B, N, M_CLOTH, 1, 0, e ? cloth.scale(.86f) : cloth),
                            s.m.vert(turn ? B : C, N, M_CLOTH, 0, 1, e ? cloth.scale(.86f) : cloth);
                        s.m.tri(q, q + 1, q + 2);
                    }
                }
        (void)m;
        s.bar(vec3(p[2].x, s.z, p[2].z), p[2] + vec3(0, .12f, 0), .045f, .04f, s.fine ? 8 : 5, M_STEEL,
              Color(150, 154, 156));
    }
}
// A round hut for guests: posts in a ring, sheets of smoky plastic between them, a cone of canvas on top.
void roundHut(const Site& s, float r, float wall, float top, Color sheet, Color cloth) {
    const int n = s.fine ? 24 : 12;
    auto ring = [&](float q) {
        Ring o;
        for (int k = 0; k < n; k++) o.push_back({q * std::cos(2 * PI * float(k) / float(n)), q * std::sin(2 * PI * float(k) / float(n))});
        return o;
    };
    s.loft(ring(r), 0, ring(r), wall, M_CLOTH, sheet);
    s.loft(ring(r * 1.02f), 0, ring(r * 1.02f), .3f, M_WOOD, sheet.scale(.6f));
    s.loft(ring(r * 1.08f), wall - .09f, ring(r * 1.08f), wall + .02f, M_CLOTH, cloth.scale(.86f));
    s.loft(ring(r * 1.08f), wall + .02f, ring(r * .52f), lerp(wall, top, .52f), M_CLOTH, cloth);  // it sags a little
    s.loft(ring(r * .52f), lerp(wall, top, .52f), ring(.05f), top, M_CLOTH, cloth);
    s.bar(s.P(0, 0, top - .1f), s.P(0, 0, top + .16f), .03f, .012f, s.fine ? 8 : 4, M_STEEL, POLE);
    for (int k = 0; k < 8; k++) {
        const float a = PI / 4 * float(k), x = std::cos(a), y = std::sin(a);
        s.bar(s.P(x * r * 1.015f, y * r * 1.015f, 0), s.P(x * r * 1.015f, y * r * 1.015f, wall), .03f, .03f, s.fine ? 6 : 4, M_WOOD,
              Color(52, 42, 36));
        if (s.fine)
            s.bar(s.P(x * r * 1.09f, y * r * 1.09f, wall + .03f), s.P(x * .06f, y * .06f, top + .01f), .012f, .012f, 4, M_CLOTH,
                  cloth.scale(.7f));
    }
}
// A big parasol that is closed: the cloth hangs in folds round its pole.
void closedParasol(const Site& s, float top, Color cloth) {
    s.box(0, 0, .28f, .28f, 0, .07f, M_CONCRETE, Color(92, 90, 88));
    s.bar(s.P(0, 0, 0), s.P(0, 0, top), .025f, .025f, s.fine ? 8 : 5, M_WOOD, Color(150, 116, 80));
    s.turned(0, 0, {{.11f, top * .24f}, {.17f, top * .3f}, {.14f, top * .62f}, {.1f, top * .86f}, {.02f, top + .02f}}, s.fine ? 20 : 8, M_CLOTH, cloth,
             [](float a, float) { return 1 + .16f * std::sin(a * 5); });
}
// The trolley that growers send flowers on: four posts of steel, boards, pots side by side.
void trolley(const Site& s, float half, float deep, float h, int boards) {
    Rng g = dice(s);
    const Color steel(172, 176, 178), green(74, 104, 56);
    static const Color BLOOM[] = {{206, 62, 84}, {226, 132, 168}, {240, 236, 228}, {236, 190, 60}, {178, 40, 46}, {148, 96, 168}};
    for (float x : {-deep, deep})
        for (float y : {-half, half}) s.bar(s.P(x, y, .08f), s.P(x, y, h), .016f, .016f, s.fine ? 6 : 4, M_STEEL, steel);
    for (int k = 0; k < boards; k++) {
        const float z = lerp(.16f, h - .06f, float(k) / float(std::max(1, boards - 1)));
        s.box(0, 0, deep, half, z - .02f, z, M_WOOD, Color(150, 134, 112), true, true);
        const int n = std::max(2, int(half * 2 / .19f)), rows = s.fine ? 2 : 1;
        for (int j = 0; j < n; j++)
            for (int row = 0; row < rows; row++) {
                const float y = lerp(-half + .09f, half - .09f, float(j) / float(n - 1)) + g.range(-.02f, .02f),
                            x = rows > 1 ? (row ? -.5f : .5f) * deep : 0, up = g.range(.12f, .24f);
                const Color c = BLOOM[g.irange(0, 5)];
                if (!s.fine) {
                    s.box(x, y, deep * .8f, .08f, z, z + .07f, M_PLAIN, Color(120, 66, 48), false);
                    s.box(x, y, deep * .85f, .09f, z + .07f, z + .07f + up, M_PLAIN, mix(green, c, .35f));
                    continue;
                }
                s.turned(x, y, {{.045f, z}, {.062f, z + .1f}, {.05f, z + .1f}}, 8, M_PLAIN, Color(134, 74, 54));
                bush(s.m, g, s.P(x, y, z + .08f), .1f, up, 15, 16, .07f);
                for (int q = 0; q < 4; q++) flowerHead(s.m, g, s.P(x + g.range(-.08f, .08f), y + g.range(-.08f, .08f), z + .1f + up * g.range(.6f, 1.05f)), .028f, c, true);
            }
    }
}
}  // namespace

// x points to the street, y to the left along the terrace; length and depth are those of what it stands on.
bool terraceThing(const Site& s, const std::string& model, const GeoFeature* f) {
    auto num = [&](const char* key, float usual) { return f ? f->num(key, usual) : usual; };
    auto str = [&](const char* key, const char* usual) {
        return f && !f->get(key).empty() ? f->get(key) : std::string(usual);
    };
    if (model == "shrub box") {
        shrubs(s, num("length", 2.4f) / 2, num("depth", 1) / 2, num("height", .5f), tinted(f, "colour", {58, 46, 42}),
               str("bloom", "1") == "1");
        return true;
    }
    if (model == "arbour") return arbour(s, num("length", 6.4f) / 2, num("depth", 2.9f) / 2, num("height", 2.6f)), true;
    if (model == "plank bench") return plankBench(s, num("length", 2.3f) / 2), true;
    if (model == "round hut")
        return roundHut(s, num("length", 2.8f) / 2, num("height", 1.8f), num("top", 2.5f), tinted(f, "colour", {92, 80, 70}),
                        tinted(f, "cloth", {120, 112, 104})),
               true;
    if (model == "closed parasol") return closedParasol(s, num("height", 2.4f), tinted(f, "cloth", {212, 204, 190})), true;
    if (model == "flower trolley")
        return trolley(s, num("length", 1.35f) / 2, num("depth", .56f) / 2, num("height", 1.85f), int(num("boards", 5))), true;
    if (model != "terrace") return false;
    const float half = num("length", 6) / 2, deep = num("depth", 3) / 2, up = num("deck", 0),
                rail = num("rail_height", .95f);
    const Color wood = tinted(f, "boards", {118, 78, 56});
    const Site t(s.m, s.c, std::atan2(s.f.x, s.f.y) * 180 / PI, s.z + up, s.fine);
    if (up > .02f) {
        const int n = s.fine ? std::max(1, int(up / .14f + .5f)) : 1;
        for (int k = 0; k < n; k++)  // boards round it
            s.box(0, 0, deep, half, k ? up * float(k) / float(n) + .006f : -.4f, up * float(k + 1) / float(n), M_WOOD,
                  wood.scale(1 - .06f * float(k & 1)), false);
        s.box(0, 0, deep, half, up - .01f, up, M_WOOD, wood.scale(.86f));
    }
    if (const std::string r = str("rail", ""); !r.empty()) {
        const Color c = tinted(f, "rail_colour", {104, 66, 48});
        // `gate`: where one gets in, along the side towards the street from its left end
        const float g0 = half - num("gate", -9), g1 = g0 - num("gate_width", 1.2f);
        auto side = [&](vec2 a, vec2 b) {
            if (length(b - a) < .15f) return;
            if (r == "pickets") picketRail(t, a, b, rail, c);
            else meshRail(t, a, b, rail, c);
        };
        const float x = deep - .05f, y = half - .05f;
        if (g0 < half && g1 > -half) side({x, y}, {x, g0}), side({x, g1}, {x, -y});
        else side({x, y}, {x, -y});
        side({x, -y}, {-x, -y});
        side({-x, y}, {x, y});
        if (str("back", "0") == "1") side({-x, -y}, {-x, y});
    }
    const int shades = int(num("parasols", 0));
    for (int k = 0; k < shades; k++)
        parasol(t, num("shade_out", 0), half * (1 - (2 * float(k) + 1) / float(shades)), num("shade", 1.7f),
                num("shade_height", 2.3f), tinted(f, "cloth", {112, 92, 84}));
    if (const int n = int(num("sails", 0))) sails(t, half, deep, n, tinted(f, "cloth", {242, 242, 240}));
    const int along = int(num("along", 0)), across = int(num("across", 1));
    for (int i = 0; i < along; i++)
        for (int j = 0; j < across; j++) {
            float y = lerp(half, -half, (float(i) + .5f) / float(along)),
                  x = lerp(deep, -deep, (float(j) + .5f) / float(across));
            if (shades && std::fabs(x - num("shade_out", 0)) < .5f)  // the pole stands there
                for (int k = 0; k < shades; k++)
                    if (const float p = half * (1 - (2 * float(k) + 1) / float(shades)); std::fabs(y - p) < .6f)
                        x += x >= num("shade_out", 0) ? .62f : -.62f;
            dining(t, x, y, num("turn_tables", 0), str("tables", "cloth"), str("chairs", "woven"),
                   tinted(f, "top", {118, 88, 76}), tinted(f, "seat_colour", WOVEN), int(num("seats", 4)));
        }
    return true;
}

}  // namespace vv
