// What stands on the car parks of supermarkets and round filling stations: rows of cars under white cloth, trolleys one
// inside the other, yellow stops for wheels, roofs over pumps with their pillars, pumps, boards with prices. One model
// serves each; data/traced.geojson says how many, how long and in which colours. Sizes were measured in street pictures
// of 2022 to 2024 and on the aerial photo of 2025, see docs/DATA.md. No emblem of a brand is on any of them.
#include "carve.h"
#include "facade.h"
#include "front.h"
#include "text.h"
#include "told.h"

namespace vv {
namespace {

const Color YELLOW(236, 158, 30), TAR(24, 25, 27);
inline float sq(float x) { return x * x; }

// Slanting stripes of black and yellow round a post, so that nobody drives into it.
void warning(const Site& s, float x, float y, float half, float z0, float z1) {
    const float h = z1 - z0, o = half + .004f;
    const int n = s.fine ? 5 : 1;
    const vec2 way[4] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};
    for (vec2 d : way) {
        const vec2 t(-d.y, d.x);
        auto at = [&](float a, float z) { return s.P(x + d.x * o + t.x * a, y + d.y * o + t.y * a, z); };
        if (n == 1) {
            s.m.quad(at(-half, z0), at(half, z0), at(half, z1), at(-half, z1), s.D(d.x, d.y), M_PLAIN,
                     mix(YELLOW, TAR, .45f), {0, 0}, {1, 1});
            continue;
        }
        const float p = h / float(n), lean = std::min(p * .9f, half * 1.4f);
        for (int k = 0; k < n; k++) {
            const float a = z0 + p * float(k), w = p * .52f;
            auto up = [&](float z) { return clampv(z, z0, z1); };
            s.m.quad(at(-half, up(a)), at(half, up(a + lean)), at(half, up(a + lean + w)), at(-half, up(a + w)),
                     s.D(d.x, d.y), M_PLAIN, YELLOW, {0, 0}, {1, 1});
        }
    }
}

// Cloth stretched over a row of parking places. x points from the posts to the lane, y to the left; each length of
// cloth hangs between two arms that reach out from posts, and two struts at either end push it up into a long back.
struct SailRow {
    const Site& s;
    const Notes& q;
    const float D, H, rise, back;
    const Color cloth, lining, iron;
    SailRow(const Site& site, const Notes& notes)
        : s(site),
          q(notes),
          D(notes.num("depth", 4.8f)),
          H(notes.num("height", 2.62f)),
          rise(notes.num("rise", 1.f)),
          back(notes.num("posts", .4f)),
          cloth(notes.tint("cloth", {226, 225, 219})),
          lining(notes.tint("lining", {58, 60, 62})),
          iron(notes.tint("frame", {27, 28, 30})) {}

