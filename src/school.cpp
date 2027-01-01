// What stands on the roofs of a school and between its blocks: channels of zinc for the air, skylights like the teeth
// of a saw, passages on posts with coloured panels, covered ways, the turnstiles at its gate. One model serves each;
// data/traced.geojson says where, how long and in which colours. Measured for the secondary school on the aerial photo
// of 2025, on street pictures of May 2024 and on two press photos taken from the air, see docs/DATA.md.
#include "told.h"

namespace vv {
namespace {

const Color ZINC(206, 210, 211), WHITE(232, 233, 231);

// A roof or a whole passage on posts. x and y are its two directions from the middle. The sides that are named in
// `panels` (n = +y, s = -y, e = +x, w = -x) are closed between a beam below and the edge of the roof above.
void passage(const Site& s, const Notes& q) {
    const float hx = q.num("length", 20) / 2, hy = q.num("width", 4) / 2, z0 = q.num("height", 3.2f),
                z1 = z0 + q.num("thick", .85f), beam = q.num("beam", .3f), rim = q.num("rim", .38f),
                step = q.num("step", 1.05f);
    const Color edge = q.tint("colour", WHITE), under = q.tint("under", {186, 186, 180}),
                roof = q.tint("roof", {150, 153, 153}), panel = q.tint("panel", {214, 112, 38}),
                post = q.tint("post", {190, 190, 185});
    const Ring o = {{-hx, -hy}, {hx, -hy}, {hx, hy}, {-hx, hy}};
    lid(s, o, z1 - .06f, true, M_CONCRETE, roof);
    lid(s, o, z0, false, M_CONCRETE, under);
    const std::string open = q.str("panels", "");
    for (int k = 0; k < 4; k++) {
        const vec2 a = o[size_t(k)], b = o[size_t((k + 1) & 3)], d = normalize(b - a), out(d.y, -d.x);
        const float L = length(b - a);
        const vec3 N = s.D(out.x, out.y);
        auto strip = [&](float u0, float u1, float za, float zb, float off, Mat mt, Color c) {
            const vec2 p = a + d * u0 + out * off, e = a + d * u1 + out * off;
            facing(s, s.P(p.x, p.y, za), s.P(e.x, e.y, za), s.P(e.x, e.y, zb), s.P(p.x, p.y, zb), N, mt, c,
                   {u1 - u0, zb - za});
        };
        if (open.find("senw"[k]) == std::string::npos) {
            strip(0, L, z0, z1, 0, M_PLASTER, edge);
            continue;
        }
        strip(0, L, z0, z0 + beam, 0, M_CONCRETE, under);
        strip(0, L, z1 - rim, z1, 0, M_PLASTER, edge);
        const int n = s.fine ? std::max(1, int(L / step + .5f)) : 1;
        for (int i = 0; i < n; i++) {  // sheets one beside the other, each a shade of its own
            const float u0 = L * float(i) / float(n), u1 = L * float(i + 1) / float(n),
                        v = s.fine ? .94f + .1f * hash2(i, k, 17) : 1;
            strip(u0, u1, z0 + beam, z1 - rim, -.06f, M_PLAIN, panel.scale(v));
            if (s.fine) strip(u0 - .018f, u0 + .018f, z0 + beam, z1 - rim, -.045f, M_PLAIN, panel.scale(.68f));
        }
    }
    for (float side : {1.f, -1.f})  // the rim of the roof as seen from above
        s.box(0, side * (hy - .07f), hx, .07f, z1 - .08f, z1, M_STEEL, ZINC, true);
    for (float side : {1.f, -1.f}) s.box(side * (hx - .07f), 0, .07f, hy, z1 - .08f, z1, M_STEEL, ZINC, true);
    const float r = q.num("post_size", .15f);
    for (vec2 p : q.places("posts")) s.box(p.x, p.y, r, r, -.5f, z0, M_CONCRETE, post, false);
}

// A channel of zinc along a line on a roof, with a seam every metre or so, on short legs.
void airDuct(const Site& s, const Notes& q) {
    const std::vector<vec2> way = q.places("path");
    const float w = q.num("width", .9f) / 2, z0 = q.num("up", .3f), h = q.num("height", .55f);
    const Color c = q.tint("colour", ZINC);
    for (size_t i = 0; i + 1 < way.size(); i++) {
        vec2 a = way[i], b = way[i + 1];
        const float L = length(b - a);
        if (L < .05f) continue;
        const vec2 d = (b - a) / L, r = perpL(d) * w;
        if (i) a = a - d * w;  // one piece meets the next in a full corner
        if (i + 2 < way.size()) b = b + d * w;
        const Ring o = {a - r, b - r, b + r, a + r};
        s.solid(o, z0, z0 + h + .003f * float(i & 1), M_STEEL, c, true, true);
        if (!s.fine) continue;
        for (float u = .6f; u < length(b - a) - .2f; u += 1.5f) {
            const vec2 p = a + d * u, x = d * .025f, y = r * (1 + .02f / w);
            s.solid({p - x - y, p + x - y, p + x + y, p - x + y}, z0 - .01f, z0 + h + .025f, M_STEEL, c.scale(.9f),
                    true);
        }
        for (float u = .9f; u < length(b - a); u += 3) {
            const vec2 p = a + d * u;
            for (float e : {-.8f, .8f})
                s.box(p.x + r.x * e, p.y + r.y * e, .025f, .025f, -.05f, z0, M_STEEL, c.scale(.7f), false);
        }
    }
}

// Rows of sloping metal with upright glass between them: light from the north and no sun. Each slope rises to +y.
void sawRoof(const Site& s, const Notes& q) {
    const float hx = q.num("length", 12) / 2, hy = q.num("width", 10) / 2, rise = q.num("height", .75f),
                z0 = q.num("up", .2f);
    const int n = std::max(1, int(q.num("rows", 4)));
    const Color metal = q.tint("colour", {143, 164, 177}), glass(60, 74, 82);
    s.box(0, 0, hx + .12f, hy + .12f, -.3f, z0, M_PLASTER, WHITE, false);
    for (int k = 0; k < n; k++) {
        const float y0 = lerp(-hy, hy, float(k) / float(n)), y1 = lerp(-hy, hy, float(k + 1) / float(n));
        const vec3 A = s.P(hx, y0, z0), B = s.P(hx, y1, z0 + rise), C = s.P(-hx, y1, z0 + rise), D = s.P(-hx, y0, z0);
        facing(s, A, B, C, D, {0, 1, 0}, M_METAL, metal, {y1 - y0, 2 * hx});
        facing(s, s.P(-hx, y1, z0), s.P(hx, y1, z0), B, C, s.D(0, 1), M_PLAIN, glass, {2 * hx, rise});
        for (float e : {-1.f, 1.f}) {
            const uint32_t v = s.m.vert(s.P(e * hx, y0, z0), s.D(e, 0), M_PLASTER, y0, z0, WHITE);
            s.m.vert(s.P(e * hx, y1, z0), s.D(e, 0), M_PLASTER, y1, z0, WHITE);
            s.m.vert(s.P(e * hx, y1, z0 + rise), s.D(e, 0), M_PLASTER, y1, z0 + rise, WHITE);
            s.m.tri(v, v + (e > 0 ? 1 : 2), v + (e > 0 ? 2 : 1));
        }
        if (s.fine)
            s.box(0, y1 - .04f, hx + .03f, .05f, z0 + rise - .01f, z0 + rise + .05f, M_STEEL, metal.scale(1.12f), true);
    }
}

// A machine on a roof: a box of zinc with a grille and, if it has one, a round hood with its mouth to the side.
void airMachine(const Site& s, const Notes& q) {
    const float hx = q.num("length", 2.4f) / 2, hy = q.num("width", 1.3f) / 2, h = q.num("height", 1.3f);
    const Color c = q.tint("colour", ZINC);
    for (float x : {-hx * .8f, hx * .8f}) s.box(x, 0, .05f, hy, 0, .18f, M_STEEL, c.scale(.6f));
    s.box(0, 0, hx, hy, .18f, .18f + h, M_STEEL, c, true, true);
    if (!s.fine) return;
    for (float x : {-hx * .33f, hx * .33f})
        s.box(x, 0, .015f, hy + .012f, .18f, .19f + h, M_STEEL, c.scale(.85f), true);
    for (int k = 0; k < 7; k++)
        s.box(hx * .66f, 0, hx * .26f, hy + .01f, .35f + (h - .3f) * float(k) / 7,
              .35f + (h - .3f) * (float(k) + .55f) / 7, M_PLAIN, c.scale(.45f));
    if (q.on("hood", false)) {
        const float r = q.num("hood_size", .38f);
        s.bar(s.P(-hx * .5f, 0, .18f + h), s.P(-hx * .5f, 0, .18f + h + r * 1.6f), r, r, 14, M_STEEL, c);
        s.bar(s.P(-hx * .5f - r, 0, .18f + h + r * 1.6f), s.P(-hx * .5f + r * 2.2f, 0, .18f + h + r * 1.6f), r, r, 14,
              M_STEEL, c, true);
    }
}

// A turnstile: a slim cabinet of steel with three bars that turn. One walks through along x.
void turnstile(const Site& s, const Notes& q) {
    const Color c = q.tint("colour", {168, 170, 170});
    s.box(-.05f, 0, .12f, .1f, -.05f, .78f, M_STEEL, c);
    s.loft({{-.2f, -.1f}, {.24f, -.1f}, {.24f, .1f}, {-.2f, .1f}}, .78f,
           {{-.2f, -.1f}, {.24f, -.1f}, {.24f, .1f}, {-.2f, .1f}}, .98f, M_STEEL, c, true, true);
    s.box(.02f, 0, .1f, .07f, .98f, .985f, M_PLAIN, Color(30, 32, 34), true);
    for (int k = 0; k < 3; k++) {
        const float a = 2 * PI * float(k) / 3 + PI;  // one level, two hanging
        s.bar(s.P(0, .1f, .86f),
              s.P(.38f * std::sin(a) * .6f, .1f + .2f + .28f * std::max(0.f, -std::cos(a)),
                  .86f - .42f * std::max(0.f, std::cos(a))),
              .02f, .02f, s.fine ? 8 : 4, M_STEEL, Color(150, 152, 152), true);
    }
}

}  // namespace

bool schoolThing(const Site& s, const std::string& model, const GeoFeature* f) {
    const Notes q{f};
    if (model == "passage") passage(s, q);
    else if (model == "air duct") airDuct(s, q);
    else if (model == "saw roof") sawRoof(s, q);
    else if (model == "air machine") airMachine(s, q);
    else if (model == "turnstile") turnstile(s, q);
    else return false;
    return true;
}

}  // namespace vv
