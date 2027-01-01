// What stands on the roofs of a school and between its blocks: channels of zinc for the air, skylights like the teeth
// of a saw, passages on posts with coloured panels, covered ways, sheets on masts, the turnstiles at its gate,
// baskets, steps to sit on and what small children play on. One model serves each; data/traced.geojson says where, how
// long and in which colours. Measured for two schools on the aerial photo of 2025, on street pictures of May 2024 and
// on two press photos taken from the air, see docs/DATA.md.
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

// A flat sheet that hangs from the top of its own mast. Several of them, one beside the other, make a dry way to a
// door.
void mastRoof(const Site& s, const Notes& q) {
    const float hx = q.num("length", 2.9f) / 2, hy = q.num("width", 4.4f) / 2, z = q.num("height", 2.5f),
                top = z + q.num("mast", 1.45f), r = q.num("post_size", .055f);
    const Color sheet = q.tint("colour", {232, 234, 231}), stripe = q.tint("stripe", {58, 122, 82});
    const Ring o = {{-hx, -hy}, {hx, -hy}, {hx, hy}, {-hx, hy}};
    lid(s, o, z + .03f, true, M_PLASTER, sheet);
    lid(s, o, z, false, M_PLASTER, sheet.scale(.92f));
    for (float side : {1.f, -1.f}) {
        s.box(0, side * hy, hx, .025f, z - .04f, z + .05f, M_STEEL, WHITE, true);
        s.box(side * hx, 0, .025f, hy, z - .04f, z + .05f, M_STEEL, WHITE, true);
    }
    s.bar(s.P(0, 0, -.3f), s.P(0, 0, top), r, r * .8f, s.fine ? 10 : 5, M_STEEL, WHITE);
    for (vec2 c : o) s.bar(s.P(0, 0, top - .05f), s.P(c.x, c.y, z + .04f), .008f, .008f, 3, M_STEEL, ZINC);
    if (!s.fine) return;
    const int n = int(z / .05f);  // a green ribbon winds up the post
    for (int k = 0; k < n; k++) {
        auto at = [&](int i) {
            const float a = float(i) * .72f;
            return s.P(std::cos(a) * r * .72f, std::sin(a) * r * .72f, z * float(i) / float(n));
        };
        s.bar(at(k), at(k + 1), r * .42f, r * .42f, 5, M_PLAIN, stripe);
    }
}

// A basket for basketball on one post: the arm, the board and the ring look along x.
void basketPost(const Site& s, const Notes& q) {
    const Color grey = q.tint("colour", {206, 208, 208});
    const int n = s.fine ? 10 : 5;
    s.bar(s.P(0, 0, -.3f), s.P(0, 0, 3.2f), .085f, .075f, n, M_STEEL, grey);
    s.bar(s.P(0, 0, 3.1f), s.P(1.25f, 0, 3.35f), .05f, .05f, n, M_STEEL, grey, true);
    s.box(1.28f, 0, .02f, .9f, 2.9f, 3.95f, M_PLAIN, WHITE, true, true);
    if (!s.fine) return;
    for (int i = 0; i < 14; i++) {
        auto at = [&](int k) {
            const float a = 2 * PI * float(k) / 14;
            return s.P(1.68f + .23f * std::cos(a), .23f * std::sin(a), 3.05f);
        };
        s.bar(at(i), at(i + 1), .012f, .012f, 5, M_STEEL, Color(220, 90, 40));
    }
}

// Swings: two pairs of sloping legs, a beam along y, two seats on chains.
void swings(const Site& s, const Notes& q) {
    const float L = q.num("length", 3.2f) / 2, h = q.num("height", 2.2f);
    const Color wood = q.tint("colour", {206, 124, 66}), dark(52, 54, 58);
    for (float y : {-L, L})
        for (float x : {-.95f, .95f})
            s.bar(s.P(x, y * 1.04f, -.2f), s.P(0, y, h), .06f, .055f, s.fine ? 8 : 4, M_WOOD, wood);
    s.bar(s.P(0, -L, h), s.P(0, L, h), .06f, .06f, s.fine ? 8 : 4, M_WOOD, wood, true);
    if (!s.fine) return;
    for (float y : {-L * .45f, L * .45f}) {
        for (float d : {-.2f, .2f}) s.bar(s.P(0, y + d, .5f), s.P(0, y + d, h), .008f, .008f, 3, M_STEEL, ZINC);
        s.box(0, y, .09f, .21f, .46f, .5f, M_PLAIN, dark, true, true);
    }
}