    // Height of the cloth above its corners: t runs from 0 to 1 across, a is the distance from the nearer end.
    float swell(float a, float L, float t) const {
        const float across = 1 - std::pow(std::fabs(2 * t - 1), 1.3f),  // slack towards the edges
            run = std::min(2.7f, L * .42f), e = clampv(a / run, 0.f, 1.f), end = 1 - std::pow(1 - e, 1.7f),
                    mid = 1 - 4 * sq(.5f - clampv(a / L, 0.f, .5f)),  // the back is a little bent
            A = across * (.88f + .12f * mid), B = end, k = .13f, h = clampv(.5f + .5f * (B - A) / k, 0.f, 1.f);
        const float edge = .09f * mid * (1 - across);  // its hem rises between the arms as well
        return rise * std::max(0.f, lerp(B, A, h) - k * h * (1 - h)) + edge;
    }
    void sheet(float x0, float x1, float y0, float y1, float z0, float z1) const {
        const float L = y0 - y1;  // y falls from left to right
        const int nu = s.fine ? std::max(8, int(L / .55f)) : 6, nv = s.fine ? 10 : 4;
        const float drawn = std::min(.16f, L * .02f);  // the long edges are cut hollow
        auto at = [&](float i, float j) {
            const float a = L * i, t = j, mid = 4 * i * (1 - i), cut = drawn * mid;
            return s.P(lerp(x0 + cut, x1 - cut, t), y0 - a, lerp(z0, z1, i) + H + swell(std::min(a, L - a), L, t));
        };
        for (int side = 0; side < 2; side++) {
            const uint32_t k = uint32_t(s.m.v.size());
            const Color c = side ? lining : cloth;
            for (int i = 0; i <= nu; i++)
                for (int j = 0; j <= nv; j++) {
                    const float u = float(i) / float(nu), v = float(j) / float(nv), e = .02f;
                    const vec3 p = at(u, v), du = at(std::min(1.f, u + e), v) - at(std::max(0.f, u - e), v),
                               dv = at(u, std::min(1.f, v + e)) - at(u, std::max(0.f, v - e));
                    vec3 n = normalize(cross(du, dv));
                    if (n.y < 0) n = -n;
                    s.m.vert(side ? p - vec3(0, .012f, 0) : p, side ? -n : n, M_CLOTH, L * u, D * v, c);
                }
            for (int i = 0; i < nu; i++)
                for (int j = 0; j < nv; j++) {
                    const uint32_t a = k + uint32_t(i * (nv + 1) + j), b = a + uint32_t(nv + 1);
                    if (side) s.m.tri(a, a + 1, b + 1), s.m.tri(a, b + 1, b);
                    else s.m.tri(a, b + 1, a + 1), s.m.tri(a, b, b + 1);
                }
        }
        if (!s.fine) return;
        for (float v : {0.f, 1.f})  // the hem
            for (int i = 0; i < nu; i++)
                s.bar(at(float(i) / float(nu), v), at(float(i + 1) / float(nu), v), .013f, .013f, 4, M_CLOTH,
                      cloth.scale(.93f));
    }
    // The arm at one end of a length of cloth, and what holds the cloth to it.
    void arm(float x0, float x1, float y, float z, float dir) const {
        const float top = z + H - .1f, mid = (x0 + x1) / 2, in = std::min(2.35f, 2.35f);
        for (float x : {mid - (x1 - x0) * .25f, mid + (x1 - x0) * .25f})
            s.bar(s.P(x, y, top - .04f), s.P(mid + (x - mid) * .25f, y + dir * in, z + H + rise * .8f), .032f, .026f,
                  s.fine ? 6 : 4, M_STEEL, iron);
        if (!s.fine) return;
        for (float x : {x0 + .05f, x1 - .05f}) {  // a bent tube at each corner
            const float o = x < mid ? -.02f : .02f;
            const vec3 a = s.P(x, y + dir * .1f, top - .06f), b = s.P(x + o * 3, y + dir * .2f, top - .02f),
                       c = s.P(x + o * 3, y + dir * .22f, z + H + .06f), d = s.P(x, y + dir * .3f, z + H + .1f);
            s.bar(a, b, .034f, .034f, 7, M_STEEL, iron), s.bar(b, c, .034f, .034f, 7, M_STEEL, iron),
                s.bar(c, d, .034f, .03f, 7, M_STEEL, iron);
        }
    }
    void post(float x, float y, float z, float x0, float x1) const {
        const float top = z + H - .1f, h = .08f;
        if (q.on("twin", false)) {  // round legs, one near either end of the arm
            const float leg = q.num("leg", .085f);
            for (float e : {x0 + (x1 - x0) * .16f, x1 - (x1 - x0) * .16f})
                s.bar(s.P(e, y, z - .3f), s.P(e, y, top - .1f), leg, leg, s.fine ? 12 : 6, M_STEEL, iron);
        } else {
            s.box(x, y, h, h, z - .3f, top, M_STEEL, iron);
            if (s.fine) {
                for (float e : {-1.f, 1.f})  // flanges
                    s.box(x + e * (h - .008f), y, .008f, h + .03f, z, top, M_STEEL, iron.scale(1.12f), false);
                s.box(x, y, .16f, .16f, z - .1f, z + .022f, M_STEEL, iron.scale(1.2f));
            }
            if (q.on("stripes", true)) warning(s, x, y, h + (s.fine ? .001f : 0), z + .92f, z + 1.5f);
        }
        s.box((x0 + x1) / 2, y, (x1 - x0) / 2, .05f, top - .17f, top, M_STEEL, iron, true, true);
        if (s.fine)
            for (float zz : {top - .17f, top - .014f})
                s.box((x0 + x1) / 2, y, (x1 - x0) / 2, .085f, zz, zz + .014f, M_STEEL, iron, true, true);
    }
    void draw() const {
        std::vector<float> unit = q.list("units"), z = q.list("ground");
        if (unit.empty()) unit = {q.num("length", 10)};
        z.resize(unit.size() + 1, 0.f);
        float all = 0;
        for (float u : unit) all += u;
        const bool two = q.on("double", false);
        float y = all / 2;
        for (size_t k = 0; k <= unit.size(); k++) {
            const float zz = z[k];
            if (two) {
                post(0, y, zz, -D, D);
                for (int e = 0; e < 2; e++) {
                    if (k) arm(e ? .06f : -D, e ? D : -.06f, y, zz, 1);
                    if (k < unit.size()) arm(e ? .06f : -D, e ? D : -.06f, y, zz, -1);
                }
            } else {
                post(-D / 2 + back, y, zz, -D / 2, D / 2);
                if (k) arm(-D / 2, D / 2, y, zz, 1);
                if (k < unit.size()) arm(-D / 2, D / 2, y, zz, -1);
            }
            if (k == unit.size()) break;
            const float a = y - .13f, b = y - unit[k] + .13f;
            if (two) sheet(-D, -.05f, a, b, zz, z[k + 1]), sheet(.05f, D, a, b, zz, z[k + 1]);
            else sheet(-D / 2, D / 2, a, b, zz, z[k + 1]);
            y -= unit[k];
        }
    }
};

// Trolleys one inside the other, in a row along y; they are pushed towards its left end.
void trolleys(const Site& s, const Notes& q) {
    const int n = std::max(2, int(q.num("count", 24)));
    const float pitch = q.num("pitch", .215f), L = pitch * float(n - 1), W = .27f;
    const Color net = q.tint("colour", {56, 62, 76}), grip = q.tint("grip", {40, 140, 74}), chrome(168, 172, 176);
    const std::vector<float> g = q.list("ground");  // at its two ends
    auto ground = [&](float y) {
        return g.size() > 1 ? lerp(g[0], g[1], clampv(.5f - y / std::max(.1f, L), 0.f, 1.f)) : 0.f;
    };
    if (!s.fine) {
        const float z0 = ground(L / 2), z1 = ground(-L / 2), z = (z0 + z1) / 2;
        s.box(0, 0, W, L / 2 + .3f, z + .44f, z + .95f, M_PLAIN, net);
        s.box(0, 0, W * .96f, L / 2 + .3f, z + .95f, z + 1.f, M_PLAIN, mix(net, grip, .5f));
        s.box(0, 0, W * .8f, L / 2 + .2f, z + .06f, z + .2f, M_PLAIN, chrome.scale(.62f), true, true);
        return;
    }
    Rng dice(mix64(uint64_t(int64_t(s.c.x * 50)) << 20 ^ uint64_t(int64_t(s.c.y * 50))));
    for (int k = 0; k < n; k++) {
        const float y = L / 2 - pitch * float(k) + dice.range(-.012f, .012f), z = ground(y);
        const bool last = k == n - 1, first = k == 0;
        const float deep = first ? .84f : pitch + .03f;                 // the basket of the first is seen whole
        const Color c = net.scale(dice.range(.95f, 1.25f)).withA(210);  // narrow bands, close together
        for (float e : {-1.f, 1.f}) {
            // the side: lower and narrower in front
            const float w0 = W, w1 = first ? W * .8f : W * .985f, low0 = .46f, low1 = first ? .6f : .485f, hi0 = .99f,
                        hi1 = first ? .93f : .975f;
            const vec3 A = s.P(e * w0 * .93f, y, z + low0), B = s.P(e * w1 * .93f, y + deep, z + low1),
                       C = s.P(e * w1, y + deep, z + hi1), F = s.P(e * w0, y, z + hi0);
            const vec3 N = s.D(e, 0);  // wire, one bar every four centimetres
            s.m.quad(A, B, C, F, N, M_RAIL, c, {0, .02f}, {deep * 4.2f, .9f});
            s.bar(s.P(e * W, y, z + .985f), s.P(e * w1, y + deep, z + hi1 + .005f), .012f, .012f, 4, M_PLAIN,
                  net.scale(1.25f));
            // legs of bent tube, wheels
            s.bar(s.P(e * .22f, y - .02f, z + .47f), s.P(e * .23f, y + .14f, z + .17f), .012f, .012f, 5, M_STEEL,
                  chrome);
            s.bar(s.P(e * .23f, y + .14f, z + .17f), s.P(e * .235f, y - .06f, z + .15f), .012f, .012f, 5, M_STEEL,
                  chrome);
            const vec3 hub = s.P(e * .235f, y - .06f, z + .062f), ax = s.D(1, 0) * .014f;
            s.m.tube(hub - ax, hub + ax, .06f, .06f, 9, M_PLAIN, Color(62, 64, 68), true);
            s.bar(s.P(e * .235f, y - .06f, z + .15f), hub + vec3(0, .02f, 0), .014f, .01f, 5, M_STEEL,
                  chrome.scale(.8f));
        }
        s.bar(s.P(-W - .02f, y - .05f, z + 1.02f), s.P(W + .02f, y - .05f, z + 1.02f), .017f, .017f, 7, M_PLAIN, grip,
              true);
        for (float e : {-1.f, 1.f})
            s.bar(s.P(e * W, y - .05f, z + 1.02f), s.P(e * W, y + .01f, z + .94f), .013f, .013f, 5, M_PLAIN,
                  grip.scale(.86f));
        if (last) {  // its flap closes the row
            s.m.quad(s.P(-W * .93f, y, z + .47f), s.P(W * .93f, y, z + .47f), s.P(W, y, z + .97f), s.P(-W, y, z + .97f),
                     s.D(0, -1), M_RAIL, c, {0, .02f}, {W * 8.4f, .9f});
        }
        if (first) {
            s.m.quad(s.P(W * .74f, y + deep, z + .6f), s.P(-W * .74f, y + deep, z + .6f),
                     s.P(-W * .8f, y + deep, z + .93f), s.P(W * .8f, y + deep, z + .93f), s.D(0, 1), M_RAIL, c,
                     {0, .02f}, {W * 6.7f, .9f});
            for (float e : {-1.f, 1.f}) {
                const vec3 hub = s.P(e * .17f, y + .7f, z + .062f), ax = s.D(1, 0) * .014f;
                s.m.tube(hub - ax, hub + ax, .06f, .06f, 9, M_PLAIN, Color(62, 64, 68), true);
                s.bar(s.P(e * .23f, y + .14f, z + .17f), s.P(e * .17f, y + .72f, z + .15f), .012f, .012f, 5, M_STEEL,
                      chrome);
            }
        }
    }
}

// Low blocks that stop the wheels of parked cars, one for each place along y.
void wheelStops(const Site& s, const Notes& q) {
    const int n = std::max(1, int(q.num("count", 1)));
    const float pitch = q.num("pitch", 2.5f), half = q.num("length", 1.8f) / 2, h = q.num("height", .11f);
    const Color c = q.tint("colour", {222, 176, 66});
    const std::vector<float> g = q.list("ground");
    for (int k = 0; k < n; k++) {
        const float t = n > 1 ? float(k) / float(n - 1) : 0, y = (.5f - t) * pitch * float(n - 1),
                    z = g.size() > 1 ? lerp(g[0], g[1], t) : 0;
        const Ring lo = {{-.085f, y - half}, {.085f, y - half}, {.085f, y + half}, {-.085f, y + half}},
                   hi = {{-.05f, y - half + .05f},
                         {.05f, y - half + .05f},
                         {.05f, y + half - .05f},
                         {-.05f, y + half - .05f}};
        s.loft(lo, z - .1f, hi, z + h, M_CONCRETE, c, true);
    }
}

// ---------------------------------------------------------------- filling stations

// The roof over the pumps: a flat box on pillars. x points to the side one looks at first, y to the left.
void fuelRoof(const Site& s, const Notes& q) {
    const float hx = q.num("depth", 7) / 2, hy = q.num("length", 14) / 2, z0 = q.num("height", 4.6f),
                t = q.num("thick", .9f), z1 = z0 + t, band = q.num("band_height", 0);
    const Color face = q.tint("colour", {52, 55, 58}), low = q.tint("band", {110, 190, 60}),
                under = q.tint("under", {212, 212, 206});
    Ring o = q.places("outline");  // one that is not a rectangle; names still go by `length` and `depth`
    if (o.size() < 3) o = {{-hx, -hy}, {hx, -hy}, {hx, hy}, {-hx, hy}};
    if (signedArea(o) < 0) std::reverse(o.begin(), o.end());
    if (band > 0) s.loft(o, z0, o, z0 + band, M_STEEL, low);
    s.loft(o, z0 + band, o, z1, M_STEEL, face);
    if (const auto line = q.list("line"); line.size() == 2)  // a stripe of another colour all round, from here to there
        s.loft(Site::grown(o, .004f), z0 + line[0], Site::grown(o, .004f), z0 + line[1], M_PLAIN, low);
    // the flat roof lies lower than its edge, the ceiling is made of narrow boards
    lid(s, o, z1 - .12f, true, M_METAL, Color(196, 198, 196));
    lid(s, o, z0 + .01f, false, M_PLAIN, under);
    if (s.fine) {
        float a = o[0].y, b = a;
        for (vec2 p : o) a = std::min(a, p.y), b = std::max(b, p.y);
        const int n = int((b - a) / .3f);
        for (int k = 1; k < n; k++) {
            const float y = lerp(a, b, float(k) / float(n));
            std::vector<float> x;  // where the joint enters and leaves the outline
            for (size_t i = 0; i < o.size(); i++) {
                const vec2 u = o[i], v = o[(i + 1) % o.size()];
                if ((u.y <= y) != (v.y <= y)) x.push_back(lerp(u.x, v.x, (y - u.y) / (v.y - u.y)));
            }
            std::sort(x.begin(), x.end());
            for (size_t i = 0; i + 1 < x.size(); i += 2)
                s.m.quad(s.P(x[i] + .02f, y - .004f, z0 + .007f), s.P(x[i] + .02f, y + .004f, z0 + .007f),
                         s.P(x[i + 1] - .02f, y + .004f, z0 + .007f), s.P(x[i + 1] - .02f, y - .004f, z0 + .007f),
                         {0, -1, 0}, M_PLAIN, under.scale(.72f), {0, 0}, {1, 1});
        }
    }
    const float r = q.num("pillar_width", .42f) / 2, d = q.num("pillar_depth", .3f) / 2,
                split = q.num("pillar_split", 2.6f);
    const Color white = q.tint("pillar", {232, 232, 228}), top = q.tint("pillar_top", {24, 112, 66});
    for (vec2 p : q.places("pillars")) {
        if (q.on("round", false))
            s.bar(s.P(p.x, p.y, -.3f), s.P(p.x, p.y, z0 + .02f), r, r, s.fine ? 20 : 8, M_PLASTER, white);
        else {
            s.box(p.x, p.y, d, r, -.3f, split, M_STEEL, white, false);
            s.box(p.x, p.y, d, r, split, z0 + .02f, M_STEEL, top, false);
        }
        for (float a : {-1.f, 1.f})  // lamps in the ceiling on both sides of each pillar
            for (float b : {-1.f, 1.f})
                s.box(clampv(p.x + a * hx * .5f, -hx + .6f, hx - .6f), clampv(p.y + b * 1.9f, -hy + .6f, hy - .6f),
                      .22f, .22f, z0 - .012f, z0 + .02f, M_LAMP, Color(255, 250, 236), false, true);
    }
    // names="side place height #colour words|#line;...": side 0 looks along x, 1 to the left of it, 2 back, 3 to the
    // right; place is where the middle of the word stands, counted to the right for whoever reads it
    if (!q.f || !(s.fine || readable)) return;
    for (auto& w : words(q.f->get("names"), ';')) {
        int side = 0;
        float at = 0, h = 0;
        char tint[32] = "", text[96] = "";
        if (std::sscanf(w.c_str(), " %d %f %f %31s %95[^\n]", &side, &at, &h, tint, text) < 5) continue;
        Color ink(240, 240, 236), line;
        isColour(tint, ink);
        std::string name = text, under_;
        if (const size_t bar = name.find('|'); bar != std::string::npos)
            under_ = name.substr(bar + 1), name.resize(bar);
        const vec2 out[4] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}}, d = out[side & 3],
                   t(-d.y, d.x);  // t is the way one reads
        const vec2 o = d * ((side & 1 ? hy : hx) + .02f) + t * at;
        Mesh none;
        const float wide = plainLetters(none, name, {0, 0, 0}, {1, 0, 0}, {0, 1, 0}, h, ink);
        const vec2 from = o - t * (wide / 2);
        const float low_ = z0 + (z1 - z0) * .36f;
        plainLetters(s.m, name, s.P(from.x, from.y, low_), s.D(t.x, t.y), {0, 1, 0}, h, ink);
        if (!isColour(under_, line)) continue;
        const vec2 a = o - t * (wide / 2), b = o + t * (wide / 2);
        s.m.quad(s.P(a.x, a.y, z0 + (z1 - z0) * .12f), s.P(b.x, b.y, z0 + (z1 - z0) * .12f),
                 s.P(b.x, b.y, z0 + (z1 - z0) * .25f), s.P(a.x, a.y, z0 + (z1 - z0) * .25f), s.D(d.x, d.y), M_PLAIN,
                 line, {0, 0}, {1, 1});
    }
}

