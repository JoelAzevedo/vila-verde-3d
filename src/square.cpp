// Praca do Municipio: the raised paved ground between library, town hall and avenue with its beds, walls, lamps and
// sculptures. Positions come from data/traced.geojson (kinds "planting", "inlay" and "lowwall"): they were found by
// crossing lines of sight from six places on the avenue (June 2026), the beds on the aerial photo of 2025.
#include "carve.h"
#include "facade.h"
#include "figures.h"
#include "front.h"
#include "models.h"
#include "text.h"

namespace vv {

static const vec2 EAST(.95486f, -.29705f), SOUTH(-.29705f, -.95486f);  // the grid of the square
static vec2 at(float u, float v) { return EAST * v - SOUTH * u; }      // u northwards along the avenue, v to the east
static const vec2 KERB = at(-40, 18.5f);  // on the western kerb of the avenue, a straight line along SOUTH
static const float LIFT = .13f;           // the slabs lie as high as a kerb
// the edge towards the lower streets in the west, held by a wall
// The way down to the car park under the square lies below its western corner. One wall of concrete holds the slabs
// above the way in, carries a shelter and goes along the stairs beside it: u runs along it from the corner, `out` away
// from it.
static const Wall DOWN({-42.8f, -17}, {-27.44f, -21.49f});
static const float MOUTH = 7.7f, LANDING = 14.95f, STAIRS = 1.35f, PARAPET = 1.6f;
static const Ring WEST = {{-31, 7.5f},     {-35.1f, 5.2f},   {-36, 0},
                          {-38.5f, -8},    {-39.75f, -11},   {-42, -15.5f},
                          DOWN.a,          DOWN.at(LANDING), DOWN.at(LANDING, PARAPET),
                          {-28.1f, -23},   {-32.5f, -36.1f}, {-35.5f, -43.5f},
                          {-37.2f, -48.4f}};
// where the slabs meet the setts of the square in the north, on one level
static const Ring NORTH = {{-28.2f, 12.7f}, {-20.7f, 12},   {-19.2f, 15.5f},
                           {-9.8f, 12.6f},  {-8.6f, 15.2f}, {15.6f, 7.9f}};
const std::vector<vec2>& squareLamps() {
    static const std::vector<vec2> P = {at(-17.4f, 17.9f),  at(-38.4f, 18.23f), at(-58.5f, 18.23f),
                                        at(-77.6f, 18.26f), at(-98.4f, 18.21f), at(-109.85f, 16)};
    return P;
}

static vec3 onUnit(Rng& g) {
    const float z = g.range(-1, 1), a = g.f() * 2 * PI, q = std::sqrt(1 - z * z);
    return {q * std::cos(a), z, q * std::sin(a)};
}
static float along(const Ring& r, vec2 p) {  // distance to an open line
    float d = 1e9f;
    for (size_t i = 0; i + 1 < r.size(); i++) d = std::min(d, distToSegment(p, r[i], r[i + 1]));
    return d;
}

// ---------------------------------------------------------------- the ground
// The slabs lie on a surface that rises and falls by a hand's breadth. It comes from the laser survey, evened out over
// some metres, and goes on beyond the edge as it lies there.
static const vec2 SLAB(-14, -46);  // the middle of the grid that holds it
static const int SLABS_N = 25;     // points on each side of the middle one
static const float SLAB_CELL = 4;
float World::platform(vec2 p) const {
    const float x = clampv((p.x - SLAB.x) / SLAB_CELL + SLABS_N, 0.f, 2 * SLABS_N - .001f),
                y = clampv((p.y - SLAB.y) / SLAB_CELL + SLABS_N, 0.f, 2 * SLABS_N - .001f);
    const int i = int(x), j = int(y), n = 2 * SLABS_N + 1;
    const float *q = &slab[size_t(j * n + i)], u = x - float(i), v = y - float(j);
    return lerp(lerp(q[0], q[1], u), lerp(q[n], q[n + 1], u), v) - LIFT;
}
float World::floorAt(vec2 p) const {
    if (!slab.empty() && length(p - vec2(-14, -46)) < 78 && inside(plaza, p)) return platform(p) + LIFT;
    if (const Terrain::Deck* d = ter.deckAt(p)) return d->at(p) + .03f;
    return ter.at(p);
}
std::vector<float> World::ceilings(vec2 lo, float side, int n) const {
    constexpr float MORE = .25f;
    std::vector<float> out(size_t(n) * size_t(n), -1e9f);
    auto raise = [&](vec2 a, vec2 b, float z) {
        const int i0 = std::max(0, int(std::floor((a.x - MORE - lo.x) / side))),
                  i1 = std::min(n - 1, int(std::floor((b.x + MORE - lo.x) / side))),
                  j0 = std::max(0, int(std::floor((a.y - MORE - lo.y) / side))),
                  j1 = std::min(n - 1, int(std::floor((b.y + MORE - lo.y) / side)));
        for (int j = j0; j <= j1; j++)
            for (int i = i0; i <= i1; i++) {
                float& o = out[size_t(j) * size_t(n) + size_t(i)];
                o = std::max(o, z);
            }
    };
    // the ground between the points of a grid lies no higher than they do
    const vec2 cell(Terrain::CELL, Terrain::CELL), hi = lo + vec2(side, side) * float(n);
    const Terrain::Box box = Terrain::box(lo - cell * 2, hi + cell * 2);
    for (int j = box.j0; j <= box.j1; j++)
        for (int i = box.i0; i <= box.i1; i++) raise(ter.pos(i, j) - cell, ter.pos(i, j) + cell, ter.H(i, j));
    for (auto& d : ter.decks) {
        const vec2 r(d.rad, d.rad);
        if (d.c.x + r.x < lo.x - 1 || d.c.x - r.x > hi.x + 1 || d.c.y + r.y < lo.y - 1 || d.c.y - r.y > hi.y + 1)
            continue;
        raise(d.c - r, d.c + r, d.z + length(d.tilt) * d.rad + .03f);
    }
    const float reach = float(SLABS_N) * SLAB_CELL;
    if (!slab.empty() && lo.x < SLAB.x + reach && hi.x > SLAB.x - reach && lo.y < SLAB.y + reach &&
        hi.y > SLAB.y - reach)
        for (int j = -SLABS_N; j <= SLABS_N; j++)
            for (int i = -SLABS_N; i <= SLABS_N; i++) {
                const vec2 p = SLAB + vec2(float(i), float(j)) * SLAB_CELL, r(SLAB_CELL, SLAB_CELL);
                raise(p - r, p + r, platform(p) + LIFT);
            }
    return out;
}
// Pavements that are held by walls above the street, and stairwells let into the ground ("terrace" and "pit" in
// data/traced.geojson). `level` is their height above the sea.
// A slope let into the ground beside a street: the grid is too wide to follow its wall. The street keeps its height
// right up to it, the ground on the other sides stays as it is.
void World::keepBeside(const Terrain::Deck& k) {
    std::vector<std::pair<float*, float>> now;
    const vec2 reach(k.rad + 2.6f, k.rad + 2.6f);
    ter.each(k.c - reach, k.c + reach, [&](vec2 p, float& h) {
        const bool in = inside(k.r, p);
        float best = in ? 9.f : 2.6f;
        vec2 foot, n;
        for (size_t i = 0; i < k.r.size(); i++) {
            float t;
            const vec2 a = k.r[i], b = k.r[(i + 1) % k.r.size()];
            const float d = distToSegment(p, a, b, &t);
            if (d < best) best = d, foot = mix(a, b, t), n = perpR(normalize(b - a));
        }
        if (n.x == 0 && n.y == 0) return;
        const vec2 out = foot + n * 2.3f;
        if (inside(plaza, out)) return;
        if (const float z = ter.at(out); z > k.at(foot) + .3f) now.push_back({&h, z});
        else if (in || best < .6f) now.push_back({&h, k.at(p) + .03f});  // where it begins, the two meet
    });
    for (auto& [h, z] : now) *h = z;
}
void World::raiseDrawn() {
    for (const char* kind : {"pit", "terrace"})  // a stairwell may be inside a terrace, so it comes first
        for (auto& d : drawn) {
            if (d.kind != kind || d.r.size() < 3) continue;
            Terrain::Deck k{d.r, d.c, .1f, d.f->num("level", ter.at(d.c)), d.kind == "pit", true};
            if (vec2 t; std::sscanf(d.f->get("tilt").c_str(), "%f %f", &t.x, &t.y) == 2)
                k.tilt = t * .01f, k.walls = k.pit;
            k.kerb = d.f->num("kerb", k.kerb);
            if (const std::string look = d.f->get("look"); !look.empty() && !k.pit) {
                const Face f = faceOf(look);
                k.mat = f.mat, k.colour = f.c;
            }
            makeCCW(k.r);
            for (vec2 p : k.r) k.rad = std::max(k.rad, length(p - k.c) + .1f);
            ter.decks.push_back(k);
            if (k.pit) {
                if (k.walls) keepBeside(k);
                continue;
            }
            ter.each(k.c - vec2(k.rad, k.rad), k.c + vec2(k.rad, k.rad), [&](vec2 p, float& h) {
                if (length(p - k.c) < k.rad && inside(k.r, p)) h = std::min(h, k.at(p) - .03f);
            });
            standFree(k.r, 2.6f);
        }
}
void World::raisePlaza() {
    plaza = {{23.9f, 5},        {10.1f, -40},      {-10.3f, -102},   {-12.4f, -106.5f}, {-19, -104.8f},
             {-22.2f, -103.8f}, {-21.3f, -100.7f}, {-49.6f, -92.1f}, {-53.7f, -84.7f},  {-47.7f, -64.8f},
             {-46.9f, -62.1f},  {-41.8f, -63.7f},  {-37.3f, -48.6f}};
    for (size_t i = WEST.size(); i-- > 0;) plaza.push_back(WEST[i]);
    plaza.insert(plaza.end(), NORTH.begin(), NORTH.end());
    makeCCW(plaza);
    // what the survey saw of beds, stairs and people on the square does not count
    std::vector<vec3> seen;
    for (float y = -112; y < 20; y += 2)
        for (float x = -56; x < 28; x += 2)
            if (const vec2 p(x, y); inside(plaza, p) && distToRing(plaza, p) > 1 && along(WEST, p) > 3)
                if (const float z = bare(p); z > 80.2f && z < 81.7f) seen.push_back({x, y, z});
    slab.clear();
    if (seen.empty()) return;
    for (int turn = 0; turn < 3; turn++) {
        std::vector<float> now;
        for (int j = -SLABS_N; j <= SLABS_N; j++)
            for (int i = -SLABS_N; i <= SLABS_N; i++) {
                const vec2 p = SLAB + vec2(float(i), float(j)) * SLAB_CELL;
                double sum = 0, all = 1e-30;
                for (vec3 q : seen) {
                    const vec2 o = vec2(q.x, q.y) - p;
                    double w = std::exp(-double(dot(o, o)) / 40) + 1e-4 * std::exp(-double(dot(o, o)) / 900) + 1e-12;
                    if (turn && std::fabs(platform({q.x, q.y}) + LIFT - q.z) > (turn > 1 ? .08f : .16f)) w *= 1e-3;
                    sum += w * double(q.z), all += w;
                }
                now.push_back(float(sum / all));
            }
        slab = now;
    }
    ter.each(vec2(-109, -141), vec2(81, 49), [&](vec2 p, float& h) {
        if (length(p - vec2(-14, -46)) > 95) return;
        const float d = distToRing(plaza, p), w = along(WEST, p), n = along(NORTH, p),
                    z = platform(p) + (LIFT - .02f) * (1 - smoothst(3.6f, 9, n));
        if (inside(plaza, p)) h = w < 7.2f ? std::min(h, z - .1f) : z;
        else if (d < 2.6f && w > d + .5f) h = lerp(z, h, smoothst(0, 2.6f, d));
        // what the survey saw of the stairs beside the way down is drawn step by step
        const float u = dot(p - DOWN.a, DOWN.d), out = dot(p - DOWN.a, DOWN.n);
        if (u > 3 && u < 17.5f && out > -4 && out < 2.8f) h = std::min(h, 77.6f - .3f * std::max(0.f, u - MOUTH));
    });
    // the garden beside the way down is level right up to the wall of the square
    Ring strip(WEST.end() - 4, WEST.end());
    for (size_t i = 4; i-- > 0;) strip.push_back(strip[i] + vec2(8, -2.4f));
    makeCCW(strip);
    standFree(strip, 2.8f);
}
// The ground as it would be if the square went on beyond its edge: what lies on it is draped over this.
Terrain World::deck() const {
    Terrain t = ter;
    t.decks.erase(std::remove_if(t.decks.begin(), t.decks.end(), [](const Terrain::Deck& d) { return d.walls; }),
                  t.decks.end());
    t.each(vec2(-109, -141), vec2(81, 49), [&](vec2 p, float& h) {
        if (length(p - vec2(-14, -46)) > 95 || (!inside(plaza, p) && distToRing(plaza, p) > 7.5f)) return;
        h = platform(p);
        int8_t* n = &t.nrm[size_t(&h - t.h.data()) * 3];
        n[0] = 0, n[1] = 127, n[2] = 0;
    });
    return t;
}
void World::layDeck(const Terrain& t, const Paths& p, std::vector<Mesh>& out, Mat m, Color c, float lift) const {
    perChunk(intersect(p, circle), [&](int k, const Polys& v) {
        for (auto& q : v) t.drape(q, out[size_t(k)], m, c, lift);
    });
}
void World::pavePlaza(const Paths& ground) {
    const Terrain t = deck();
    layDeck(t, ground, cSurf, M_GRANITE, SLABS, LIFT);
    struct Look {
        Mat m;
        Color c;
        float lift;
    };
    static const std::map<std::string, Look> LOOK = {
        {"dark", {M_SETT, Color(118, 122, 122), .012f}},      {"ochre", {M_SETT, Color(196, 172, 128), .014f}},
        {"white", {M_CONCRETE, Color(252, 251, 247), .012f}}, {"slot", {M_PLAIN, Color(84, 86, 88), .008f}},
        {"soil", {M_SOIL, Color(176, 146, 118), .02f}},       {"buff", {M_GRAVEL, Color(238, 204, 180), .03f}},
        {"brick", {M_PAVER, Color(236, 168, 138), .022f}},    {"grate", {M_PLAIN, Color(92, 94, 96), .008f}},
        {"cubes", {M_CUBES, Color(184, 180, 175), .006f}}};
    const Paths all = unite(ground, intersect(intersect(pWalk, {toPath(plaza)}), circle));  // with its outer pavements
    for (auto& d : drawn) {
        if (d.kind != "inlay") continue;
        auto l = LOOK.find(d.f->get("look"));
        if (l == LOOK.end()) continue;
        const Paths p =
            d.f->shape == GeoFeature::Area ? Paths{toPath(d.r)} : ribbon({d.r}, d.f->num("width", .5f) / 2, false);
        layDeck(t, intersect(p, all), cOver, l->second.m, l->second.c, LIFT + l->second.lift);
    }
    // bars over the shafts of the car park and over the gutters
    for (auto& d : drawn) {
        if (d.kind != "inlay" || LIGHT || !(d.f->is("look", "grate") || d.f->is("look", "slot"))) continue;
        const bool gutter = d.f->is("look", "slot");
        const Color bar(178, 180, 178), rim(150, 152, 150);
        vec2 o, x, y;  // from one corner, bars run along x and follow each other along y
        if (gutter) {
            const vec2 a = d.r[0], b = d.r[1];
            y = b - a, x = perpL(normalize(y)) * d.f->num("width", .2f), o = a - x * .5f;
        } else o = d.r[0], x = d.r[1] - d.r[0], y = d.r[3] - d.r[0];
        const float X = length(x), Y = length(y);
        const vec2 ex = x / X, ey = y / Y;
        auto on = [&](vec2 p, float up) { return toWorld(p, t.at(p) + LIFT + up); };
        auto strip = [&](vec2 p, vec2 a, vec2 b, float up, Color c) {
            if (ex.x * ey.y - ex.y * ey.x < 0) std::swap(a, b);
            cOver[size_t(chunkOf(p + (a + b) * .5f))].quad(on(p, up), on(p + a, up), on(p + a + b, up), on(p + b, up),
                                                           {0, 1, 0}, M_PLAIN, c, {0, 0}, {1, 1});
        };
        for (float s = 0; s < Y; s += gutter ? .05f : .045f) strip(o + ey * s, x, ey * .018f, .016f, bar);
        const float cell = gutter ? 1.f : .7f;
        for (float s = 0; s < Y + .01f; s += gutter ? cell : 1.f)
            strip(o + ey * std::min(s, Y - .04f), x, ey * .04f, .018f, rim);
        for (float s = 0; s < X + .01f; s += gutter ? X - .03f : cell)
            strip(o + ex * std::min(s, X - .03f), y, ex * .03f, .0185f, rim);
    }
}

// ---------------------------------------------------------------- plants
struct Plant {
    Color box;    // the clipped mass
    int leaf;     // tint of its leaves, see the leaf shader
    float loose;  // how far twigs stand out
    int bloom = -1;
    float share = .34f;  // of its twigs that carry flowers
};
static const Plant& plantOf(const std::string& n) {
    static const std::map<std::string, Plant> P = {{"green", {Color(128, 160, 98), 15, .05f}},
                                                   {"lime", {Color(176, 184, 92), 14, .06f}},
                                                   {"gold", {Color(214, 206, 92), 1, .06f}},
                                                   {"brown", {Color(158, 128, 88), 10, .06f}},
                                                   {"red", {Color(150, 74, 66), 0, .06f}},
                                                   {"burgundy", {Color(112, 56, 54), 9, .06f}},
                                                   {"photinia", {Color(130, 72, 66), 0, .1f}},
                                                   {"orange", {Color(188, 128, 78), 2, .08f}},
                                                   {"sage", {Color(150, 164, 134), 3, .12f}},
                                                   {"juniper", {Color(92, 122, 88), SCALES | 3, .16f}},
                                                   {"yellow", {Color(182, 176, 78), 1, .1f, 4}},
                                                   {"poppy", {Color(106, 132, 76), 15, .12f, 5}},
                                                   {"marigold", {Color(110, 136, 76), 15, .06f, 5, .2f}},
                                                   {"purple", {Color(106, 132, 76), 15, .06f, 11, .3f}},
                                                   {"lavender", {Color(140, 154, 126), 3, .1f, 11, .22f}},
                                                   {"scarlet", {Color(112, 130, 72), 15, .12f, 7, .3f}},
                                                   {"white", {Color(120, 146, 96), 15, .06f, 12, .42f}},
                                                   {"red flowers", {Color(110, 110, 70), 15, .06f, 7, .4f}},
                                                   {"pink", {Color(118, 138, 88), 15, .06f, 13, .36f}},
                                                   {"mixed flowers", {Color(116, 122, 74), 15, .06f, 5, .3f}}};
    auto i = P.find(n);
    return i == P.end() ? P.at("green") : i->second;
}
// `face`: the side it shows, for one that lies on a bush like a scale; others stick out as they like
void twig(Mesh& m, Rng& g, vec3 p, vec3 out, float size, int tint, float open, vec3 face) {
    const bool lies = dot(face, face) > 0;
    const vec3 a = normalize(out * .8f + onUnit(g) * (lies ? .3f : .75f)),
               x = normalize(cross(a, lies ? face + onUnit(g) * .35f : onUnit(g))) * (size * .5f);
    const vec3 n = normalize((lies ? face : out) + vec3(0, .5f, 0));
    const Color c(int(g.range(170, 255) * open), int(g.range(90, 165)), (tint & 15) * 16,
                  tint & SCALES ? LF_CYPRESS : LF_SHRUB);
    const uint32_t k = m.vert(p - x, n, M_LEAF, 0, 0, c);
    m.vert(p + x, n, M_LEAF, 1, 0, c);
    m.vert(p + x + a * size, n, M_LEAF, 1, 1, c);
    m.vert(p - x + a * size, n, M_LEAF, 0, 1, c);
    m.tri(k, k + 1, k + 2);
    m.tri(k, k + 2, k + 3);
}
// A clipped hedge from a to b, standing on z(p).
template <class Z>
static void hedge(Mesh& m, Rng& g, vec2 a, vec2 b, float half, float h, const Plant& t, Z z, float twigs = 130) {
    if (LIGHT) twigs *= .07f;
    const float L = length(b - a);
    const vec2 d = normalize(b - a), n = perpL(d);
    const int K = std::max(1, int(std::ceil(L / 2.5f)));
    const float r = std::min(.09f, h * .25f);  // rounded shoulders
    for (int k = 0; k < K; k++) {
        const vec2 p = a + d * (L * float(k) / float(K)), q = a + d * (L * float(k + 1) / float(K));
        const float zp = z(p), zq = z(q), l = length(q - p), u = L * float(k) / float(K);
        for (int s = -1; s <= 1; s += 2) {
            const vec2 o = n * (half * float(s)), i = n * ((half - r) * float(s));
            const vec2 e = s > 0 ? q : p, f = s > 0 ? p : q;
            const float ze = s > 0 ? zq : zp, zf = s > 0 ? zp : zq;
            const vec3 N(n.x * float(s), 0, -n.y * float(s));
            m.quad(toWorld(e + o, ze - .2f), toWorld(f + o, zf - .2f), toWorld(f + o, zf + h - r),
                   toWorld(e + o, ze + h - r), N, M_HEDGE, t.box, {u, 0}, {u + l, h});
            m.quad(toWorld(e + o, ze + h - r), toWorld(f + o, zf + h - r), toWorld(f + i, zf + h),
                   toWorld(e + i, ze + h), normalize(N + vec3(0, 1, 0)), M_HEDGE, t.box, {u, h}, {u + l, h + r});
        }
        const vec2 i = n * (half - r);
        m.quad(toWorld(p - i, zp + h), toWorld(q - i, zq + h), toWorld(q + i, zq + h), toWorld(p + i, zp + h),
               {0, 1, 0}, M_HEDGE, t.box, {u, 0}, {u + l, 2 * half});
    }
    for (int e = 0; e < 2; e++) {
        const vec2 p = e ? b : a, x = e ? d : -d, w = perpL(x) * half;
        m.quad(toWorld(p - w, z(p) - .2f), toWorld(p + w, z(p) - .2f), toWorld(p + w, z(p) + h - r * .5f),
               toWorld(p - w, z(p) + h - r * .5f), {x.x, 0, -x.y}, M_HEDGE, t.box, {0, 0}, {2 * half, h});
    }
    const float ends = 4 * half * h, area = L * 2 * half + 2 * L * h + ends,
                fine = (LIGHT ? 1.6f : std::min(1.f, 7.6f / std::sqrt(std::max(1.f, twigs))));
    for (int k = int(area * twigs); k > 0; k--) {  // the more twigs, the smaller they are
        const float u = g.f() * L, pick = g.f() * area;
        vec2 p = a + d * u;
        vec3 out(0, 1, 0);
        float up = h - .04f;
        if (pick < L * 2 * half) p += n * (g.range(-.96f, .96f) * half);
        else if (pick > area - ends) {
            const float s = g.f() < .5f ? -1.f : 1.f;
            p = (s < 0 ? a : b) - d * (s * .03f) + n * (g.range(-.96f, .96f) * half);
            out = vec3(d.x * s, .25f, -d.y * s);
            up = g.f() * h;
        } else {
            const float s = g.f() < .5f ? -1.f : 1.f;
            p += n * (s * (half - .03f));
            out = vec3(n.x * s, .25f, -n.y * s);
            up = g.f() * h;
        }
        const bool bloom = t.bloom >= 0 && out.y > .5f && g.f() < t.share;
        twig(m, g, toWorld(p, z(p) + up), normalize(out), (g.range(.12f, .17f) + t.loose) * fine,
             bloom ? t.bloom : t.leaf, .6f + .4f * clampv(up / h, 0.f, 1.f));
    }
}
void clippedHedge(Mesh& m, Rng& g, vec2 a, vec2 b, float half, float h, const std::string& plant,
                  const std::function<float(vec2)>& z, float twigs) {
    hedge(m, g, a, b, half, h, plantOf(plant), z, twigs);
}
void clippedField(Mesh& m, Rng& g, const Ring& ring, float h, const std::string& plant,
                  const std::function<float(vec2)>& z, float twigs) {
    if (LIGHT) twigs *= .07f;
    const Plant& t = plantOf(plant);
    Ring r = ring;
    makeCCW(r);
    const float in = std::min(.08f, h * .22f), CELL = 1.6f;  // rounded shoulders; the top follows the ground
    vec2 lo, hi;
    bounds(r, lo, hi);
    const Paths all = {toPath(r)}, top = inflate(all, -in);
    for (float x = lo.x; x < hi.x; x += CELL)
        for (float y = lo.y; y < hi.y; y += CELL)
            for (auto& p : toPolys(clipRect(top, {x, y}, {x + CELL, y + CELL}))) {
                Ring v;
                std::vector<uint32_t> ix;
                triangulate(p, v, ix);
                const uint32_t f = uint32_t(m.v.size());
                for (vec2 q : v) m.vert(toWorld(q, z(q) + h), {0, 1, 0}, M_HEDGE, q.x, q.y, t.box);
                for (uint32_t i : ix) m.i.push_back(f + i);
            }
    float round_ = 0;
    for (size_t i = 0; i < r.size(); i++) {
        const vec2 a = r[i], b = r[(i + 1) % r.size()], d = normalize(b - a), n = perpR(d);
        const float L = length(b - a);
        if (L < .01f) continue;
        const int K = std::max(1, int(std::ceil(L / 2)));
        for (int k = 0; k < K; k++) {
            const vec2 p = mix(a, b, float(k) / float(K)), q = mix(a, b, float(k + 1) / float(K)), o = n * -in;
            const float zp = z(p), zq = z(q), u = round_ + L * float(k) / float(K), l = L / float(K);
            const vec3 N(n.x, 0, -n.y);
            m.quad(toWorld(p, zp - .2f), toWorld(q, zq - .2f), toWorld(q, zq + h - in), toWorld(p, zp + h - in), N,
                   M_HEDGE, t.box, {u, 0}, {u + l, h});
            m.quad(toWorld(p, zp + h - in), toWorld(q, zq + h - in), toWorld(q + o, zq + h), toWorld(p + o, zp + h),
                   normalize(N + vec3(0, 1, 0)), M_HEDGE, t.box, {u, h}, {u + l, h + in});
        }
        const float fine = (LIGHT ? 1.6f : std::min(1.f, 7.6f / std::sqrt(std::max(1.f, twigs))));
        for (int k = int(L * h * twigs); k > 0; k--) {
            const vec2 p = a + d * (g.f() * L) - n * .03f;
            const float up = g.f() * h;
            twig(m, g, toWorld(p, z(p) + up), normalize(vec3(n.x, .25f, -n.y)), (g.range(.12f, .17f) + t.loose) * fine,
                 t.leaf, .6f + .4f * clampv(up / h, 0.f, 1.f));
        }
        round_ += L;
    }
    const float fine = (LIGHT ? 1.6f : std::min(1.f, 7.6f / std::sqrt(std::max(1.f, twigs))));
    for (int k = int((hi.x - lo.x) * (hi.y - lo.y) * twigs); k > 0; k--) {
        const vec2 p(g.range(lo.x, hi.x), g.range(lo.y, hi.y));
        if (!inside(r, p)) continue;
        twig(m, g, toWorld(p, z(p) + h - .04f), {0, 1, 0}, (g.range(.12f, .17f) + t.loose) * fine,
             t.bloom >= 0 && g.f() < .4f ? t.bloom : t.leaf, 1);
    }
}
void bush(Mesh& m, Rng& g, vec3 foot, float r, float h, int tint, int count,
          float size) {  // a clipped or loose round bush
    if (LIGHT) count /= 3, size *= 1.9f;
    const bool sprays = tint & SCALES;  // long ones that reach out and up
    if (sprays) count = std::max(40, count * 4 / 5), size *= 1.75f;
    const float HEART = sprays ? .64f : LIGHT ? .68f : .76f;
    static const Color CORE[16] = {{120, 62, 54},  {150, 150, 74}, {150, 104, 62}, {118, 130, 104},
                                   {120, 130, 72}, {90, 110, 66},  {74, 96, 60},   {90, 110, 66},
                                   {110, 52, 48},  {90, 110, 66},  {90, 110, 66},  {90, 110, 66},
                                   {90, 110, 66},  {90, 110, 66},  {90, 110, 66},  {84, 108, 66}};
    constexpr int K = LIGHT ? 4 : 7, S = LIGHT ? 8 : 14;  // solid heart, so that no light shines through
    for (int k = 0; k < K; k++) {
        const float a = PI * float(k) / float(K), b = PI * float(k + 1) / float(K);
        m.tube(foot + vec3(0, h * (.5f - .43f * std::cos(a)), 0), foot + vec3(0, h * (.5f - .43f * std::cos(b)), 0),
               r * HEART * std::sin(a) + .003f, r * HEART * std::sin(b) + .003f, S, M_HEDGE, CORE[tint & 15]);
    }
    for (int k = 0; k < count; k++) {
        const float y = 1 - (float(k) + .5f) / float(count) * 1.8f, a = float(k) * 2.39996f,
                    q = std::sqrt(std::max(0.f, 1 - y * y));
        const vec3 d(q * std::cos(a), y, q * std::sin(a));
        const float in = g.range(.78f, .97f);
        const vec3 p = foot + vec3(d.x * r, h * (.5f + .5f * y), d.z * r) * (sprays ? in * .93f : in);
        const float big = size * g.range(.8f, 1.2f), open = clampv(.66f + .2f * y + (in - .87f) * 1.6f, .4f, 1.f);
        if (sprays) {
            const vec3 way = normalize(d + onUnit(g) * .55f + vec3(0, .7f * (1 - std::fabs(y)), 0));
            twig(m, g, p - way * (big * .5f), way, big, tint, clampv(open + g.range(-.16f, .12f), .35f, 1.f));
            continue;
        }
        if (k % 4 == 0) {
            twig(m, g, p, d, big, tint, open);
            continue;
        }
        const vec3 up = normalize(vec3(0, 1, 0) - d * d.y + cross(d, onUnit(g)) * .8f + d * .2f);
        twig(m, g, p - up * (big * .5f), up, big * 1.15f, tint, open, d);
    }
}
// Half a ball on its flat side, clipped smooth like a hedge: the crown of a small tree cut into a mushroom.
void dome(Mesh& m, Rng& g, vec3 foot, float r, float h, float twigs) {
    if (LIGHT) twigs *= .12f;
    const Color c(150, 172, 104);
    const int K = 6, S = LIGHT ? 12 : 20;
    const float lip = h * .16f;  // it turns in a little under its widest place
    auto ring = [&](int k) {     // radius and height, from the underside to the top
        if (k <= 0) return vec2(.02f, lip * .7f);
        if (k == 1) return vec2(r * .86f, 0.f);
        const float a = PI / 2 * float(k - 2) / float(K - 2);
        return vec2(r * std::cos(a) + .003f, lip + (h - lip) * std::sin(a));
    };
    for (int k = 0; k < K; k++) {
        const vec2 a = ring(k), b = ring(k + 1);
        m.tube(foot + vec3(0, a.y, 0), foot + vec3(0, b.y, 0), a.x * .95f, b.x * .95f, S, M_HEDGE, c);
    }
    const float fine = std::min(1.f, 7.6f / std::sqrt(std::max(1.f, twigs)));
    for (int k = int(2 * PI * r * h * twigs); k > 0; k--) {
        const float y = g.f(), a = g.f() * 2 * PI, q = std::sqrt(1 - y * y);
        const vec3 d(q * std::cos(a), y, q * std::sin(a)), p = foot + vec3(d.x * r, lip + (h - lip) * d.y, d.z * r) * .97f;
        const vec3 up = normalize(vec3(0, 1, 0) - d * d.y + cross(d, onUnit(g)) * .8f + d * .2f);
        const float big = g.range(.12f, .17f) * fine;
        if (k % 5 == 0) twig(m, g, p, d, big, 15, .7f + .3f * y);
        else twig(m, g, p - up * (big * .5f), up, big, 15, .7f + .3f * y, d);
    }
}

// ---------------------------------------------------------------- letters
static void raisedText(Mesh& m, const std::vector<Letter>& s, const Wall& q, float u, float z, float h, float depth,
                       const std::function<Color(size_t)>& face, Color side, float out = 0) {
    for (size_t k = 0; k < s.size(); k++)
        for (auto& p : s[k].shape) {
            Ring v;
            std::vector<uint32_t> ix;
            triangulate(p, v, ix);
            const uint32_t f = uint32_t(m.v.size());
            for (vec2 a : v) m.vert(q.P(u + a.x * h, z + a.y * h, out + depth), q.N(), M_PLAIN, a.x, a.y, face(k));
            for (uint32_t i : ix) m.i.push_back(f + i);
            if (depth < .02f) continue;
            const uint32_t b = uint32_t(m.v.size());
            for (vec2 a : v) m.vert(q.P(u + a.x * h, z + a.y * h, out), -q.N(), M_PLAIN, a.x, a.y, side);
            for (size_t i = 0; i + 2 < ix.size(); i += 3) m.tri(b + ix[i], b + ix[i + 2], b + ix[i + 1]);
            auto rim = [&](const Ring& r) {
                for (size_t i = 0; i < r.size(); i++) {
                    const vec2 a = r[i] * h, c = r[(i + 1) % r.size()] * h;
                    m.quad(q.P(u + a.x, z + a.y, out), q.P(u + c.x, z + c.y, out), q.P(u + c.x, z + c.y, out + depth),
                           q.P(u + a.x, z + a.y, out + depth), M_PLAIN, side);
                }
            };
            rim(p.outer);
            for (auto& r : p.holes) rim(r);
        }
}

// ---------------------------------------------------------------- the way down to the car park
// Read from three street pictures of May 2024, the aerial photo of 2025 and the laser survey. Heights are metres above
// the sea; `top` is that of the slabs above the way in.
static void wayDown(const World& w, Mesh& m, float top) {
    const Wall& q = DOWN;
    const Color wall(204, 201, 193), dim(150, 148, 142), worn(150, 144, 136), dark(20, 20, 21), joint(150, 146, 138),
        rail(214, 216, 214);
    const float base = 74.6f, beam = 80.12f, crest = 10.35f, foot = 3.7f, roof = top + 4.22f, back = -2.2f, end = q.L,
                door = 10.4f;
    const Terrain::Deck* d = w.ter.deckAt(q.at(3, .8f));
    auto floor = [&](float u, float out) { return (d ? d->at(q.at(u, out)) : 77.4f) + .014f; };
    auto high = [&](float u) {
        return top + .02f + (roof - top - .02f) * clampv((u - foot) / (crest - foot), 0.f, 1.f);
    };
    // a piece of the wall between two places, from one height to the line of the roof
    auto side = [&](const Wall& f, float a, float b, float lo, bool flip, Color c) {
        const float ua = flip ? end - a : a, ub = flip ? end - b : b;
        m.quad(f.P(a, lo), f.P(b, lo), f.P(b, high(ub)), f.P(a, high(ua)), f.N(), M_CONCRETE, c, {a, lo},
               {b, high(ub)});
    };
    // ---- the wall towards the garden, with an opening at the head of the stairs
    const float sill = top + .16f, head = top + 2.42f, o0 = 13.15f, o1 = 15.8f;
    side(q, 0, foot, beam, false, wall);
    side(q, foot, MOUTH, beam, false, wall);
    side(q, MOUTH, door, beam, false, wall);
    side(q, door, o0, base, false, wall);
    q.rect(m, o0, o1, base, sill, 0, M_CONCRETE, wall);
    q.rect(m, o0, o1, head, roof, 0, M_CONCRETE, wall);
    q.rect(m, o1, end, base, roof, 0, M_CONCRETE, wall);
    m.quad(q.P(o0, sill), q.P(o1, sill), q.P(o1, sill, -.2f), q.P(o0, sill, -.2f), {0, 1, 0}, M_CONCRETE, wall, {0, 0},
           {2.6f, .3f});
    m.quad(q.P(o0, head, -.2f), q.P(o1, head, -.2f), q.P(o1, head), q.P(o0, head), {0, -1, 0}, M_CONCRETE, dim, {0, 0},
           {2.6f, .3f});
    m.quad(q.P(o0, sill, -.2f), q.P(o0, sill), q.P(o0, head), q.P(o0, head, -.2f), q.D(), M_CONCRETE, dim, {0, 0},
           {2.6f, .3f});
    m.quad(q.P(o1, sill), q.P(o1, sill, -.2f), q.P(o1, head, -.2f), q.P(o1, head), -q.D(), M_CONCRETE, dim, {0, 0},
           {2.6f, .3f});
    q.rect(m, crest, end - .05f, top - .5f, roof - .2f, back + .2f, M_CONCRETE,
           dim);  // the wall on the other side of the room
    m.quad(q.P(crest, roof - .25f, back), q.P(end, roof - .25f, back), q.P(end, roof - .25f), q.P(crest, roof - .25f),
           {0, -1, 0}, M_CONCRETE, dim, {0, 0}, {2.6f, .3f});
    m.quad(q.P(o0, sill, -.1f), q.P(o1, sill, -.1f), q.P(o1, sill + .95f, -.1f), q.P(o0, sill + .95f, -.1f), q.N(),
           M_RAIL, Color(200, 214, 214).withA(R_GLASS), {0, 0}, {o1 - o0, .95f});
    // the marks of the boards it was cast in
    for (int k = 0; k < 8; k++) {
        const float z = beam + .52f * float(k + 1),
                    from = z < top ? .05f : foot + (crest - foot) * (z - top) / (roof - top) + .1f;
        if (z > roof - .1f) break;
        q.rect(m, from, z > sill && z < head ? o0 : end, z, z + .012f, .003f, M_PLAIN, joint);
        for (float u = 1.3f + (k & 1 ? 1.1f : 0); u < end; u += 2.2f)
            if (u > from + .3f && (u < o0 || u > o1 || z > head))
                q.rect(m, u, u + .012f, z - (z - .52f < beam ? .5f : .52f), z, .003f, M_PLAIN, joint);
    }
    // letters cast into it
    const Color relief(172, 169, 162);
    plainLetters(m, "parque de estacionamento de vila verde", q.P(.5f, beam + .5f, .02f), q.D(), {0, 1, 0}, .42f,
                 relief, .03f, .018f);
    q.slab(m, 9.95f, 10.66f, top + .2f, top + .9f, 0, .022f, M_CONCRETE, wall.scale(.95f));
    plainLetters(m, "P", q.P(10.14f, top + .32f, .025f), q.D(), {0, 1, 0}, .46f, relief, .05f);
    // ---- the shelter: a slope that rises out of the slabs, then a flat roof
    const Wall n(q.at(end, back), q.at(0, back)), east(q.at(end), q.at(end, back));
    side(n, 0, end - crest, top - .6f, true, wall);
    side(n, end - crest, end - foot, top - .6f, true, wall);
    m.quad(east.P(0, top - .6f), east.P(east.L, top - .6f), east.P(east.L, roof), east.P(0, roof), east.N(), M_CONCRETE,
           wall, {0, 0}, {east.L, 4.8f});
    // the banner on the end that faces the square
    east.slab(m, .06f, east.L - .06f, top + .1f, roof - .05f, 0, .05f, M_PLASTER, Color(92, 78, 148));
    east.slab(m, .3f, east.L - .3f, roof - .72f, roof - .56f, .05f, .056f, M_PLAIN, Color(238, 238, 244));
    for (int k = 0; k < 3; k++)
        east.slab(m, .22f + .62f * float(k), .74f + .62f * float(k), top + 2.45f, top + 3.3f, .05f, .056f, M_PLAIN,
                  Color(176 + 20 * k, 160 + 10 * k, 208));
    for (int k = 0; k < 4; k++)
        east.slab(m, .3f, 1.5f - .2f * float(k & 1), top + 2.05f - .16f * float(k), top + 2.1f - .16f * float(k), .05f,
                  .054f, M_PLAIN, Color(206, 200, 228));
    const vec3 up = normalize(vec3(-q.D().x * (roof - top), crest - foot, -q.D().z * (roof - top)));
    m.quad(q.P(foot, high(foot)), q.P(crest, roof), q.P(crest, roof, back), q.P(foot, high(foot), back), up, M_CONCRETE,
           worn, {0, 0}, {7.8f, 2.2f});
    m.quad(q.P(crest, roof), q.P(end, roof), q.P(end, roof, back), q.P(crest, roof, back), {0, 1, 0}, M_CONCRETE, worn,
           {0, 0}, {5.6f, 2.2f});
    m.quad(q.P(0, top + .02f), q.P(foot, top + .02f), q.P(foot, top + .02f, back), q.P(1.1f, top + .02f, back),
           {0, 1, 0}, M_CONCRETE, worn, {0, 0}, {3.7f, 2.2f});
    q.slab(m, 0, foot, top - .02f, top + .05f, -.02f, .025f, M_STEEL, rail);
    // ---- the way in: a ceiling, walls, and the dark behind them
    const float deep = -6.4f, lid = beam + .7f, a = .2f, far = 1.9f;  // the left wall runs beside that of the square
    m.quad(q.P(a, beam, -.35f), q.P(door, beam, -.35f), q.P(door, beam), q.P(a, beam), {0, -1, 0}, M_CONCRETE, dim,
           {0, 0}, {door, .35f});
    m.quad(q.P(far, lid, deep), q.P(door, lid, deep), q.P(door, lid, -.35f), q.P(a, lid, -.35f), {0, -1, 0}, M_CONCRETE,
           dim, {0, 0}, {door, 6});
    m.quad(q.P(a, floor(a, 0)), q.P(door, floor(door, 0)), q.P(door, floor(door, deep), deep),
           q.P(far, floor(far, deep), deep), {0, 1, 0}, M_CONCRETE, dim, {0, 0}, {door, 6.4f});
    m.quad(q.P(far, base, deep), q.P(a, base), q.P(a, lid), q.P(far, lid, deep), q.D(), M_CONCRETE, dim, {0, 0},
           {6.4f, 6});
    m.quad(q.P(door, base), q.P(door, base, deep), q.P(door, lid, deep), q.P(door, lid), -q.D(), M_CONCRETE, dim,
           {0, 0}, {6.4f, 6});
    q.rect(m, far, door, base, lid, deep, M_PLAIN, dark);
    q.rect(m, 0, a, base, beam, 0, M_CONCRETE, wall);
    m.box(q.at(door - .11f, -1.25f), q.d, .1f, .36f, 78.2f, 78.95f, M_PLAIN, Color(176, 34, 30), true, true);
    // ---- the stairs: ten steps, a landing, eleven steps
    const float low = 77.75f, half = 79.45f, t0 = MOUTH + .05f, t1 = t0 + 3, t2 = t1 + .85f, t3 = LANDING;
    const Color stone(196, 192, 182);
    auto step = [&](float u0, float u1, float z, bool odd) {
        m.box(q.at((u0 + u1) / 2, STAIRS / 2), q.d, (u1 - u0) / 2, STAIRS / 2, z - .5f, z, M_CONCRETE,
              stone.scale(odd ? .95f : 1.f));
    };
    for (int k = 0; k < 10; k++)
        step(t0 + .3f * float(k), k == 9 ? t2 : t0 + .3f * float(k + 1), lerp(low, half, float(k + 1) / 10), k & 1);
    for (int k = 0; k < 10; k++)
        step(lerp(t2, t3, float(k) / 10), lerp(t2, t3, float(k + 1) / 10), lerp(half, top, float(k + 1) / 11), k & 1);
    // its parapets: the outer one from the foot to the square, the inner one below the beam
    struct Bend {
        float u, z;
    };
    const Bend outer[] = {{MOUTH, low + 1.05f},
                          {t1, half + 1.05f},
                          {t2 - .1f, half + 1.05f},
                          {t3, top + 1.08f},
                          {end + .7f, top + 1.08f}},
               inner[] = {{MOUTH, low + 1.05f}, {door, beam}};
    const Wall in(q.at(0, STAIRS), q.at(end, STAIRS)), face(q.at(0, PARAPET), q.at(end, PARAPET));
    for (int k = 0; k + 1 < 5; k++) {
        const Bend A = outer[k], B = outer[k + 1];
        m.quad(face.P(A.u, base), face.P(B.u, base), face.P(B.u, B.z), face.P(A.u, A.z), face.N(), M_CONCRETE, wall,
               {A.u, base}, {B.u, B.z});
        m.quad(in.P(B.u, base), in.P(A.u, base), in.P(A.u, A.z), in.P(B.u, B.z), -face.N(), M_CONCRETE, wall,
               {A.u, base}, {B.u, B.z});
        const vec3 lean = normalize(cross(face.P(B.u, B.z) - face.P(A.u, A.z), in.P(A.u, A.z) - face.P(A.u, A.z)));
        m.quad(face.P(A.u, A.z), face.P(B.u, B.z), in.P(B.u, B.z), in.P(A.u, A.z), lean.y > 0 ? lean : -lean,
               M_CONCRETE, wall.scale(1.04f), {A.u, 0}, {B.u, .25f});
    }
    m.quad(in.P(MOUTH, base), face.P(MOUTH, base), face.P(MOUTH, low + 1.05f), in.P(MOUTH, low + 1.05f), -q.D(),
           M_CONCRETE, wall, {0, 0}, {.25f, 4});
    {
        const Bend A = inner[0], B = inner[1];
        m.quad(q.P(A.u, base), q.P(B.u, base), q.P(B.u, B.z), q.P(A.u, A.z), q.N(), M_CONCRETE, wall, {A.u, base},
               {B.u, B.z});
        m.quad(q.P(B.u, base, -.2f), q.P(A.u, base, -.2f), q.P(A.u, A.z, -.2f), q.P(B.u, B.z, -.2f), -q.N(), M_CONCRETE,
               dim, {A.u, base}, {B.u, B.z});
        m.quad(q.P(A.u, A.z), q.P(B.u, B.z), q.P(B.u, B.z, -.2f), q.P(A.u, A.z, -.2f), {0, 1, 0}, M_CONCRETE, wall,
               {A.u, 0}, {B.u, .2f});
        m.quad(q.P(A.u, base, -.2f), q.P(A.u, base), q.P(A.u, A.z), q.P(A.u, A.z, -.2f), -q.D(), M_CONCRETE, wall,
               {0, 0}, {.2f, 4});
    }
    const Bend hand[] = {{8.3f, 78.9f}, {t1 + .3f, half + .92f}, {t2 + .1f, half + .92f}, {t3 + .1f, top + .92f}};
    for (int k = 0; k + 1 < 4; k++)
        m.tube(q.P(hand[k].u, hand[k].z, .09f), q.P(hand[k + 1].u, hand[k + 1].z, .09f), .021f, .021f, 7, M_STEEL, rail,
               true);
}

// ---------------------------------------------------------------- everything that stands on the square
void meshSquares(const World& w, Mesh& m) {
    Rng g(2026);
    auto Z = [&](vec2 p) { return w.platform(p) + LIFT; };
    auto W3 = [&](vec2 p, float up) { return toWorld(p, Z(p) + up); };
    const Color granite(178, 178, 174), cap(202, 201, 195), dark(150, 150, 147), steel(92, 95, 96), bronze(72, 62, 50);

    for (auto& d : w.drawn) {
        if (d.kind == "planting") {
            const Plant& t = plantOf(d.f->get("plant"));
            const float h = d.f->num("height", .5f);
            if (d.f->shape == GeoFeature::Point) {  // one round bush
                const float r = d.f->num("size", .6f);
                bush(m, g, W3(d.c, -.03f), r, h, t.leaf, int(260 * r * (r + h)), .16f);
                for (int k = t.bloom < 0 ? 0 : int(150 * r * r); k > 0; k--) {
                    const float a = g.f() * 2 * PI, q = std::sqrt(g.f());
                    twig(m, g, W3(d.c + vec2(std::cos(a), std::sin(a)) * (r * q), h * std::sqrt(1 - .8f * q * q)),
                         {std::cos(a) * q, 1, std::sin(a) * q}, .11f, t.bloom, 1);
                }
            } else if (d.f->shape == GeoFeature::Area) {
                const OBB o = orientedBox(d.r);
                for (int k = int(o.hu * o.hv * 4 * (h < .35f ? 110 : 90) * (LIGHT ? .3f : 1.f)); k > 0; k--) {
                    const vec2 p = o.c + o.u * (g.range(-1, 1) * o.hu) + o.v * (g.range(-1, 1) * o.hv);
                    if (!inside(d.r, p)) continue;
                    const bool bloom = t.bloom >= 0 && g.f() < t.share;
                    twig(m, g, W3(p, bloom ? h * g.range(.5f, .85f) : g.f() * h * .6f), {0, 1, 0},
                         bloom ? std::min(.16f, h * .5f) : h * g.range(.4f, .8f), bloom ? t.bloom : t.leaf);
                }
            } else
                for (size_t i = 0; i + 1 < d.r.size(); i++)
                    hedge(m, g, d.r[i], d.r[i + 1], d.f->num("width", 1) / 2, h, t, Z, 210);
        } else if (d.kind == "lowwall") {
            const float h = d.f->num("height", .5f), hv = d.f->num("width", .5f) / 2;
            for (size_t i = 0; i + 1 < d.r.size(); i++) {
                const vec2 a = d.r[i], b = d.r[i + 1], u = normalize(b - a), c = mix(a, b, .5f);
                const bool here = length(c - vec2(-10, -40)) < 110;  // others follow the ground
                auto foot = [&](vec2 p) { return here ? Z(p) : w.floorAt(p); };
                const float L = length(b - a), z = foot(c), zl = std::min(foot(a), foot(b)) - .3f;
                if (d.f->is("bench", "1")) {
                    m.box(c, u, L / 2 - .05f, hv - .05f, zl, z + .07f, M_PLAIN, Color(70, 70, 70));
                    const int n = L > 2.5f ? 2 : 1;
                    for (int k = 0; k < n; k++)
                        m.box(a + u * (L * (float(k) + .5f) / float(n)), u, L / float(n) / 2 - .006f, hv, z + .06f,
                              z + h, M_GRANITE, granite, true, true);
                    continue;
                }
                const float top = z + h;
                if (h > .8f) {  // two courses of slabs, their joints out of step
                    for (int row = 0; row < 2; row++)
                        for (float at = 0, to; at < L - .01f; at = to) {
                            to = std::min(L, at + (at > 0 || !row ? 1.24f : .62f));
                            m.box(a + u * ((at + to) / 2), u, (to - at) / 2 - .005f, hv, row ? z + h * .5f + .008f : zl,
                                  row ? top - .1f : z + h * .5f, M_GRANITE, row ? granite : dark, false);
                        }
                } else {
                    const int n = std::max(1, int(L / 2.6f));
                    for (int k = 0; k < n; k++)  // big panels with open joints
                        m.box(a + u * (L / float(n) * (float(k) + .5f)), u, L / float(n) / 2 - .006f, hv, zl, top - .1f,
                              M_GRANITE, dark, false);
                }
                m.box(c, u, L / 2 + .01f, hv + .015f, top - .1f, top, M_GRANITE, cap, true, true);
                if (h > .8f)  // five bare flagpoles
                    for (int k = 0; k < 5; k++) {
                        const vec2 q = a + u * (L * (float(k) + .6f) / 5.2f);
                        m.tube(toWorld(q, top), toWorld(q, top + 9.2f), .058f, .036f, 10, M_PLAIN,
                               Color(170, 173, 174));
                        m.tube(toWorld(q, top), toWorld(q, top + .05f), .13f, .13f, 10, M_PLAIN, Color(150, 152, 152),
                               true);
                    }
            }
        } else if (d.kind == "tree" && d.f->is("species", "ginkgo")) {
            // the trunk wears a coat of ivy and stands in a clipped hedge
            const vec2 c = d.c;
            const float ivy = d.f->num("ivy", 2.f);
            if (ivy > 1.5f)  // a column of it
                for (float y = -.1f; y < ivy - .5f; y += .62f)
                    bush(m, g, W3(c + vec2(g.range(-.06f, .06f), g.range(-.06f, .06f)), y),
                         .66f - .16f * std::max(0.f, y / ivy - .35f), 1.12f, 15, 420, .15f);
            else if (ivy > 0) bush(m, g, W3(c, .05f), .38f, ivy, 15, int(ivy * 380), .15f);
            const Plant& t = plantOf("green");
            if (const std::string low = d.f->get("hedge"); !low.empty())  // low shrubs instead of the hedge
                for (int k = 0; k < 9; k++) {
                    const float a = float(k) * 2 * PI / 9, r = .35f + .55f * float(k % 2);
                    bush(m, g, W3(c + vec2(std::cos(a), std::sin(a)) * r, .02f), .5f, .48f, low == "gold" ? 14 : 6, 70,
                         .17f);
                }
            else
                for (int s = -1; s <= 1; s += 2) {
                    hedge(m, g, c + EAST * (.62f * float(s)) - SOUTH * 1.35f,
                          c + EAST * (.62f * float(s)) + SOUTH * 1.35f, .34f, .55f, t, Z, 270);
                    hedge(m, g, c + SOUTH * (1.05f * float(s)) - EAST * .3f,
                          c + SOUTH * (1.05f * float(s)) + EAST * .3f, .32f, .53f, t, Z, 270);
                }
        }
    }

    // ---- a red heart of wire in the middle of the labyrinth of hedges
    const vec2 heart = at(-50.6f, -2.15f);
    {
        const Color red(188, 34, 40);
        const vec3 c = W3(heart, .95f), x(SOUTH.x, 0, -SOUTH.y), y(0, 1, 0), o(EAST.x, 0, -EAST.y);
        std::vector<vec3> last;
        for (int ring = -3; ring <= 3; ring++) {
            const float f = float(ring) / 3.6f, s = std::sqrt(1 - f * f) * .041f;
            std::vector<vec3> line;
            for (int k = 0; k < 26; k++) {
                const float a = float(k) * PI / 13, sn = std::sin(a);
                line.push_back(
                    c + x * (16 * sn * sn * sn * s) + o * (f * .36f) +
                    y * ((13 * std::cos(a) - 5 * std::cos(2 * a) - 2 * std::cos(3 * a) - std::cos(4 * a)) * s));
            }
            for (size_t k = 0; k < line.size(); k++) {
                m.tube(line[k], line[(k + 1) % line.size()], .013f, .013f, 5, M_PLAIN, red);
                if (!last.empty() && k % 2 == 0)
                    m.tube(last[k], line[(k + 1) % line.size()], .009f, .009f, 4, M_PLAIN, red);
            }
            last = line;
        }
        m.tube(W3(heart, -.1f), c - y * .62f, .03f, .03f, 6, M_PLAIN, red);
    }

    // ---- a couple in bronze on a bench of white stone: she and he about 1900, dressed for a feast
    {
        const vec2 her = at(-64.06f, -1.86f), him = at(-62.79f, -1.82f), mid = (her + him) * .5f;
        const float to = std::atan2(EAST.x, EAST.y) * 180 / PI;
        const Site s(m, mid, to, Z(mid), true);
        const Color white(240, 239, 234, 240), metal(98, 78, 55);
        auto place = [&](vec2 p) { return vec2(dot(p - mid, s.f), dot(p - mid, s.r)); };
        const vec2 h = place(her), g_ = place(him);
        // slab and bench, their edges broken
        auto block = [&](float x0, float x1, float y0, float y1, float z0, float z1) {
            const float e = .008f;
            auto r = [&](float i) {
                return Ring{{x0 + i, y0 + i}, {x1 - i, y0 + i}, {x1 - i, y1 - i}, {x0 + i, y1 - i}};
            };
            s.solid(r(0), z0, z1 - e, M_CARVED, white, false);
            s.loft(r(0), z1 - e, r(e), z1, M_CARVED, white, true);
        };
        const float top = .17f;
        block(-.66f, .78f, -1.36f, 1.31f, -.3f, top);
        block(-.46f, .04f, h.y - .2f, g_.y + .42f, top, top + .5f);
        auto sit = [&](const char* name, vec2 at, float turn) {
            const float c = std::cos(turn), n = std::sin(turn);  // she and he turn a little towards each other
            auto way = [&](vec3 p) { return vec3(p.x * c + p.z * n, p.y, p.z * c - p.x * n); };
            meshFigure(
                m, name, true, M_BRONZE, metal,
                [&](vec3 p) {
                    const vec3 q = way(p);
                    return s.P(at.x + q.z, at.y + q.x, top + q.y);
                },
                [&](vec3 d) {
                    const vec3 q = way(d);
                    return s.D(q.z, q.x, q.y);
                });
        };
        sit("sweetheart", {h.x - .12f, h.y}, .06f);
        sit("suitor", {g_.x - .12f, g_.y}, -.08f);
    }

    // ---- two palms of steel
    for (vec2 c : {at(-74.09f, -8), at(-44, -7.77f)}) {
        const Color shine(222, 226, 228);
        m.tube(W3(c, -.2f), W3(c, 5.4f), .085f, .05f, 10, M_PLAIN, shine);
        for (float y = .3f; y < 5.3f; y += .17f)
            m.tube(W3(c, y), W3(c, y + .05f), .115f - .008f * y, .1f - .008f * y, 10, M_PLAIN, shine);
        for (int k = 0; k < 13; k++) {
            const float a = float(k) * 2 * PI / 13 + .2f, reach = 1.25f + .25f * float(k % 3);
            const vec3 d(std::cos(a), 0, std::sin(a)), top = W3(c, 5.4f);
            vec3 last = top;
            for (int i = 1; i <= 8; i++) {
                const float t = float(i) / 8;
                const vec3 p = top + d * (reach * t) + vec3(0, 1.55f * t - (1.75f + .3f * float(k % 2)) * t * t, 0);
                m.tube(last, p, .02f, .016f, 5, M_PLAIN, shine);
                const vec3 side = normalize(cross(d, vec3(0, 1, 0)));
                for (int s = -1; s <= 1; s += 2)
                    m.tube(p, p + side * (.17f * float(s)) - vec3(0, .12f, 0), .008f, .005f, 3, M_PLAIN, shine);
                last = p;
            }
        }
    }

    // ---- the tower of rough granite blocks on its cone, in the white star
    {
        const vec2 c(-29.25f, -7.25f);
        const float z = Z(c);
        const Color stone(232, 216, 188), moss(196, 184, 152);
        m.tube(toWorld(c, z - .1f), toWorld(c, z + .86f), .72f, 1.16f, 32, M_GRANITE, Color(172, 173, 170));
        m.tube(toWorld(c, z + .86f), toWorld(c, z + .9f), 1.16f, 1.16f, 32, M_GRANITE, Color(172, 173, 170), true);
        static const float HALF[] = {1.1f, 1.36f, 1.55f, 1.44f, 1.62f, 1.5f, 1.52f, 1.34f};
        for (int k = 0; k < 8; k++) {
            const float z0 = z + .88f + .53f * float(k), r = HALF[k], turn = (k & 1 ? .06f : -.05f) + .3f;
            const vec2 u(std::cos(turn), std::sin(turn));
            m.box(c, u, r - .42f, r - .42f, z0, z0 + .53f, M_GRANITE, moss, true, true);
            for (int s = 0; s < 4; s++) {  // three or four blocks on each side, pushed in and out
                const vec2 n = s == 0 ? u : s == 1 ? perpL(u) : s == 2 ? -u : -perpL(u), a = perpL(n);
                float at = -r + g.range(-.05f, .1f);
                while (at < r - .3f) {
                    const float len = std::min(g.range(.55f, 1.15f), r - at), push = g.range(-.12f, .22f);
                    const float lo = g.range(0, .02f), hi = .53f - g.range(.0f, .035f);
                    m.box(c + n * (r - .32f + push) + a * (at + len / 2), a, len / 2 - .02f, .34f, z0 + lo, z0 + hi,
                          M_GRANITE, mix(stone, moss, g.f() * .8f).scale(g.range(.74f, 1.08f)), true, true);
                    at += len;
                }
            }
        }
    }

    // ---- lamps with bowls of geraniums, light portals across the avenue
    for (vec2 c : squareLamps())
        for (int s = -1; s <= 1; s += 2) {
            const vec2 e = c + SOUTH * (.88f * float(s));
            m.tube(W3(c, 3.15f), W3(e, 3.15f), .024f, .024f, 6, M_PLAIN, steel);
            const vec3 b = W3(e, 2.32f);
            for (int k = 0; k < 3; k++) {
                const float a = float(k) * 2 * PI / 3;
                m.tube(b + vec3(std::cos(a) * .3f, .22f, std::sin(a) * .3f), W3(e, 3.13f), .005f, .005f, 3, M_PLAIN,
                       steel);
            }
            m.tube(b, b + vec3(0, .1f, 0), .13f, .27f, 18, M_PLAIN, Color(52, 48, 46));
            m.tube(b + vec3(0, .1f, 0), b + vec3(0, .23f, 0), .27f, .33f, 18, M_PLAIN, Color(52, 48, 46));
            m.tube(b + vec3(0, .2f, 0), b + vec3(0, .21f, 0), .31f, .31f, 16, M_SOIL, Color(120, 90, 70), true);
            bush(m, g, b + vec3(0, .17f, 0), .36f, .24f, 15, 60, .13f);
            bush(m, g, b + vec3(0, .22f, 0), .38f, .27f, 7, 110, .1f);
        }
    for (vec2 a :
         {at(-10.6f, 17.6f), at(-29.89f, 18.58f), at(-49.62f, 18.58f), at(-68.76f, 18.58f), at(-87.81f, 18.58f)}) {
        const vec2 b = a + EAST * 8.6f;
        const float za = Z(a), zb = w.ter.at(b) + LIFT, top = za + 5.95f;
        const Color post(78, 80, 82);
        m.tube(toWorld(a, za - .2f), toWorld(a, top), .042f, .036f, 8, M_STEEL, post, true);
        m.tube(toWorld(b, zb - .2f), toWorld(b, top), .042f, .036f, 8, M_STEEL, post, true);
        const Color bar(168, 170, 168);
        for (float up : {0.f, -.1f}) m.tube(toWorld(a, top + up), toWorld(b, top + up), .014f, .014f, 5, M_STEEL, bar);
        for (float t = .06f; t < .95f; t += .045f)
            m.tube(toWorld(mix(a, b, t), top), toWorld(mix(a, b, t + .022f), top - .1f), .006f, .006f, 3, M_STEEL, bar);
    }

    // ---- the town's name
    {
        const std::vector<Letter> name = letterShapes("VilaVerde", "TownSignSerif.ttf");
        if (!name.empty()) {
            const Wall q(at(-87, 1.45f), at(-80.25f, 8.3f));
            const float h = 1.72f, len = name.back().to * h, z = std::max(Z(q.at(0)), Z(q.at(q.L))),
                        u = (q.L - len) / 2;
            const Color white(246, 247, 245), green(112, 190, 84);
            m.box(q.at(q.L / 2), q.d, len / 2 + .25f, .42f, z - .3f, z + .1f, M_PLASTER, Color(236, 237, 235));
            raisedText(
                m, name, part(q, 0, q.L, -.2f), u, z + .1f, h, .4f,
                [&](size_t k) { return k == 0 || k == 4 ? white : green; }, white);
            // the two capitals are sprinkled with flowers and hearts in the colours of the embroidered kerchiefs
            static const Color THREAD[] = {Color(200, 44, 48), Color(48, 104, 168), Color(226, 160, 40),
                                           Color(66, 140, 74), Color(206, 92, 140), Color(120, 74, 140)};
            for (size_t k : {size_t(0), size_t(4)})
                for (auto& p : name[k].shape) {
                    vec2 lo, hi;
                    bounds(p.outer, lo, hi);
                    for (int i = LIGHT ? 60 : 300; i > 0; i--) {
                        const vec2 c(g.range(lo.x, hi.x), g.range(lo.y, hi.y));
                        const float r = g.range(.009f, .03f), a = g.f() * PI;
                        if (!inside(p, c) || distToRing(p.outer, c) < r * 1.2f) continue;
                        const int kind = int(g.f() * 3), n = kind == 2 ? 4 : 10;  // a flower, a heart, a leaf
                        const Color ink = THREAD[size_t(g.f() * 5.99f)];
                        auto P = [&](vec2 e, float o) { return q.P(u + e.x * h, z + .1f + e.y * h, o); };
                        auto rim = [&](float t) {
                            const float w = t * 2 * PI, k = kind == 0 ? .78f + .22f * std::cos(5 * w) : 1.f;
                            vec2 e(std::cos(w) * k, std::sin(w) * k);
                            if (kind == 1) {
                                const float x = std::sin(w);
                                return c + vec2(x * x * x * .95f, (13 * std::cos(w) - 5 * std::cos(2 * w) -
                                                                   2 * std::cos(3 * w) - std::cos(4 * w)) /
                                                                      17) *
                                               r;
                            }
                            if (kind == 2) e.y *= .38f;
                            return c +
                                   vec2(e.x * std::cos(a) - e.y * std::sin(a), e.x * std::sin(a) + e.y * std::cos(a)) *
                                       r;
                        };
                        const uint32_t f = m.vert(P(c, .204f), q.N(), M_PLAIN, 0, 0, kind ? ink : Color(246, 214, 90));
                        for (int e = 0; e < n; e++)
                            m.vert(P(rim(float(e) / float(n)), .204f), q.N(), M_PLAIN, 1, 0, ink);
                        for (int e = 0; e < n; e++) {
                            const uint32_t x = f + 1 + uint32_t(e), y = f + 1 + uint32_t((e + 1) % n);
                            kind == 1 ? m.tri(f, y, x) : m.tri(f, x, y);
                        }
                    }
                }
        }
    }

    // ---- stairs down to the car park behind walls of green glass
    struct Stair {
        vec2 c;
        float he, hs;  // half sizes along the grid
        int open;      // the side one goes in: 0 east, 1 south, 2 north
        const char* text;
    };
    for (const Stair& s : {Stair{{6.55f, -19.4f}, 2.05f, 1.4f, 0, "PARQUE ESTACIONAMENTO"},
                           Stair{{-36.4f, -59.8f}, 1.4f, 2.4f, 1, "PARQUE ESTACIONAMENTO"},
                           Stair{at(-97.51f, 11.95f), .66f, 2.71f, 2, "ESTACIONAMENTO COBERTO"}}) {
        const std::vector<Letter> sign = letterShapes(s.text, "Inter-SemiBold-latin.ttf");
        const Color ink = s.open == 2 ? Color(222, 206, 196) : Color(212, 184, 108);
        const float z = Z(s.c);
        const Color deep = s.open == 2 ? Color(16, 132, 72) : Color(14, 112, 74), mint(150, 208, 186);
        auto P = [&](float e, float o) { return s.c + EAST * (e * s.he) + SOUTH * (o * s.hs); };
        const vec2 in = s.open == 0 ? -EAST : s.open == 1 ? -SOUTH : SOUTH, side = perpL(in);
        const float run = s.open ? s.hs : s.he, wide = s.open ? s.he : s.hs;
        for (int k = 0; k < 11; k++) {  // steps seen from above: darker the deeper they lie
            const float a = -run + 2 * run * float(k) / 11, light = std::pow(.8f, float(k));
            const vec2 q = s.c + in * (a + run / 11);
            Ring r = rectRing(q, in, run / 11, wide - .05f);
            const Color c = Color(168, 167, 162).scale(light);
            m.quad(toWorld(r[0], z + .012f), toWorld(r[1], z + .012f), toWorld(r[2], z + .012f),
                   toWorld(r[3], z + .012f), {0, 1, 0}, M_PLAIN, c, {0, 0}, {1, 1});
            m.quad(toWorld(q - in * (run / 11 - .03f) - side * (wide - .05f), z + .016f),
                   toWorld(q - in * (run / 11 - .03f) + side * (wide - .05f), z + .016f),
                   toWorld(q - in * (run / 11) + side * (wide - .05f), z + .016f),
                   toWorld(q - in * (run / 11) - side * (wide - .05f), z + .016f), {0, 1, 0}, M_PLAIN, c.scale(.55f),
                   {0, 0}, {1, 1});
        }
        auto panel = [&](vec2 a, vec2 b, Color c, bool text) {
            const Wall q(a, b);
            const Color frame(150, 154, 152);
            const float top = z + .95f;
            q.slab(m, 0, q.L, z - .1f, top - .03f, -.025f, .025f, M_PLAIN, c);
            for (float u = q.L / 4; u < q.L - .1f; u += q.L / 4)  // where two sheets of glass meet
                q.slab(m, u - .004f, u + .004f, z - .1f, top - .03f, -.026f, .026f, M_PLAIN, c.scale(.55f));
            q.slab(m, 0, q.L, top - .03f, top, -.03f, .03f, M_PLAIN, frame);
            for (float u : {0.f, q.L}) q.slab(m, u - .03f, u + .03f, z - .1f, top, -.03f, .03f, M_PLAIN, frame);
            if (!text || sign.empty()) return;
            const float h = .165f, len = sign.back().to * h, u = (q.L - len) / 2, low = z + .4f;
            raisedText(m, sign, q, u, low, h, .004f, [&](size_t) { return ink; }, ink, .027f);
            for (float mid : {u - .34f, u + len + .34f})
                for (int k = 0; k < 2; k++) {
                    const float tip = low - .1f + .19f * float(k), wide = .17f, rise = .13f, thick = .055f;
                    for (float e : {-1.f, 1.f}) {
                        vec3 v[] = {q.P(mid, tip, .031f), q.P(mid + e * wide, tip + rise, .031f),
                                    q.P(mid + e * wide, tip + rise + thick, .031f), q.P(mid, tip + thick, .031f)};
                        if (e < 0) std::swap(v[1], v[3]);
                        m.quad(v[0], v[1], v[2], v[3], q.N(), M_PLAIN, ink, {0, 0}, {1, 1});
                    }
                }
        };
        if (s.open == 0) {
            panel(P(-1, -1), P(-1, 1), deep, false);
            panel(P(-1, 1), P(1, 1), deep, true);
            panel(P(1, 1), P(1, -.05f), deep, false);
            panel(P(1.35f, -1), P(-1, -1), mint, true);
        } else if (s.open == 1) {
            panel(P(-1, -1), P(-1, 1), mint, false);
            panel(P(1, 1), P(1, -1), deep, true);
            panel(P(1, -1), P(-1, -1), deep, false);
        } else {
            panel(P(-1, -1), P(-1, 1), mint, false);
            panel(P(-1, 1), P(1, 1), deep, false);
            panel(P(1, 1), P(1, -1), deep, true);
        }
    }

    wayDown(w, m, Z(DOWN.at(2, -1)));

    // ---- the wall that holds the square above the streets in the west, with a rail, and the steps beside the court
    // house
    const Color rail(226, 228, 226);
    for (size_t i = 0; i + 1 < WEST.size(); i++) {
        const Wall q(WEST[i], WEST[i + 1]);
        if (i >= 6 && i <= 8) continue;  // the way down is there
        const int n = std::max(1, int(q.L / 1.7f));
        for (int k = 0; k < n; k++) {
            const float a = q.L * float(k) / float(n), b = q.L * float(k + 1) / float(n), za = Z(q.at(a)),
                        zb = Z(q.at(b)), lo = std::min(w.ter.at(q.at(a, .5f)), w.ter.at(q.at(b, .5f))) - .5f;
            const Color c = Color(214, 211, 202).scale(g.range(.9f, 1.06f));
            m.quad(q.P(a, lo), q.P(b, lo), q.P(b, zb), q.P(a, za), q.N(), M_GRANITE, c, {a, lo}, {b, za});
            const float mid = za - (k % 3 ? .52f : .38f);
            q.rect(m, a, a + .014f, lo, za, .004f, M_PLAIN, Color(84, 83, 80));
            q.rect(m, a, b, mid, mid + .012f, .004f, M_PLAIN, Color(84, 83, 80));
            m.quad(q.P(a, za + .02f, .03f), q.P(b, zb + .02f, .03f), q.P(b, zb + .02f, -.4f), q.P(a, za + .02f, -.4f),
                   {0, 1, 0}, M_GRANITE, cap, {a, 0}, {b, .43f});
            m.quad(q.P(a, za - .07f, .03f), q.P(b, zb - .07f, .03f), q.P(b, zb + .02f, .03f), q.P(a, za + .02f, .03f),
                   q.N(), M_GRANITE, cap, {a, 0}, {b, .09f});
            const bool stairs = i == 1 && a > .9f && b < 5;
            if (i > 6) {  // along the sunken garden the car park is open behind thin bars
                const float ta = za - .46f, tb = zb - .46f;
                m.quad(q.P(a, lo, .03f), q.P(b, lo, .03f), q.P(b, tb, .03f), q.P(a, ta, .03f), q.N(), M_PLAIN,
                       Color(34, 33, 34), {a, lo}, {b, ta});
                for (float down = .2f; down < std::min(ta, tb) - lo - .3f; down += .28f)
                    m.quad(q.P(a, ta - down, .06f), q.P(b, tb - down, .06f), q.P(b, tb - down + .024f, .06f),
                           q.P(a, ta - down + .024f, .06f), q.N(), M_PLAIN, Color(176, 172, 164), {a, 0}, {b, .02f});
                if (k % 2 == 0) q.rect(m, a, a + .04f, lo, ta, .05f, M_PLAIN, Color(140, 138, 134));
                continue;
            }
            if (i == 5) continue;  // the rail leaves the corner out
            if (stairs) continue;
            m.tube(q.P(a, za, -.15f), q.P(a, za + .95f, -.15f), .021f, .021f, 6, M_STEEL, rail);
            m.tube(q.P(a, za + .95f, -.15f), q.P(b, zb + .95f, -.15f), .024f, .024f, 6, M_STEEL, rail);
            if (i < 3) {
                m.tube(q.P(a, za + .5f, -.15f), q.P(b, zb + .5f, -.15f), .014f, .014f, 5, M_STEEL, rail);
                continue;
            }
            m.tube(q.P(a, za + .1f, -.15f), q.P(b, zb + .1f, -.15f), .016f, .016f, 5, M_STEEL, rail);  // upright bars
            for (int j = 1; j < 13; j++) {
                const float u = lerp(a, b, float(j) / 13), zu = lerp(za, zb, float(j) / 13);
                m.tube(q.P(u, zu + .1f, -.15f), q.P(u, zu + .95f, -.15f), .0095f, .0095f, 4, M_STEEL, rail);
            }
        }
    }
    {
        const Wall q(WEST[5] + vec2(.26f, .1f), DOWN.at(3.7f, -2.2f));  // it goes on to the foot of the shelter
        const int n = int(q.L / .13f);
        for (int k = 0; k <= n; k++) {
            const float u = q.L * float(k) / float(n), z = Z(q.at(u));
            m.tube(q.P(u, z), q.P(u, z + .95f), k % 13 ? .0095f : .021f, k % 13 ? .0095f : .021f, k % 13 ? 4 : 6,
                   M_STEEL, rail);
        }
        for (float h : {.1f, .95f})
            m.tube(q.P(0, Z(q.a) + h), q.P(q.L, Z(q.at(q.L)) + h), .022f, .022f, 6, M_STEEL, rail, true);
    }
    {
        const Wall q(WEST[1], WEST[2]);
        const vec2 c = q.at(2.9f);
        const float top = Z(c), foot = w.ter.at(q.at(2.9f, 2.2f)) + .02f;
        const int n = std::max(1, int(std::ceil((top - foot) / .17f)));
        for (int k = 0; k < n; k++) {
            const float out = .36f * float(n - k);
            m.box(c + q.n * (out / 2), q.d, 1.6f, out / 2, foot - .3f, foot + (top - foot) * float(k + 1) / float(n),
                  M_CONCRETE, Color(206, 203, 194).scale(k & 1 ? .95f : 1.f));
        }
        const float run = .36f * float(n);
        for (float u : {1.36f, 4.44f}) {
            for (float h : {.92f, .5f})
                m.tube(q.P(u, top + h, -.1f), q.P(u, foot + h, run), .022f, .022f, 7, M_STEEL, rail, true);
            for (float t : {-.1f, run * .5f, run}) {
                const float z = t < 0 ? top : lerp(top, foot, t / run);
                m.tube(q.P(u, z - .1f, t), q.P(u, z + .92f, t), .022f, .022f, 7, M_STEEL, rail);
            }
        }
    }
}

}  // namespace vv