// A little train to climb on: a barrel for a boiler, a cab, red wheels and a slide down from its end.
void toyTrain(const Site& s, const Notes& q) {
    const Color boiler = q.tint("colour", {226, 160, 44}), cab = q.tint("cab", {38, 48, 78}), red(190, 40, 46),
                blue(44, 104, 178);
    const int n = s.fine ? 16 : 7;
    s.box(.1f, 0, 1.75f, .38f, .3f, .42f, M_PLAIN, cab, true, true);
    s.bar(s.P(.35f, 0, .88f), s.P(1.7f, 0, .88f), .46f, .46f, n, M_PLAIN, boiler, true);
    for (float y : {-.42f, .42f})
        for (float x : {-1.45f, .15f}) s.box(x, y, .05f, .05f, .42f, 1.95f, M_PLAIN, cab);
    s.box(-.65f, 0, .95f, .52f, 1.93f, 2.02f, M_PLAIN, cab, true, true);
    s.box(-.65f, 0, .82f, .44f, .42f, .9f, M_PLAIN, Color(110, 64, 128), true);
    for (float x : {-1.2f, -.5f, .55f, 1.35f})
        for (float y : {-.46f, .46f})
            s.bar(s.P(x, y - .05f, .3f), s.P(x, y + .05f, .3f), .3f, .3f, n, M_PLAIN, red, true);
    const vec3 N = s.D(0, 0) + vec3(0, 1, 0);
    for (int side = 0; side < 2; side++)  // the slide, and its underside
        facing(s, s.P(-1.5f, -.24f, .95f), s.P(-2.9f, -.24f, .15f), s.P(-2.9f, .24f, .15f), s.P(-1.5f, .24f, .95f),
               side ? -N : N, M_PLAIN, blue, {1.6f, .5f});
    for (float y : {-.25f, .25f}) s.bar(s.P(-1.5f, y, 1.05f), s.P(-2.9f, y, .25f), .035f, .035f, 5, M_PLAIN, blue);
}

// A play house for small children, of coloured boards.
void toyHouse(const Site& s, const Notes& q) {
    const Color wall = q.tint("colour", {228, 174, 62}), roof = q.tint("roof", {150, 156, 158}),
                door = q.tint("door", {98, 172, 92});
    const float r = .62f, h = 1.05f, top = 1.6f;
    s.box(0, 0, r, r, -.05f, h, M_PLAIN, wall);
    for (float x : {-1.f, 1.f})
        for (float side : {-1.f, 1.f}) {  // gables, and the two halves of the roof, seen from above and from below
            facing(s, s.P(x * r, -r, h), s.P(x * r, r, h), s.P(x * r, 0, top), s.P(x * r, 0, top), s.D(x, 0), M_PLAIN,
                   wall, {1, .5f});
            facing(s, s.P(-.75f, side * .78f, h - .1f), s.P(.75f, side * .78f, h - .1f), s.P(.75f, 0, top + .03f),
                   s.P(-.75f, 0, top + .03f), vec3(0, x, 0), M_PLAIN, roof, {1.5f, .9f});
        }
    if (!s.fine) return;
    s.box(-r - .01f, -.22f, .01f, .2f, 0, .92f, M_PLAIN, Color(62, 54, 46));
    s.box(-r - .03f, .28f, .02f, .2f, 0, .92f, M_PLAIN, door, true);
    s.box(0, -r - .01f, .24f, .01f, .5f, .86f, M_PLAIN, Color(70, 96, 130));
    s.box(0, r + .01f, .24f, .01f, .5f, .86f, M_PLAIN, Color(70, 96, 130));
}