// A light roof over rows of parked cars, with solar cells on it: an edge of sheet metal, dark beams under it, posts
// that lean outwards in front and upright ones behind. x points to the front; `posts` tells where they stand, counted
// from the left end for whoever looks at the front, `cells` how much of the roof has cells, along it and from the
// front.
void solarRoof(const Site& s, const Notes& q) {
    const float hx = q.num("depth", 5.6f) / 2, hy = q.num("length", 30) / 2, z0 = q.num("height", 3),
                z1 = z0 + q.num("thick", .33f), lean = q.num("lean", .65f);
    const Color edge = q.tint("colour", {150, 155, 160}), under = q.tint("under", {112, 40, 42}),
                post = q.tint("post", {206, 46, 42}), back = q.tint("back", {112, 36, 38});
    const Ring o = {{-hx, -hy}, {hx, -hy}, {hx, hy}, {-hx, hy}};
    s.loft(o, z0, o, z1, M_STEEL, edge);
    lid(s, o, z1 - .04f, true, M_METAL, q.tint("roof", {226, 229, 228}));
    lid(s, o, z0 + .06f, false, M_STEEL, under);
    if (s.fine)
        for (float x : {-hx + .2f, -hx / 3, hx / 3, hx - .2f})  // beams along it, which carry the sheets
            s.box(x, 0, .03f, hy - .05f, z0 - .1f, z0 + .06f, M_STEEL, under.scale(.86f), false, true);
    for (float u : q.list("posts")) {
        const float y = u - hy;
        s.box(0, y, hx - .15f, .05f, z0 - .24f, z0 - .1f, M_STEEL, under.scale(.8f), true, true);
        s.bar(s.P(hx - .3f - lean, y, -.5f), s.P(hx - .3f, y, z0 - .1f), .085f, .085f, s.fine ? 12 : 5, M_STEEL, post);
        s.bar(s.P(-hx + .55f, y, -.5f), s.P(-hx + .55f, y, z0 - .1f), .06f, .06f, s.fine ? 10 : 4, M_STEEL, back);
        if (q.on("lamps", true) && s.fine)  // a round lamp at the head of each post behind
            s.bar(s.P(-hx + .62f, y + .02f, z0 - .42f), s.P(-hx + .74f, y + .02f, z0 - .42f), .17f, .17f, 14, M_LAMP,
                  Color(250, 248, 240), true);
    }
    const std::vector<float> c = q.list("cells");
    if (c.size() != 4) return;
    const int rows = std::max(1, int((c[3] - c[2]) / 1.02f)), n = std::max(1, int((c[1] - c[0]) / 1.68f));
    const float a = (c[1] - c[0]) / float(n), b = (c[3] - c[2]) / float(rows);
    for (int i = 0; i < (s.fine ? n : 1); i++)
        for (int j = 0; j < (s.fine ? rows : 1); j++) {  // from afar one field does for all
            const float y0 = c[0] - hy + (s.fine ? a * float(i) + .015f : 0), y1 = s.fine ? y0 + a - .03f : c[1] - hy,
                        x1 = hx - c[2] - (s.fine ? b * float(j) + .015f : 0), x0 = s.fine ? x1 - b + .03f : hx - c[3];
            s.m.quad(s.P(x1, y0, z1 + .03f), s.P(x1, y1, z1 + .03f), s.P(x0, y1, z1 + .03f), s.P(x0, y0, z1 + .03f),
                     {0, 1, 0}, M_SOLAR, Color(30, 36, 58), {0, 0}, {y1 - y0, x1 - x0});
        }
}

// A wall of glass between slim posts, through which one sees what stands behind it; `door` tells from where to where it
// opens.
void glassWall(const Site& s, const Notes& q) {
    const float h = q.num("height", 2.7f), hy = q.num("length", 5) / 2, w = q.num("post", .08f) / 2;
    const Color black = q.tint("colour", {28, 29, 31}), glass(170, 186, 190, 46);
    std::vector<float> y = q.list("posts");  // from its left end, for whoever stands before it
    y.insert(y.begin(), w), y.push_back(2 * hy - w);
    const std::vector<float> door = q.list("door");
    auto at = [&](float u) { return u - hy; };  // y grows to the right of somebody who looks at it
    for (float u : y) s.box(0, at(u), .05f, w, -.05f, h, M_STEEL, black, false);
    for (auto [z0, z1] : {std::pair(-.02f, .07f), std::pair(h - .08f, h)})
        s.box(0, 0, .045f, hy, z0, z1, M_STEEL, black, true, true);
    for (size_t k = 0; k + 1 < y.size(); k++) {
        const float a = at(y[k] + w), b = at(y[k + 1] - w), m = (a + b) / 2;
        for (float o : {1.f, -1.f})
            s.m.quad(s.P(.004f * o, o > 0 ? b : a, .07f), s.P(.004f * o, o > 0 ? a : b, .07f),
                     s.P(.004f * o, o > 0 ? a : b, h - .08f), s.P(.004f * o, o > 0 ? b : a, h - .08f), s.D(o, 0),
                     M_RAIL, glass, {0, 0}, {b - a, h - .15f});
        if (door.size() == 2 && m > at(door[0]) && m < at(door[1])) {
            s.box(0, m, .04f, .03f, 0, 2.15f, M_STEEL, black, false);
            s.box(0, m, .045f, (b - a) / 2, 2.15f, 2.24f, M_STEEL, black, true, true);
            for (float e : {-.1f, .1f})
                s.bar(s.P(.07f, m + e, .8f), s.P(.07f, m + e, 1.25f), .014f, .014f, 6, M_STEEL, Color(190, 192, 192),
                      true);
        }
    }
}
// A pump: a cabinet with a display on both sides, hoses in a row, and beside it the tall panel with the grades.
void fuelPump(const Site& s, const Notes& q) {  // y runs along the island, one stands at x > 0 or x < 0
    const float hy = q.num("length", 1.5f) / 2, hx = .27f, z = q.num("isle", .15f), H = q.num("height", 1.38f);
    const Color body = q.tint("colour", {226, 228, 226}), dark = q.tint("lower", {38, 40, 42}),
                leaf = q.tint("band", {116, 190, 60});
    const float cut = hy * .16f;  // hoses on the left of it, the closed cabinet on the right
    const float isle = q.num("isle_length", hy * 2 + 1.1f) / 2, shift = q.num("isle_shift", 0);
    s.box(0, shift, .62f, isle, -.2f, z, M_CONCRETE, Color(170, 168, 160));
    s.box(0, (hy + cut) / 2, hx, (hy - cut) / 2, z, z + H, M_STEEL, Color(120, 124, 126));
    s.box(0, (hy + cut) / 2, hx + .015f, (hy - cut) / 2 + .015f, z + H, z + H + .5f, M_STEEL, body);
    s.box(0, (cut - hy) / 2, hx, (hy + cut) / 2, z, z + H * .66f, M_STEEL, dark);
    s.box(0, (cut - hy) / 2, hx + .008f, (hy + cut) / 2 + .008f, z + H * .66f, z + H * .72f, M_STEEL, leaf);
    static const Color grade[] = {Color(40, 150, 84), Color(70, 120, 190), Color(216, 190, 40), Color(40, 42, 44),
                                  Color(190, 60, 50)};
    for (float e : {-1.f, 1.f}) {
        const vec3 N = s.D(e, 0);
        auto plate = [&](float y0, float y1, float a, float b, float out, Color c) {
            const float x = e * (hx + out);
            if (e > 0) std::swap(y0, y1);
            s.m.quad(s.P(x, y0, z + a), s.P(x, y1, z + a), s.P(x, y1, z + b), s.P(x, y0, z + b), N, M_PLAIN, c, {0, 0},
                     {1, 1});
        };
        plate(cut + .04f, hy - .02f, H + .06f, H + .44f, .018f, Color(30, 34, 36));
        plate(cut + .1f, cut + (hy - cut) * .62f, H + .24f, H + .38f, .02f, Color(150, 172, 150));
        const int n = 5;
        for (int k = 0; k < n; k++) {
            const float y = lerp(cut + .07f, hy - .07f, float(k) / float(n - 1));
            plate(y - .045f, y + .045f, H - .17f, H - .09f, .003f, grade[k]);
            if (!s.fine) continue;
            const vec3 g = s.P(e * (hx + .06f), y, z + H * .62f);
            s.m.tube(g + vec3(0, .1f, 0), g - vec3(0, .1f, 0), .024f, .028f, 7, M_TRIM, TAR, true);
            // the hose hangs down to the island and up again
            vec3 was = g - vec3(0, .1f, 0);
            for (int i = 1; i <= 8; i++) {
                const float t = float(i) / 8, down = std::sin(t * PI) * .52f;
                const vec3 p =
                    s.P(e * (hx + .06f + .1f * std::sin(t * PI)), y + .05f * t, z + H * .62f - .1f - down + .4f * t);
                s.bar(was, p, .013f, .013f, 5, M_TRIM, TAR), was = p;
            }
        }
        if (!s.fine) plate(cut + .05f, hy - .05f, .25f, H * .75f, .06f, TAR);
        const float w = hy + cut;  // a slanting field in the colour of the band
        const float x = e * (hx + .004f);
        const vec3 a = s.P(x, cut - w * .98f, z + .06f), b = s.P(x, cut - w * .45f, z + .06f),
                   c = s.P(x, cut - w * .8f, z + H * .6f), d = s.P(x, cut - w * .98f, z + H * .6f);
        if (e > 0) s.m.quad(a, b, c, d, N, M_PLAIN, leaf.scale(.8f), {0, 0}, {1, 1});
        else s.m.quad(b, a, d, c, N, M_PLAIN, leaf.scale(.8f), {0, 0}, {1, 1});
    }
    if (!q.on("hoops", true)) return;
    for (float y : {shift - isle + .12f, shift + isle - .12f}) {  // hoops that keep cars away from it
        const vec3 a = s.P(-.42f, y, z + .22f), b = s.P(.42f, y, z + .22f);
        for (float x : {-.42f, .42f})
            s.bar(s.P(x, y, z - .05f), s.P(x, y, z + .22f), .045f, .045f, s.fine ? 8 : 5, M_PLAIN, YELLOW);
        s.bar(a, b, .045f, .045f, s.fine ? 8 : 5, M_PLAIN, YELLOW, true);
        if (s.fine)
            for (int k = 0; k < 3; k++)
                s.bar(a + (b - a) * (.12f + .3f * float(k)), a + (b - a) * (.24f + .3f * float(k)), .0465f, .0465f, 8,
                      M_PLAIN, TAR);
    }
}

// Digits as on the boards of filling stations, seven strokes each.
void digits(const Site& s, const std::string& t, float x, float y, float z, float h,
            Color c) {  // on a face that looks along x, from y to the right
    static const uint8_t LIT[10] = {0x77, 0x24, 0x5d, 0x6d, 0x2e, 0x6b, 0x7b, 0x25, 0x7f, 0x6f};
    const float w = h * .5f, e = h * .11f;
    auto stroke = [&](float a, float b, float lo, float hi) {
        s.m.quad(s.P(x, y + a, z + lo), s.P(x, y + b, z + lo), s.P(x, y + b, z + hi), s.P(x, y + a, z + hi), s.D(1, 0),
                 M_PLAIN, c, {0, 0}, {1, 1});
    };
    for (char ch : t) {
        if (ch == '.') {
            stroke(.02f * h, .14f * h, 0, .12f * h), y += h * .2f;
            continue;
        }
        if (ch < '0' || ch > '9') {
            y += w;
            continue;
        }
        const int on = LIT[ch - '0'];
        if (on & 1) stroke(0, w, h - e, h);
        if (on & 2) stroke(0, e, h / 2, h);
        if (on & 4) stroke(w - e, w, h / 2, h);
        if (on & 8) stroke(0, w, h / 2 - e / 2, h / 2 + e / 2);
        if (on & 16) stroke(0, e, 0, h / 2);
        if (on & 32) stroke(w - e, w, 0, h / 2);
        if (on & 64) stroke(0, w, 0, e);
        y += w + h * .16f;
    }
}

// A board that stands on the ground: fields of colour one above the other, words, rows of prices, the same on both
// sides. fields="z0 z1 #colour;..."  words="z height #colour text;..."  prices="z height #colour text;..."
void tallBoard(const Site& s, const Notes& q) {
    const float hy = q.num("width", 1.6f) / 2, hx = q.num("thick", .2f) / 2, H = q.num("height", 5),
                foot = q.num("foot", 0);
    const Color c = q.tint("colour", {236, 238, 236});
    s.box(0, 0, hx, hy, foot, H, M_STEEL, c, true, foot > 0);
    if (const float r = q.num("pole", 0); r > 0 && foot > 0) {  // on a single pole, thicker below
        const Color t = q.tint("legs", {120, 124, 128});
        s.bar(s.P(0, 0, -.3f), s.P(0, 0, foot * .55f), r, r, s.fine ? 16 : 7, M_STEEL, t);
        s.bar(s.P(0, 0, foot * .55f), s.P(0, 0, foot + .1f), r * .74f, r * .74f, s.fine ? 16 : 7, M_STEEL, t);
    } else if (foot > 0 && q.str("legs", "") != "none")
        for (float y : {-hy * .7f, hy * .7f})
            s.box(0, y, hx * .5f, .05f, -.3f, foot, M_STEEL, q.tint("legs", {120, 124, 128}), false);
    if (foot <= 0) s.box(0, 0, hx + .12f, hy + .12f, -.3f, q.num("plinth", .12f), M_CONCRETE, Color(176, 172, 164));
    const bool both = q.on("both", true), lit = q.on("lit", H > 4);  // the tall ones have lamps in them
    for (int side = 0; side < (both ? 2 : 1); side++) {
        const Site t(s.m, s.c, std::atan2(s.f.x, s.f.y) * 180 / PI + (side ? 180.f : 0.f), s.z, s.fine);
        auto rows = [&](const char* key, const std::function<void(float, float, Color, const std::string&)>& put) {
            if (!q.f) return;
            for (auto& w : words(q.f->get(key), ';')) {
                char tint[32] = "", text[96] = "";
                float a = 0, b = 0;
                if (std::sscanf(w.c_str(), " %f %f %31s %95[^\n]", &a, &b, tint, text) < 3) continue;
                Color k = c;
                isColour(tint, k), put(a, b, k, text);
            }
        };
        rows("fields", [&](float a, float b, Color k, const std::string&) {
            t.m.quad(t.P(hx + .003f, hy - .004f, a), t.P(hx + .003f, -hy + .004f, a), t.P(hx + .003f, -hy + .004f, b),
                     t.P(hx + .003f, hy - .004f, b), t.D(1, 0), M_PLAIN, k, {0, 0}, {1, 1});
        });
        if (s.fine || readable)
            rows("words", [&](float a, float h, Color k, const std::string& text) {
                Mesh none;
                const float w = plainLetters(none, text, {0, 0, 0}, {1, 0, 0}, {0, 1, 0}, h, k);
                const size_t from = t.m.v.size();
                plainLetters(t.m, text, t.P(hx + .02f, -w / 2, a), t.D(0, 1), {0, 1, 0}, h, k);
                for (size_t i = from; lit && i < t.m.v.size(); i++) t.m.v[i].mat = M_LAMP, t.m.v[i].c = k.withA(0);
            });
        if (s.fine || readable)
            rows("upright", [&](float a, float h, Color k, const std::string& text) {  // read from the foot to the top
                plainLetters(t.m, text, t.P(hx + .02f, h / 2, a), {0, 1, 0}, t.D(0, -1), h, k);
            });
        if (s.fine)
            rows("prices", [&](float a, float h, Color k, const std::string& text) {
                float w = 0;
                for (char ch : text) w += ch == '.' ? h * .2f : h * .66f;
                digits(t, text, hx + .02f, q.num("digits", 0) - w / 2, a, h, k);
            });
    }
}

// ---------------------------------------------------------------- terraces of restaurants beside a road

// A pergola: arches from post to post, cloth stretched over them, a line of little flags along its front. x points to
// the street, y to the left; it is made of `rows` by `units` fields with gaps between them.
void pergola(const Site& s, const Notes& q) {
    const float L = q.num("length", 11.6f), D = q.num("depth", 10.2f), H = q.num("height", 2.35f),
                gap = q.num("gap", .7f), bow = q.num("bow", .3f);
    const int units = std::max(1, int(q.num("units", 2))), rows = std::max(1, int(q.num("rows", 2)));
    const Color iron = q.tint("frame", {146, 84, 46}), cloth = q.tint("cloth", {232, 212, 176});
    static const Color FLAG[] = {{206, 44, 44}, {38, 92, 176}, {236, 190, 48}, {50, 140, 74}, {116, 66, 150}};
    const float l = (L - gap * float(units - 1)) / float(units), d = (D - gap * float(rows - 1)) / float(rows);
    const int n = s.fine ? 12 : 4;
    auto up = [&](float t) { return H + bow * (1 - std::pow(std::fabs(2 * t - 1), 2.6f)); };
    for (int j = 0; j < units; j++)
        for (int i = 0; i < rows; i++) {
            const float y0 = L / 2 - float(j) * (l + gap), y1 = y0 - l, x0 = -D / 2 + float(i) * (d + gap), x1 = x0 + d;
            for (float x : {x0, x1}) {
                for (float y : {y0, y1}) s.box(x, y, .055f, .055f, -.1f, H + .03f, M_STEEL, iron);
                for (int k = -1; k <= n; k++) {  // the arch reaches a little past its posts
                    const float a = float(k) / float(n), b = float(k + 1) / float(n);
                    s.bar(s.P(x, lerp(y0, y1, a), up(a)), s.P(x, lerp(y0, y1, b), up(b)), .06f, .06f, s.fine ? 6 : 4,
                          M_STEEL, iron);
                }
            }
            for (int k = 0; k <= (s.fine ? 6 : 0); k++) {
                const float t = float(k) / 6;
                s.bar(s.P(x0, lerp(y0, y1, t), up(t) + .05f), s.P(x1, lerp(y0, y1, t), up(t) + .05f), .022f, .022f, 5,
                      M_STEEL, iron.scale(1.1f));
            }
            const int nu = s.fine ? 24 : 4;
            for (int side = 0; side < 2; side++) {
                const uint32_t v0 = uint32_t(s.m.v.size());
                for (int k = 0; k <= nu; k++) {
                    const float t = lerp(.02f, .98f, float(k) / float(nu)),
                                sag = s.fine ? .05f * std::fabs(std::sin(t * PI * 6)) : 0, z = up(t) - .02f - sag,
                                slope = (up(t + .01f) - up(t - .01f)) / (.02f * l);
                    const vec3 N = normalize(s.D(0, slope, 1));
                    for (float x : {x0 + .08f, x1 - .08f})
                        s.m.vert(s.P(x, lerp(y0, y1, t), side ? z - .01f : z), side ? -N : N, M_CLOTH, x, t * l,
                                 side ? cloth.scale(.84f) : cloth);
                }
                for (int k = 0; k < nu; k++) {
                    const uint32_t a = v0 + uint32_t(k * 2);
                    s.m.tri(a, a + 1, a + 3), s.m.tri(a, a + 3, a + 2);
                }
            }
            if (!s.fine) continue;
            for (float x : {x0, x1}) {
                const int flags = int(l / .3f);
                for (int k = 0; k < flags; k++) {
                    const float a = float(k) / float(flags), b = float(k + 1) / float(flags);
                    auto line = [&](float t) { return H - .22f - .5f * t * (1 - t); };
                    const vec3 A = s.P(x, lerp(y0, y1, a), line(a)), B = s.P(x, lerp(y0, y1, b), line(b)),
                               C = (A + B) * .5f - vec3(0, .22f, 0);
                    s.bar(A, B, .004f, .004f, 3, M_CLOTH, Color(236, 234, 228));
                    const uint32_t v = s.m.vert(A, s.D(1, 0), M_CLOTH, 0, 0, FLAG[(k + j * 2 + i) % 5]);
                    s.m.vert(B, s.D(1, 0), M_CLOTH, 1, 0, FLAG[(k + j * 2 + i) % 5]),
                        s.m.vert(C, s.D(1, 0), M_CLOTH, .5f, 1, FLAG[(k + j * 2 + i) % 5]);
                    s.m.tri(v, v + 1, v + 2);
                }
            }
        }
}