// A pillar of blocks laid one on the other, each smaller than the one below. It stands where the work of an artist
// stands, with the height and the breadth of that work, which itself is not copied.
void blockStack(const Site& s, const Notes& q) {
    const float h = q.num("height", 10), foot = q.num("width", 1.5f) / 2, top = q.num("top", .26f) / 2;
    const int n = std::max(2, int(q.num("count", 8)));
    const Color c = q.tint("colour", {208, 204, 194});
    for (int k = 0; k < n; k++) {
        const float r = lerp(foot, top, float(k) / float(n - 1)), z = h * float(k) / float(n),
                    a = .05f * float(k % 3) - .05f;
        const vec2 x = vec2(std::cos(a), std::sin(a)) * r, y = perpL(x);
        const Ring o = {-x - y, x - y, x + y, -x + y};
        s.solid(o, k ? z + .03f : -.3f, z + h / float(n), M_GRANITE, c.scale(k & 1 ? .95f : 1.02f), true);
        if (k) s.box(0, 0, r * .8f, r * .8f, z - .01f, z + .04f, M_PLAIN, c.scale(.35f));
    }
}

// Broad steps of concrete to sit on beside a yard. They run along y; the lowest begins at x = 0, the others rise
// behind it.
void seatSteps(const Site& s, const Notes& q) {
    const float hy = q.num("length", 20) / 2, rise = q.num("rise", .42f), deep = q.num("tread", .78f) / 2;
    const int n = std::max(1, int(q.num("count", 2)));
    const Color c = q.tint("colour", {188, 188, 184});
    for (int k = 0; k < n; k++)
        s.box(-deep * float(2 * k + 1), 0, deep, hy, -.2f, rise * float(k + 1), M_CONCRETE, c, true);
}

// A goal for handball and five-a-side: posts and bar in red and white, a net behind them. x looks out on the field.
void goal(const Site& s, const Notes& q) {
    const float hw = q.num("width", 3) / 2, H = q.num("height", 2), deep = q.num("depth", 1);
    const Color red = q.tint("colour", {196, 48, 44}), white(236, 236, 232);
    auto banded = [&](vec3 a, vec3 b) {
        const int n = s.fine ? std::max(2, int(length(b - a) / .2f + .5f)) : 1;
        for (int k = 0; k < n; k++)
            s.bar(mix(a, b, float(k) / float(n)), mix(a, b, float(k + 1) / float(n)), .04f, .04f, s.fine ? 8 : 4,
                  M_PLAIN, s.fine && (k & 1) ? red : white);
    };
    for (float y : {-hw, hw}) {
        banded(s.P(0, y, -.05f), s.P(0, y, H));
        s.bar(s.P(0, y, H), s.P(-deep * .7f, y, H - .05f), .018f, .018f, 5, M_STEEL, white);
        s.bar(s.P(-deep * .7f, y, H - .05f), s.P(-deep, y, 0), .018f, .018f, 5, M_STEEL, white);
        s.bar(s.P(-deep, y, .02f), s.P(0, y, .02f), .018f, .018f, 5, M_STEEL, white);
    }
    banded(s.P(0, -hw, H), s.P(0, hw, H));
    s.bar(s.P(-deep, -hw, .02f), s.P(-deep, hw, .02f), .018f, .018f, 5, M_STEEL, white);
    const Color net = Color(226, 228, 224).withA(255);
    const vec3 a = s.P(-deep, -hw, 0), b = s.P(-deep, hw, 0), c = s.P(-deep * .7f, hw, H - .05f),
               d = s.P(-deep * .7f, -hw, H - .05f);
    s.m.quad(a, b, c, d, s.D(1, 0), M_FENCE, net, {0, 0}, {2 * hw, H});
    s.m.quad(d, c, s.P(0, hw, H), s.P(0, -hw, H), {0, 1, 0}, M_FENCE, net, {0, 0}, {2 * hw, deep * .7f});
}