// A little house to climb in: coloured panels between steel posts, a bowed roof, a slide in a green tube.
void playHouse(const Site& s, const Notes& q) {
    const float hx = q.num("depth", 4.2f) / 2, hy = q.num("length", 4.8f) / 2, H = q.num("height", 2.55f);
    const Color red(196, 50, 42), brown(122, 72, 50), clear(150, 160, 158), dark(48, 50, 52), steel(150, 154, 156),
        roof(96, 104, 102);
    for (float x : {-hx, 0.f, hx})
        for (float y : {-hy, 0.f, hy})
            if (x != 0 || y != 0)
                s.bar(s.P(x, y, -.1f), s.P(x, y, H + .15f), .035f, .035f, s.fine ? 8 : 4, M_STEEL, steel);
    auto panel = [&](vec2 a, vec2 b, float z0, float z1, Color c, int rings, float hole) {
        const vec2 t = normalize(b - a), o = perpR(t) * .02f;
        const vec3 N = s.D(o.x, o.y);
        s.m.quad(s.P(a.x + o.x, a.y + o.y, z0), s.P(b.x + o.x, b.y + o.y, z0), s.P(b.x + o.x, b.y + o.y, z1),
                 s.P(a.x + o.x, a.y + o.y, z1), normalize(N), M_PLAIN, c, {0, 0}, {1, 1});
        if (!s.fine) return;
        const vec2 mid = (a + b) * .5f;
        auto ring = [&](float r0, float r1, vec2 at, Color k) {
            for (int i = 0; i < 20; i++) {
                const float u = 2 * PI * float(i) / 20, v = 2 * PI * float(i + 1) / 20;
                auto P = [&](float r, float w) {
                    const vec2 p = mid + t * (at.x + r * std::cos(w)) + o * 1.4f;
                    return s.P(p.x, p.y, (z0 + z1) / 2 + at.y + r * std::sin(w));
                };
                s.m.quad(P(r0, u), P(r1, u), P(r1, v), P(r0, v), normalize(N), M_PLAIN, k, {0, 0}, {1, 1});
            }
        };
        const float r = std::min(length(b - a) * .4f, (z1 - z0) * .4f);
        if (hole > 0) ring(0, hole, {0, 0}, clear.scale(.6f)), ring(hole, hole + .05f, {0, 0}, Color(40, 70, 52));
        for (int k = 0; k < rings; k++)
            ring(r * (1 - .16f * float(k)) - .02f, r * (1 - .16f * float(k)), {0, 0}, Color(222, 220, 214));
    };
    // seen from outside each panel runs from left to right
    const float m = H * .5f;
    panel({hx, -hy}, {hx, -hy * .42f}, m, H, clear, 3, 0), panel({hx, -hy}, {hx, -hy * .42f}, .08f, m, red, 2, 0);
    panel({hx, -hy * .42f}, {hx, hy * .42f}, .08f, H, brown, 0, .36f);
    panel({hx, hy * .42f}, {hx, hy}, m, H, dark, 2, 0),
        panel({hx, hy * .42f}, {hx, hy}, .08f, m, brown.scale(1.2f), 2, 0);
    panel({hx, hy}, {0, hy}, .08f, H, Color(214, 212, 204), 1, .3f),
        panel({0, hy}, {-hx, hy}, .08f, H * .7f, brown, 2, 0);
    panel({-hx, hy}, {-hx, 0}, .08f, H, brown, 1, 0), panel({-hx, 0}, {-hx, -hy}, .08f, m, red, 2, 0);
    panel({-hx, -hy}, {0, -hy}, .08f, H, brown, 0, .4f), panel({0, -hy}, {hx, -hy}, m, H, dark, 2, 0),
        panel({0, -hy}, {hx, -hy}, .08f, m, red, 1, 0);
    s.box(0, 0, hx, hy, m - .04f, m, M_PLAIN, dark, true, true);
    const int n = s.fine ? 12 : 4;
    for (int k = 0; k < n; k++) {
        auto at = [&](int i) {
            const float t = float(i) / float(n);
            return vec2(lerp(-hy - .45f, hy + .45f, t), H + .1f + .42f * std::sin(t * PI) - .1f * t);
        };
        const vec2 a = at(k), b = at(k + 1);
        for (float w : {0.f, .05f}) {
            const vec3 N = normalize(s.D(0, -(b.y - a.y) / (b.x - a.x), 1));
            s.m.quad(s.P(hx + .35f, a.x, a.y + w), s.P(hx + .35f, b.x, b.y + w), s.P(-hx - .35f, b.x, b.y + w),
                     s.P(-hx - .35f, a.x, a.y + w), w > 0 ? N : -N, M_METAL, w > 0 ? roof : roof.scale(.7f), {0, 0},
                     {b.x - a.x, 2 * hx});
        }
    }
    const Color tube(44, 104, 70);  // it leaves the house in the south and turns towards the car park
    vec3 was = s.P(-hx * .4f, -hy, 1.75f);
    const int seg = s.fine ? 14 : 5;
    for (int k = 1; k <= seg; k++) {
        const float t = float(k) / float(seg), w = t * PI * .9f;
        const vec3 p =
            s.P(-hx * .4f - 1.15f * (1 - std::cos(w)), -hy - 1.35f * std::sin(w) - .15f, lerp(1.75f, .42f, t));
        s.bar(was, p, .37f, .37f, s.fine ? 12 : 6, M_PLAIN, k & 1 ? tube : tube.scale(1.12f), k == seg), was = p;
    }
}

// Bays where one washes a car oneself: a light roof with a coloured rim on steel posts, walls of glass between the
// places, a room for the machines. x points to where the cars drive in, y to the left.
void washBays(const Site& s, const Notes& q) {
    const float L = q.num("length", 21), D = q.num("depth", 6.4f), H = q.num("height", 3.05f), T = q.num("thick", .52f);
    std::vector<float> Y = q.list("posts");  // bays of unequal width: where their posts stand, from the left
    if (Y.size() < 2) {
        const int bays = std::max(1, int(q.num("bays", 4)));
        Y.clear();
        for (int k = 0; k <= bays; k++) Y.push_back(L / 2 - L / float(bays) * float(k));
    }
    const int n = int(Y.size()) - 1, room = int(q.num("room", -1));
    const bool filled = q.on("filled", false);  // the room takes the whole of its bay
    const Color rim = q.tint("colour", {30, 128, 70}), steel(170, 172, 170), sheet = q.tint("sheet", {236, 230, 212}),
                glass(176, 186, 184), end = q.tint("ends", rim);
    const Mat painted = q.str("teeth", "").empty() ? M_STEEL : M_PLAIN;
    for (float x : {-D / 2, D / 2}) s.box(x, 0, .05f, L / 2 + .15f, H, H + T, painted, rim, true, true);
    for (float y : {-L / 2 - .15f, L / 2 + .15f}) s.box(0, y, D / 2, .05f, H, H + T, M_STEEL, end, true, true);
    s.m.quad(s.P(-D / 2, L / 2, H + T - .12f), s.P(-D / 2, -L / 2, H + T - .12f), s.P(D / 2, -L / 2, H + T - .06f),
             s.P(D / 2, L / 2, H + T - .06f), {0, 1, 0}, M_METAL, sheet, {0, 0}, {L, D});
    s.m.quad(s.P(-D / 2, -L / 2, H + T - .16f), s.P(-D / 2, L / 2, H + T - .16f), s.P(D / 2, L / 2, H + T - .1f),
             s.P(D / 2, -L / 2, H + T - .1f), {0, -1, 0}, M_PLAIN, sheet.scale(1.02f), {0, 0}, {L, D});
    if (s.fine)
        for (float y = -L / 2 + .8f; y < L / 2; y += 1.15f)
            s.box(0, y, D / 2, .025f, H + T - .26f, H + T - .17f, M_STEEL, steel, true, true);
    // two colours in long teeth along the edge of the roof, front and back
    Color low, high;
    if (auto w = words(q.str("teeth", ""), ' '); w.size() == 2 && isColour(w[0], low) && isColour(w[1], high)) {
        const float from = -L / 2 + .75f, to = L / 2 - .75f, wide = q.num("tooth", 2.9f);
        const int c = std::max(1, int(std::lround((to - from) / wide)));
        for (int side : {1, -1}) {
            auto at = [&](float y, float t) { return s.P(float(side) * (D / 2 + .056f), float(-side) * y, H + T * t); };
            const vec3 out = s.D(float(side), 0);
            if (!s.fine) {
                s.m.quad(at(from, .14f), at(to, .14f), at(to, .36f), at(from, .36f), out, M_PLAIN, low, {0, 0}, {1, 1});
                continue;
            }
            for (int k = 0; k < c; k++) {
                const float a = lerp(from, to, float(k) / float(c)), e = lerp(from, to, float(k + 1) / float(c)),
                            m = lerp(a, e, .62f);
                s.m.quad(at(a, .12f), at(m, .12f), at(m, .4f), at(a, .24f), out, M_PLAIN, low, {0, 0}, {1, 1});
                s.m.quad(at(m, .12f), at(e, .12f), at(e, .24f), at(m, .4f), out, M_PLAIN, low, {0, 0}, {1, 1});
                s.m.quad(at(a, .36f), at(lerp(a, e, .5f), .52f), at(lerp(a, e, .55f), .66f), at(a, .42f), out, M_PLAIN,
                         high, {0, 0}, {1, 1});
                s.m.quad(at(lerp(a, e, .5f), .52f), at(lerp(a, e, .97f), .44f), at(lerp(a, e, .97f), .47f),
                         at(lerp(a, e, .55f), .66f), out, M_PLAIN, high, {0, 0}, {1, 1});
            }
        }
    }
    // marks="place height #colour words;...": on the front, place counted to the right for whoever reads it
    if (q.f && (s.fine || readable))
        for (auto& w : words(q.f->get("marks"), ';')) {
            float place = 0, h = 0;
            char tint[32] = "", text[96] = "";
            if (std::sscanf(w.c_str(), " %f %f %31s %95[^\n]", &place, &h, tint, text) < 4) continue;
            Color ink(200, 70, 40);
            isColour(tint, ink);
            Mesh none;
            const float wide = plainLetters(none, text, {0, 0, 0}, {1, 0, 0}, {0, 1, 0}, h, ink);
            plainLetters(s.m, text, s.P(D / 2 + .062f, place - wide / 2, H + (T - h) / 2), s.D(0, 1), {0, 1, 0}, h,
                         ink);
        }
    const bool three = q.num("rows", 2) > 2.5f;
    for (int k = 0; k <= n; k++) {
        const float y = Y[size_t(k)];
        for (float x : {-D / 2 + .25f, 0.f, D / 2 - .25f})
            if (three || x != 0.f)
                s.box(x, y, three ? .085f : .06f, three ? .085f : .06f, -.2f, H + T - .22f, M_ALLOY, steel);
        s.box(0, y, D / 2 - .25f, .05f, H + T - .42f, H + T - .3f, M_STEEL, steel, true, true);
        if (!three) s.box(0, y, D / 2 - .1f, .16f, -.2f, .14f, M_CONCRETE, Color(176, 172, 162));
        if (room >= 0 && (k == room || k == room + 1)) continue;
        for (float z : {.42f, 2.05f})
            s.bar(s.P(-D / 2 + .25f, y, z), s.P(D / 2 - .25f, y, z), .03f, .03f, 5, M_ALLOY, steel);
        s.m.quad(s.P(-D / 2 + .3f, y, .45f), s.P(D / 2 - .3f, y, .45f), s.P(D / 2 - .3f, y, 2.02f),
                 s.P(-D / 2 + .3f, y, 2.02f), s.D(0, 1), M_RAIL, glass.withA(60), {0, 0}, {D, 1.6f});
        s.box(D / 2 - .42f, y + .1f, .12f, .1f, .14f, .95f, M_ALLOY, steel.scale(.9f));  // where the lance hangs
        if (s.fine) {
            s.bar(s.P(D / 2 - .42f, y + .22f, .3f), s.P(D / 2 - .55f, y + .3f, 1.35f), .014f, .01f, 5, M_PLAIN,
                  Color(40, 42, 44));
            vec3 was = s.P(D / 2 - .42f, y + .2f, .8f);
            for (int i = 1; i <= 8; i++) {
                const float t = float(i) / 8;
                const vec3 p = s.P(D / 2 - .42f - 1.5f * t, y + .2f, .8f + (H - .7f) * t * t - .5f * std::sin(t * PI));
                s.bar(was, p, .012f, .012f, 4, M_PLAIN, i & 1 ? Color(44, 104, 176) : Color(40, 96, 166)), was = p;
            }
        }
    }
    if (room >= 0 && room < n && !filled) {  // blocks of pale concrete, two louvred doors
        const float y = Y[size_t(room)] - q.num("room_width", 2.2f) / 2, hw = q.num("room_width", 2.2f) / 2;
        s.box(-.2f, y, D / 2 - .5f, hw, -.2f, 2.45f, M_CONCRETE, Color(190, 188, 180));
        for (float e : {-.5f, .5f})
            s.box(D / 2 - .69f, y + e * hw, .012f, hw * .44f, .1f, 2.1f, M_SLATS, Color(196, 198, 196).withA(20));
    } else if (room >= 0 &&
               room < n) {  // white walls up to the roof; in front the machine that takes the money, under an awning
        const float y0 = Y[size_t(room)], y1 = Y[size_t(room) + 1], y = (y0 + y1) / 2, hw = std::abs(y0 - y1) / 2,
                    f = D / 2 - .34f;
        s.box(-.08f, y, D / 2 - .26f, hw - .04f, -.2f, H + T - .2f, M_PLAIN, Color(238, 238, 233));
        s.box(f + .02f, y + hw * .42f, .03f, .3f, .95f, 1.85f, M_ALLOY, Color(150, 154, 156));
        s.box(f + .045f, y + hw * .42f, .012f, .17f, 1.42f, 1.68f, M_PLAIN, Color(42, 60, 70), false);
        s.box(f + .02f, y - hw * .28f, .04f, .2f, 1.05f, 1.75f, M_PLAIN, Color(226, 104, 42));
        s.box(f + .01f, y - hw * .28f, .012f, .34f, .02f, .98f, M_PLAIN, Color(226, 226, 221));
        Color cloth;
        if (isColour(q.str("awning", ""), cloth)) {
            const float a = D / 2 - .12f, e = D / 2 + 1.1f, top = H - .08f, down = H - 1.2f;
            s.m.quad(s.P(e, y + hw, down), s.P(e, y - hw, down), s.P(a, y - hw, top), s.P(a, y + hw, top),
                     normalize(s.D(1, 0) + vec3(0, 1, 0)), M_CLOTH, cloth, {0, 0}, {hw * 2, 1.6f});
            s.m.quad(s.P(a, y + hw, top), s.P(a, y - hw, top), s.P(e, y - hw, down), s.P(e, y + hw, down),
                     normalize(s.D(-1, 0) - vec3(0, 1, 0)), M_CLOTH, cloth.scale(.8f), {0, 0}, {hw * 2, 1.6f});
            s.box(e, y, .008f, hw, down - .17f, down, M_CLOTH, cloth.scale(1.05f), true, true);
        }
    }
    // what stands on the roof: rows of solar panels ("from to" along y), a boiler with its collector
    for (vec2 p : q.places("panels")) {
        const float up = .34f, z = H + T;
        const float a = std::min(p.x, p.y), e = std::max(p.x, p.y), x = D / 2 - .85f, rise = p.x < p.y ? up : 0,
                    fall = up - rise;
        s.m.quad(s.P(-x, e, z + rise), s.P(-x, a, z + fall), s.P(x, a, z + fall), s.P(x, e, z + rise), {0, 1, 0},
                 M_GLASS, Color(30, 38, 58), {0, 0}, {x * 2, e - a});
        s.m.quad(s.P(x, e, z + rise - .03f), s.P(x, a, z + fall - .03f), s.P(-x, a, z + fall - .03f),
                 s.P(-x, e, z + rise - .03f), {0, -1, 0}, M_PLAIN, Color(206, 208, 206), {0, 0}, {1, 1});
        const float hi = rise > fall ? e : a;
        for (float w : {-x + .1f, 0.f, x - .1f})
            s.bar(s.P(w, hi, z - .1f), s.P(w, hi, z + up), .02f, .02f, 4, M_ALLOY, steel);
    }
    if (q.f && !q.f->get("boiler").empty()) {
        const float y = q.num("boiler", 0), z = H + T;
        s.bar(s.P(-.95f, y, z + 1.45f), s.P(.95f, y, z + 1.45f), .27f, .27f, s.fine ? 16 : 7, M_STEEL,
              Color(228, 229, 226));
        const float g = q.num("boiler_way", -1);  // the side to which the collector slopes
        s.m.quad(s.P(-.95f, y + g * 1.5f, z + .2f), s.P(.95f, y + g * 1.5f, z + .2f), s.P(.95f, y + g * .25f, z + 1.2f),
                 s.P(-.95f, y + g * .25f, z + 1.2f), normalize(s.D(0, g) + vec3(0, 1, 0)), M_GLASS, Color(34, 40, 48),
                 {0, 0}, {1.9f, 1.6f});
        for (float x : {-.9f, .9f}) {
            s.bar(s.P(x, y - g * .2f, z - .1f), s.P(x, y - g * .1f, z + 1.3f), .02f, .02f, 4, M_ALLOY, steel);
            s.bar(s.P(x, y + g * 1.5f, z - .1f), s.P(x, y + g * .1f, z + 1.3f), .02f, .02f, 4, M_ALLOY, steel);
        }
    }
}

// The bar that tells drivers how high the way through is: a post, an arm that reaches out over the lane.
void heightBar(const Site& s, const Notes& q) {
    const float L = q.num("length", 4.5f), H = q.num("height", 2.9f);
    const Color post = q.tint("colour", {150, 154, 158}), arm = q.tint("arm", {196, 60, 48});
    s.box(0, 0, .06f, .06f, -.2f, H, M_STEEL, post);
    s.box(0, -L / 2, .05f, L / 2, H - .14f, H, M_STEEL, post, true, true);
    if (!s.fine) return;
    for (int k = 0; k < int(L / .5f); k += 2)
        s.box(0, -.25f - .5f * float(k), .053f, .25f, H - .11f, H - .03f, M_PLAIN, arm, false);
    for (float y : {-L * .35f, -L * .9f})
        s.bar(s.P(0, y, H - .14f), s.P(0, y, H - .42f), .008f, .008f, 4, M_STEEL, post);
    s.box(0, -L * .62f, .012f, L * .3f, H - .56f, H - .4f, M_STEEL, arm, true, true);
}