// Ropes to climb on: a mast in the middle, and round it a net of eight ropes held together by rings.
void climbingNet(const Site& s, const Notes& q) {
    const float R = q.num("width", 4.2f) / 2, H = q.num("height", 2.9f);
    const Color rope = q.tint("colour", {186, 48, 44}), mast = q.tint("post", {92, 96, 98});
    s.bar(s.P(0, 0, -.2f), s.P(0, 0, H + .1f), .06f, .05f, s.fine ? 10 : 5, M_STEEL, mast, true);
    const int n = 8, m = s.fine ? 5 : 2;
    auto at = [&](int k, float t) {  // the ropes hang through a little
        const float a = 2 * PI * float(k) / float(n), r = R * std::pow(t, 1.25f);
        return s.P(r * std::cos(a), r * std::sin(a), H * (1 - t) + .03f);
    };
    for (int k = 0; k < n; k++)
        for (int i = 0; i < m; i++) {
            const float t = float(i) / float(m), u = float(i + 1) / float(m);
            s.bar(at(k, t), at(k, u), .014f, .014f, 4, M_CLOTH, rope);
            if (i) s.bar(at(k, t), at(k + 1, t), .012f, .012f, 4, M_CLOTH, rope);
        }
}

// A chute of coloured plastic from a small platform; x is the way down.
void toySlide(const Site& s, const Notes& q) {
    const float L = q.num("length", 2.6f), H = q.num("height", 1.35f), w = .24f;
    const Color c = q.tint("colour", {112, 200, 60}), post = q.tint("post", {92, 96, 98});
    for (float y : {-.34f, .34f})
        for (float x : {-.75f, -.05f}) s.bar(s.P(x, y, -.1f), s.P(x, y, H + .75f), .03f, .03f, 6, M_STEEL, post, true);
    s.box(-.4f, 0, .38f, .36f, H - .05f, H, M_WOOD, Color(150, 120, 90), true, true);
    for (int k = 1; k < 5; k++)
        s.box(-.95f + .04f * float(k), 0, .04f, .3f, H * float(k) / 5 - .03f, H * float(k) / 5, M_STEEL, post, true,
              true);
    const int n = s.fine ? 10 : 4;
    auto at = [&](float t) { return vec2(t * L, H * (1 - t) * (1 - .35f * t) + .22f * t); };
    for (int k = 0; k < n; k++) {
        const vec2 a = at(float(k) / float(n)), b = at(float(k + 1) / float(n)), d = normalize(b - a);
        const vec3 N = s.D(-d.y, 0, d.x);
        for (float o : {0.f, -.03f})
            facing(s, s.P(a.x, -w, a.y + o), s.P(a.x, w, a.y + o), s.P(b.x, w, b.y + o), s.P(b.x, -w, b.y + o),
                   o < 0 ? -N : N, M_PLAIN, c.scale(o < 0 ? .7f : 1.f), {2 * w, .3f});
        for (float y : {-w, w})
            for (float way : {1.f, -1.f})
                facing(s, s.P(a.x, y, a.y - .03f), s.P(b.x, y, b.y - .03f), s.P(b.x, y, b.y + .16f),
                       s.P(a.x, y, a.y + .16f), s.D(0, way), M_PLAIN, c.scale(.9f), {.3f, .2f});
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
    else if (model == "mast roof") mastRoof(s, q);
    else if (model == "basket post") basketPost(s, q);
    else if (model == "swings") swings(s, q);
    else if (model == "toy train") toyTrain(s, q);
    else if (model == "toy house") toyHouse(s, q);
    else if (model == "block stack") blockStack(s, q);
    else if (model == "seat steps") seatSteps(s, q);
    else if (model == "climbing net") climbingNet(s, q);
    else if (model == "goal") goal(s, q);
    else if (model == "toy slide") toySlide(s, q);
    else return false;
    return true;
}

}  // namespace vv