// A curved roof of clear corrugated sheets on hoops of steel: high and level at x = 0, it falls to its low edge at x =
// `depth` like a quarter of an ellipse. y runs along it.
void hoopedRoof(const Site& s, const Notes& q) {
    const float L = q.num("length", 11), D = q.num("depth", 4.6f), low = q.num("height", 3.4f),
                rise = q.num("rise", 1.6f);
    const Color sheet = q.tint("colour", {216, 221, 222}), hoop = q.tint("frame", {150, 154, 156});
    const int n = s.fine ? 18 : LIGHT ? 6 : 9, hoops = std::max(2, int(L / q.num("step", .76f) + .5f));
    auto at = [&](float t) {  // t: 0 at the top, 1 at the low edge
        const float a = t * PI / 2;
        return vec2(D * std::sin(a), low + rise * std::cos(a));
    };
    for (int k = 0; k < n; k++) {
        const vec2 a = at(float(k) / float(n)), b = at(float(k + 1) / float(n)), w = normalize(b - a);
        const vec3 N = s.D(-w.y, 0, w.x);
        for (int side = 0; side < 2; side++) {
            const float h = L / 2, o = side ? -.02f : .02f;
            const vec3 A = s.P(a.x, side ? h : -h, a.y + o), B = s.P(a.x, side ? -h : h, a.y + o),
                       E = s.P(b.x, side ? -h : h, b.y + o), F = s.P(b.x, side ? h : -h, b.y + o);
            facing(s, A, B, E, F, side ? -N : N, M_METAL, side ? sheet.scale(.86f) : sheet, {L, length(b - a)});
        }
    }
    for (int i = 0; i <= hoops; i++) {
        const float y = lerp(-L / 2 + .03f, L / 2 - .03f, float(i) / float(hoops));
        for (int k = 0; k < n; k++) {
            const vec2 a = at(float(k) / float(n)), b = at(float(k + 1) / float(n));
            s.bar(s.P(a.x, y, a.y - .05f), s.P(b.x, y, b.y - .05f), .03f, .03f, s.fine ? 6 : 3, M_STEEL, hoop);
        }
    }
}

// The bays of a car wash: vaults of coloured sheets side by side on frames of steel, between them screens of frosted
// glass, at one end a cabinet with a board. x looks to where the cars drive in, y runs along the row.
void washVaults(const Site& s, const Notes& q) {
    const int count = int(q.num("count", 5));
    const float L = q.num("length", 17.8f), D = q.num("depth", 6.4f) / 2, w = L / float(count),
                H = q.num("height", 2.35f), rise = q.num("rise", .8f);
    const Color iron = q.tint("frame", {42, 88, 178}), roof = q.tint("colour", {52, 116, 214}),
                frost(214, 226, 230, 150);
    const int n = s.fine ? 20 : LIGHT ? 6 : 10, ribs = s.fine ? 9 : 4, turns = s.fine ? 8 : 4;
    auto arc = [&](float mid, float t) {
        const float a = lerp(PI, 0.f, t);
        return vec2(mid + std::cos(a) * (w / 2 - .06f), H + std::sin(a) * rise);
    };
    for (int c = 0; c < count; c++) {
        const float mid = -L / 2 + w * (float(c) + .5f);
        for (int k = 0; k < n; k++) {
            const vec2 a = arc(mid, float(k) / float(n)), b = arc(mid, float(k + 1) / float(n)), d = normalize(b - a);
            const vec3 N = s.D(0, -d.y, d.x);
            const float sun = .82f + .3f * std::max(0.f, d.x);  // the sheets let the light through
            facing(s, s.P(D, a.x, a.y), s.P(D, b.x, b.y), s.P(-D, b.x, b.y), s.P(-D, a.x, a.y), N, M_METAL,
                   roof.scale(sun), {length(b - a), D * 2});
            facing(s, s.P(-D, a.x, a.y - .01f), s.P(-D, b.x, b.y - .01f), s.P(D, b.x, b.y - .01f),
                   s.P(D, a.x, a.y - .01f), -N, M_PLAIN, roof.scale(1.15f), {1, 1});
            for (int r = 0; r < ribs; r++) {
                const float x = lerp(-D, D, float(r) / float(ribs - 1));
                s.bar(s.P(x, a.x, a.y + .015f), s.P(x, b.x, b.y + .015f), .025f, .025f, s.fine ? 5 : 3, M_STEEL,
                      r % 4 ? Color(206, 220, 238) : iron);
            }
        }
        if (s.fine)
            s.box(D + .03f, mid, .02f, .34f, H + rise * .62f, H + rise * .62f + .16f, M_PLAIN, Color(214, 176, 44));
    }
    for (int c = 0; c <= count; c++) {
        const float y = -L / 2 + w * float(c);
        for (float x : {-D, D * .1f, D}) s.bar(s.P(x, y, -.2f), s.P(x, y, H), .055f, .055f, turns, M_STEEL, iron);
        s.box(0, y, D, .06f, H - .1f, H + .04f, M_STEEL, iron, true, true);
        for (float z : {.35f, H - .25f}) s.box(-D * .1f, y, D * .88f, .025f, z, z + .05f, M_STEEL, iron, true, true);
        for (int side = 0; side < 2; side++) {  // glass to look through a little, its lower half etched
            const float o = side ? 1.f : -1.f, x0 = side ? D * .78f : -D * .98f, x1 = side ? -D * .98f : D * .78f;
            facing(s, s.P(x0, y + o * .012f, .4f), s.P(x1, y + o * .012f, .4f), s.P(x1, y + o * .012f, H - .25f),
                   s.P(x0, y + o * .012f, H - .25f), s.D(0, o), M_RAIL, frost, {D * 1.7f, H - .65f});
        }
    }
    const float y = q.num("cabinet", L / 2 - w);  // where the coins go in
    s.box(D - .7f, y, .62f, .75f, 0, 2.05f, M_STEEL, Color(56, 128, 176), true);
    if (s.fine || readable) {
        const std::string name = q.str("text", "");
        Mesh none;
        const float h = .2f, wide = plainLetters(none, name, {0, 0, 0}, {1, 0, 0}, {0, 1, 0}, h, roof);
        plainLetters(s.m, name, s.P(D - .07f, -wide / 2 + y, 1.45f), s.D(0, 1), {0, 1, 0}, h, Color(238, 243, 246));
    }
    s.box(D - .07f, y, .004f, .6f, .35f, .95f, M_PLAIN, Color(238, 243, 246));
}

// Pipes of galvanised steel that let the air out of tanks, in a row along y.
void airPipes(const Site& s, const Notes& q) {
    const int n = int(q.num("count", 5));
    const float H = q.num("height", 4.3f), step = q.num("step", .18f);
    const Color c(168, 172, 172);
    for (int k = 0; k < n; k++) {
        const float y = (float(k) - float(n - 1) / 2) * step, h = H * (k + 1 == n ? 1.06f : k & 1 ? .97f : 1.f);
        s.bar(s.P(0, y, -.1f), s.P(0, y, h), .028f, .028f, s.fine ? 8 : 4, M_STEEL, c);
        s.bar(s.P(0, y, h - .02f), s.P(0, y, h + .09f), .045f, .045f, s.fine ? 8 : 4, M_STEEL, c.scale(.9f), true);
        if (!s.fine) continue;
        s.bar(s.P(-.05f, y - .06f, .35f + .06f * float(k)), s.P(.34f, y + .03f, .5f + .06f * float(k)), .03f, .03f, 8,
              M_STEEL, c);
        s.bar(s.P(.34f, y + .03f, -.1f), s.P(.34f, y + .03f, .53f + .06f * float(k)), .03f, .03f, 8, M_STEEL, c);
    }
}

// The frame that is left of a large board for posters: posts and a border of pipe, brown with rust. y runs along it.
void bareFrame(const Site& s, const Notes& q) {
    const float L = q.num("length", 8) / 2, low = q.num("foot", 2.2f), H = q.num("height", 5.4f);
    const Color rust = q.tint("colour", {132, 78, 58}), pipe = q.tint("frame", {134, 126, 112});
    const int n = s.fine ? 8 : 4, posts = int(q.num("posts", 3));
    for (int k = 0; k < posts; k++) {
        const float y = lerp(-L * .86f, L * .86f, float(k) / float(std::max(1, posts - 1)));
        s.box(0, y, .05f, .05f, -.2f, H - .05f, M_STEEL, rust.scale(k & 1 ? .92f : 1.05f), true);
    }
    for (float z : {low, H}) s.bar(s.P(.09f, -L, z), s.P(.09f, L, z), .045f, .045f, n, M_STEEL, pipe, true);
    for (float y : {-L, L}) s.bar(s.P(.09f, y, low), s.P(.09f, y, H), .045f, .045f, n, M_STEEL, pipe);
}

// Boards one above the other between two square posts of white steel, with names of places to stay or to eat and an
// arrow. text="z height #board #ink words;..."
void postBoards(const Site& s, const Notes& q) {
    const float w = q.num("width", 1.5f) / 2, H = q.num("height", 5.6f);
    const Color post = q.tint("colour", {212, 212, 206});
    for (float y : {-w + .14f, w - .14f}) s.box(0, y, .07f, .09f, -.2f, H, M_STEEL, post, true);
    for (auto& t : words(q.str("text", ""), ';')) {
        float z = 0, h = .4f;
        char board[16] = "", ink[16] = "", text[96] = "";
        if (std::sscanf(t.c_str(), " %f %f %15s %15s %95[^\n]", &z, &h, board, ink, text) < 4) continue;
        Color b(236, 234, 226), i(140, 70, 60);
        isColour(board, b), isColour(ink, i);
        s.box(.085f, 0, .014f, w, z, z + h, M_STEEL, b, true, true);
        if (!s.fine && !readable) continue;
        const float x = .102f, a = h * .36f;
        s.box(x, -w + .2f, .002f, .03f, z + h * .2f, z + h * .62f, M_PLAIN, i);  // the arrow
        facing(s, s.P(x + .002f, -w + .2f - a * .5f, z + h * .56f), s.P(x + .002f, -w + .2f + a * .5f, z + h * .56f),
               s.P(x + .002f, -w + .203f, z + h * .84f), s.P(x + .002f, -w + .197f, z + h * .84f), s.D(1, 0), M_PLAIN,
               i, {1, 1});
        Mesh none;
        const float wide = plainLetters(none, text, {0, 0, 0}, {1, 0, 0}, {0, 1, 0}, h * .42f, i),
                    fit = std::min(1.f, (2 * w - .55f) / std::max(wide, .01f));
        plainLetters(s.m, text, s.P(x, -w + .42f, z + h * .3f), s.D(0, 1), {0, 1, 0}, h * .42f * fit, i);
    }
}

// A hydrant: a red column with a white head, the outlets for the hoses at its sides.
void hydrant(const Site& s, const Notes& q) {
    const Color red = q.tint("colour", {186, 34, 34}), white(232, 232, 226);
    const int n = s.fine ? 20 : 8;
    s.turned(0, 0, {{.17f, -.1f}, {.17f, .05f}, {.1f, .06f}, {.1f, .52f}, {.15f, .54f}, {.15f, .74f}}, n, M_PLAIN, red);
    s.turned(0, 0, {{.15f, .74f}, {.15f, .92f}, {.13f, .97f}, {.05f, .99f}, {0, .99f}}, n, M_PLAIN, white);
    for (int side : {-1, 1})
        s.bar(s.P(float(side) * .1f, 0, .64f), s.P(float(side) * .24f, 0, .64f), .055f, .055f, s.fine ? 12 : 6, M_PLAIN,
              red);
    s.bar(s.P(0, .1f, .62f), s.P(0, .25f, .62f), .065f, .065f, s.fine ? 12 : 6, M_PLAIN, red);
}

// The foot of a tall palm: a stem with the rings of old leaves, as far as the crown of the palm above it begins.
void palmTrunk(const Site& s, const Notes& q) {
    const float h = q.num("height", 2), r = q.num("width", .36f) / 2;
    std::vector<vec2> line{{r * 1.35f, -.3f}, {r * 1.2f, .15f}};
    for (float z = .35f; z < h; z += s.fine ? .22f : .9f) {
        line.push_back({r * 1.06f, z});
        if (s.fine) line.push_back({r * .97f, z + .05f});
    }
    line.push_back({r, h});
    s.turned(0, 0, line, s.fine ? 10 : 5, M_BARK, q.tint("colour", {146, 126, 104}));
}

// The round mirror at a blind corner: the sky in its bulging face, a pale rim, on a slender post.
void roadMirror(const Site& s, const Notes& q) {
    const float z = q.num("height", 2.5f), r = q.num("width", .6f) / 2;
    const Color grey(174, 178, 178), sky(150, 178, 204), rim(214, 214, 208);
    s.bar(s.P(0, 0, -.2f), s.P(0, 0, z + .1f), .03f, .03f, s.fine ? 10 : 5, M_STEEL, grey);
    const int n = s.fine ? 20 : 8;
    auto on = [&](float a, float d, float out) { return s.P(out, std::cos(a) * d, z + std::sin(a) * d); };
    const vec3 N = s.D(1, 0);
    for (int i = 0; i < n; i++) {
        const float a = 2 * PI * float(i) / float(n), b = 2 * PI * float(i + 1) / float(n);
        s.m.quad(on(a, 0, .12f), on(a, r * .88f, .07f), on(b, r * .88f, .07f), on(b, 0, .12f), N, M_PLAIN, sky, {0, 0},
                 {1, 1});
        s.m.quad(on(a, r * .88f, .07f), on(a, r, .06f), on(b, r, .06f), on(b, r * .88f, .07f), N, M_PLAIN, rim, {0, 0},
                 {1, 1});
        s.m.quad(on(b, 0, .04f), on(b, r, .06f), on(a, r, .06f), on(a, 0, .04f), N * -1.f, M_PLAIN, grey, {0, 0},
                 {1, 1});
    }
}

// A tall round tank of white plastic with a domed top and a pipe up its side.
void whiteTank(const Site& s, const Notes& q) {
    const float r = q.num("width", 3.4f) / 2, h = q.num("height", 6.4f);
    const Color c = q.tint("colour", {226, 226, 218});
    s.turned(0, 0,
             {{r + .06f, -.2f},
              {r + .06f, .12f},
              {r, .13f},
              {r, h - .45f},
              {r + .04f, h - .44f},
              {r + .04f, h - .36f},
              {r * .92f, h - .22f},
              {r * .6f, h - .05f},
              {0, h}},
             s.fine ? 32 : 12, M_PLAIN, c);
    s.bar(s.P(r + .1f, 0, 0), s.P(r + .1f, 0, h + .35f), .045f, .045f, s.fine ? 8 : 4, M_STEEL,
          q.tint("pipe", {168, 60, 52}));
    s.bar(s.P(r + .1f, 0, h + .35f), s.P(0, 0, h + .1f), .045f, .045f, s.fine ? 8 : 4, M_STEEL,
          q.tint("pipe", {168, 60, 52}));
}

// New Zealand flax: a clump of long leaves like swords, green with yellow edges, that rise from the ground and bend
// over.
void flax(const Site& s, const Notes& q) {
    const float R = q.num("size", 1);
    const Color leaf = q.tint("colour", {116, 132, 62}), edge = q.tint("edge", {206, 200, 112});
    Rng g(mix64(uint64_t(int64_t(s.c.x * 50)) << 20 ^ uint64_t(int64_t(s.c.y * 50))));
    const int n = s.fine ? 90 : 26;
    for (int k = 0; k < n; k++) {
        const float t = std::sqrt((float(k) + .5f) / float(n)), turn = float(k) * 2.4f + g.range(-.3f, .3f),
                    l = R * lerp(1.75f, 1.25f, t) * g.range(.82f, 1.1f),
                    lean = lerp(.1f, 1.02f, t) + g.range(-.1f, .1f), wd = (s.fine ? .03f : .055f) * g.range(.8f, 1.2f);
        const vec2 out(std::cos(turn), std::sin(turn)), side(-out.y, out.x), root = out * (.16f * R * t);
        const Color c = mix(leaf, leaf.scale(.72f), g.f());
        const int seg = s.fine ? 4 : 2;
        vec2 at = root;
        float up = 0, a = lean * .55f;
        for (int i = 0; i < seg; i++) {
            const float step = l / float(seg), w0 = wd * (1 - .1f * float(i)),
                        w1 = i + 1 == seg ? wd * .06f : wd * (1 - .1f * float(i + 1));
            const vec2 to = at + out * (std::sin(a) * step);
            const float higher = up + std::cos(a) * step;
            const vec3 A = s.P(at.x, at.y, up), B = s.P(to.x, to.y, higher), S = s.D(side.x, side.y),
                       N = normalize(cross(S, B - A));
            const vec3 no = N.y < 0 ? -N : N;
            s.m.quad(A - S * w0, A + S * w0, B + S * w1, B - S * w1, no, M_PLAIN, c, {0, 0}, {1, 1});
            if (s.fine && k % 2 == 0)
                for (float e : {-1.f, 1.f})
                    s.m.quad(A + S * (e * w0) + no * .002f, A + S * (e * w0 * .62f) + no * .002f,
                             B + S * (e * w1 * .62f) + no * .002f, B + S * (e * w1) + no * .002f, no, M_PLAIN, edge,
                             {0, 0}, {1, 1});
            at = to, up = higher, a += lean * (.22f + .5f * t) * 4.f / float(seg) * .6f;
        }
    }
}

// A stout post in rings of black and yellow, or with one `ring` of its own colour below the top.
void stripedBollard(const Site& s, const Notes& q) {
    const float H = q.num("height", .92f), r = q.num("width", .2f) / 2;
    const int n = s.fine ? 14 : 6, rings = s.fine ? 7 : 3;
    Color mark;
    if (isColour(q.str("ring", ""), mark)) {
        const Color body = q.tint("colour", {44, 46, 48});
        s.bar(s.P(0, 0, -.1f), s.P(0, 0, H), r, r, n, M_PLAIN, body, true);
        s.bar(s.P(0, 0, H - .16f), s.P(0, 0, H - .1f), r + .003f, r + .003f, n, M_PLAIN, mark);
        if (s.fine) s.bar(s.P(0, 0, H - .1f), s.P(0, 0, H - .07f), r + .003f, r + .003f, n, M_PLAIN, {226, 228, 224});
        return;
    }
    for (int k = 0; k < rings; k++) {
        const float a = H * float(k) / float(rings), b = H * float(k + 1) / float(rings);
        s.bar(s.P(0, 0, k ? a : -.1f), s.P(0, 0, b), r, r, n, M_PLAIN, k & 1 ? YELLOW : TAR, k + 1 == rings);
    }
}

}  // namespace

bool carparkThing(const Site& s, const std::string& model, const GeoFeature* f) {
    const Notes q{f};
    if (model == "sail row") SailRow(s, q).draw();
    else if (model == "trolleys") trolleys(s, q);
    else if (model == "wheel stops") wheelStops(s, q);
    else if (model == "fuel roof") fuelRoof(s, q);
    else if (model == "solar roof") solarRoof(s, q);
    else if (model == "glass wall") glassWall(s, q);
    else if (model == "height bar") heightBar(s, q);
    else if (model == "fuel pump") fuelPump(s, q);
    else if (model == "tall board") tallBoard(s, q);
    else if (model == "striped bollard") stripedBollard(s, q);
    else if (model == "pergola") pergola(s, q);
    else if (model == "flax") flax(s, q);
    else if (model == "white tank") whiteTank(s, q);
    else if (model == "hydrant") hydrant(s, q);
    else if (model == "road mirror") roadMirror(s, q);
    else if (model == "palm trunk") palmTrunk(s, q);
    else if (model == "play house") playHouse(s, q);
    else if (model == "wash bays") washBays(s, q);
    else if (model == "wash vaults") washVaults(s, q);
    else if (model == "hooped roof") hoopedRoof(s, q);
    else if (model == "air pipes") airPipes(s, q);
    else if (model == "bare frame") bareFrame(s, q);
    else if (model == "post boards") postBoards(s, q);
    else return false;
    return true;
}

}  // namespace vv
