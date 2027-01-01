// What stands before a hospital and at the way into its car parks: barriers with a striped arm, the porter's room of
// glass, a board high up on leaning posts, the board that says whether there is room, a bust on its stone, a lantern on
// a post. One model serves each; data/traced.geojson says where, how large, with which words and in which colours.
// Measured for the Misericórdia on street pictures of May 2024 and June 2026, see docs/DATA.md.
#include "told.h"

namespace vv {
namespace {

const Color WHITE(234, 235, 231), RED(204, 54, 46), ZINC(150, 154, 156), BLUE(38, 78, 158);

void sheet(const Site& s, float x, float y0, float y1, float z0, float z1, Color c, Mat mt = M_PLAIN) {
    const float way = x < 0 ? -1.f : 1.f;  // a flat piece on the front of a board, or with x < 0 on its back
    facing(s, s.P(x, y0, z0), s.P(x, y1, z0), s.P(x, y1, z1), s.P(x, y0, z1), s.D(way, 0), mt, c, {y1 - y0, z1 - z0});
}
// Words with their middle at y on the front (way = 1) or the back (way = -1) of a board; longer ones are set narrower.
void lettered(const Site& s, const std::string& text, float way, float x, float y, float z, float h, float room,
              Color c, const char* font = "Inter-SemiBold-latin.ttf") {
    Mesh none;
    const float w = plainLetters(none, text, {0, 0, 0}, {1, 0, 0}, {0, 1, 0}, h, c, 0, 0, font),
                k = std::min(1.f, room / std::max(w, .01f));
    plainLetters(s.m, text, s.P(x * way, y * way - way * w * k / 2, z), s.D(0, way) * k, {0, 1, 0}, h, c, 0, 0, font);
}

// A cabinet with an arm across the way in, striped red and white. x looks to the cars that come, the arm runs to the
// side y > 0, or to y < 0 with a negative `length`; `open` lifts it by so many degrees.
void armBarrier(const Site& s, const Notes& q) {
    const float L = q.num("length", 3.4f), way = L < 0 ? -1.f : 1.f, far = std::fabs(L), h = q.num("height", 1.05f),
                up = q.num("open", 0) * PI / 180;
    const Color body = q.tint("colour", {70, 75, 79});
    s.box(0, 0, .24f, .24f, -.1f, .05f, M_CONCRETE, Color(170, 168, 160), true);
    s.box(0, 0, .17f, .16f, .05f, h, M_STEEL, body, true);
    s.box(0, 0, .18f, .17f, h, h + .03f, M_STEEL, body.scale(.8f), true, true);
    if (q.on("bare", false)) return;
    const int n = std::max(2, int(far / .5f + .5f));
    auto at = [&](float t) {
        return s.P(.22f, way * (-.2f + t * (far + .2f) * std::cos(up)), h - .14f + t * (far + .2f) * std::sin(up));
    };
    if (!s.fine) return s.bar(at(0), at(1), .035f, .03f, 4, M_STEEL, mix(WHITE, RED, .4f));
    for (int k = 0; k < n; k++)
        s.bar(at(float(k) / float(n)), at(float(k + 1) / float(n)), .04f, .04f, 6, M_STEEL, k & 1 ? RED : WHITE,
              k == n - 1);
}

// The porter's room: panes between frames of grey steel over a closed base, with a flat roof.
void glassBooth(const Site& s, const Notes& q) {
    const float a = q.num("depth", 1.2f) / 2, b = q.num("width", 1.7f) / 2, h = q.num("height", 2.5f),
                mid = q.num("rail", 1.2f);
    const Color frame = q.tint("colour", {122, 128, 130}), glass(150, 190, 184, 88);
    s.box(0, 0, a, b, -.2f, .08f, M_STEEL, frame.scale(.8f), true);
    s.box(0, 0, a + .04f, b + .04f, h - .1f, h, M_STEEL, frame, true, true);
    for (float x : {-a + .05f, a - .05f})
        for (float y : {-b + .05f, b - .05f}) s.box(x, y, .05f, .05f, .08f, h - .1f, M_STEEL, frame, false);
    for (float z : {.08f, mid}) {
        for (float x : {-a + .05f, a - .05f}) s.box(x, 0, .045f, b - .1f, z, z + .1f, M_STEEL, frame, true, true);
        for (float y : {-b + .05f, b - .05f}) s.box(0, y, a - .1f, .045f, z, z + .1f, M_STEEL, frame, true, true);
    }
    for (auto [z0, z1] : {std::pair{.18f, mid}, std::pair{mid + .1f, h - .1f}})
        for (float way : {1.f, -1.f}) {
            facing(s, s.P(way * (a - .05f), -b + .1f, z0), s.P(way * (a - .05f), b - .1f, z0),
                   s.P(way * (a - .05f), b - .1f, z1), s.P(way * (a - .05f), -b + .1f, z1), s.D(way, 0), M_RAIL, glass,
                   {2 * b - .2f, z1 - z0});
            facing(s, s.P(-a + .1f, way * (b - .05f), z0), s.P(a - .1f, way * (b - .05f), z0),
                   s.P(a - .1f, way * (b - .05f), z1), s.P(-a + .1f, way * (b - .05f), z1), s.D(0, way), M_RAIL, glass,
                   {2 * a - .2f, z1 - z0});
        }
    if (!s.fine) return;
    s.box(-a * .3f, 0, a * .35f, b * .7f, .7f, .75f, M_WOOD, Color(196, 190, 178), true, true);  // a desk and a chair
    s.box(a * .35f, b * .1f, .2f, .2f, .42f, .47f, M_PLAIN, Color(90, 190, 190), true, true);
    s.box(a * .5f, b * .1f, .03f, .2f, .47f, .85f, M_PLAIN, Color(90, 190, 190), true);
}

// A board high up on thin posts that all lean the same way, like blades of grass. The words, a line each, stand on
// both sides: `text` holds them between semicolons, `inks` their colours. A strip with loaves of our own at one end.
void leaningBoard(const Site& s, const Notes& q) {
    const float W = q.num("width", 2.5f) / 2, H = q.num("tall", 1.5f), low = q.num("low", 3.3f),
                top = q.num("height", 5.2f), lean = q.num("lean", 1.0f), strip = q.num("strip", .6f);
    const Color board = q.tint("colour", {44, 52, 66}), post = q.tint("post", {44, 72, 166});
    const int n = std::max(1, int(q.num("count", 3)));
    for (int k = 0; k < n; k++) {
        const float y = (float(k) - float(n - 1) / 2) * .3f;
        s.bar(s.P(0, y + lean * .3f, -.3f), s.P(0, y - lean * .7f, top), .05f, .05f, s.fine ? 10 : 5, M_STEEL, post,
              true);
    }
    s.box(0, 0, .13f, W, low, low + H, M_STEEL, board, true, true);
    const auto lines = words(q.str("text", ""), ';'), inks = words(q.str("inks", "#f2f2ee"), ' ');
    std::vector<float> tall = q.list("sizes");
    const float mid = strip / 2, room = 2 * W - strip - .2f;
    for (float way : {1.f, -1.f}) {
        if (strip > .05f) {  // a picture of our own: loaves in a basket
            const float y0 = way > 0 ? -W + .02f : W - strip, y1 = y0 + strip - .02f;
            sheet(s, .133f * way, y0, y1, low + .03f, low + H - .03f, {122, 70, 44});
            Rng g(7);
            for (int k = 0; s.fine && k < 16; k++) {
                const float y = lerp(y0 + .1f, y1 - .1f, g.f()), z = low + lerp(.14f, H - .14f, (float(k) + .5f) / 16),
                            a = g.range(.07f, .1f), t = g.range(-.6f, .6f);
                const Color c = mix(Color(206, 146, 84), Color(238, 200, 150), g.f());
                const uint32_t o = uint32_t(s.m.v.size());
                s.m.vert(s.P(.14f * way, y, z), s.D(way, 0), M_PLAIN, 0, 0, c.scale(1.08f));
                for (int i = 0; i <= 10; i++) {
                    const float u = 2 * PI * float(i) / 10 * way, p = std::cos(u) * a, r = std::sin(u) * a * .62f;
                    s.m.vert(
                        s.P(.136f * way, y + p * std::cos(t) - r * std::sin(t), z + p * std::sin(t) + r * std::cos(t)),
                        s.D(way, 0), M_PLAIN, 0, 0, c);
                }
                for (uint32_t i = 1; i <= 10; i++) s.m.tri(o, o + i, o + i + 1);
            }
        }
        float z = low + H - .1f;
        for (size_t k = 0; k < lines.size(); k++) {
            const float h = k < tall.size() ? tall[k] : .3f;
            Color ink(242, 242, 238);
            if (k < inks.size()) isColour(inks[k], ink);
            z -= h;
            lettered(s, lines[k], way, .134f, mid, z, h, room, ink);
            z -= h * .36f + .04f;
        }
    }
}

// The board at the way into a car park that says whether there is room: a P over two lines, each with a light; read
// from both sides. `disc` hangs a round white board under it.
void roomBoard(const Site& s, const Notes& q) {
    const float low = q.num("low", 2.0f), W = q.num("width", .92f) / 2, H = q.num("tall", 1.05f), k = H / 1.05f,
                off = q.num("aside", 1) * (W + .1f);
    s.box(off ? -.1f : 0, -off, .05f, .05f, -.2f, off ? low + H + .1f : low + .1f, M_STEEL, ZINC, true);
    s.box(0, 0, .07f, W, low, low + H, M_STEEL, BLUE, true, true);
    const auto lines = words(q.str("text", ""), ';');
    for (float way : {1.f, -1.f}) {
        sheet(s, .072f * way, -W + .02f, W - .02f, low + .02f, low + H - .02f, {226, 230, 232});
        sheet(s, .074f * way, -W + .035f, W - .035f, low + .035f, low + H - .035f, BLUE);
        lettered(s, "P", way, .077f, 0, low + .5f * k, .4f * k, W, WHITE);
        for (size_t i = 0; i < 2; i++) {
            const float z = low + (.25f - .2f * float(i)) * k;
            sheet(s, .076f * way, -W + .05f, W - .05f, z + .175f * k, z + .183f * k, WHITE);
            if (i < lines.size()) lettered(s, lines[i], way, .077f, -.1f, z, .1f * k, W * 1.2f, WHITE);
            const float y0 = way > 0 ? W - .22f : -W + .06f;
            sheet(s, .077f * way, y0, y0 + .16f, z - .02f, z + .14f * k, {22, 24, 26});
            if (s.fine)
                sheet(s, .079f * way, y0 + .03f, y0 + .13f, z + .01f, z + .11f * k,
                      i ? Color(58, 190, 96) : Color(96, 30, 28));
        }
        if (!q.on("disc", false)) continue;
        const vec3 N = s.D(way, 0), o = s.P(.05f * way, 0, low - .42f);
        s.m.tube(o, o + N * .02f, .33f, .33f, s.fine ? 28 : 10, M_STEEL, {206, 210, 206}, true);
        s.m.tube(o + N * .021f, o + N * .024f, .24f, .24f, s.fine ? 24 : 8, M_PLAIN, {240, 240, 236}, true);
    }
}

// A black lantern with four panes and a pointed hood on a slender post.
void postLantern(const Site& s, const Notes& q) {
    const float H = q.num("height", 3.4f), z = H - .74f;
    const Color iron = q.tint("colour", {30, 32, 34});
    const int n = s.fine ? 14 : 6;
    s.turned(0, 0,
             {{.1f, -.1f},
              {.1f, .1f},
              {.075f, .16f},
              {.07f, .55f},
              {.085f, .6f},
              {.05f, .68f},
              {.036f, z - .12f},
              {.06f, z - .08f},
              {.03f, z}},
             n, M_STEEL, iron);
    auto ring = [&](float a, float up) {
        return std::array<vec3, 4>{s.P(a, -a, up), s.P(a, a, up), s.P(-a, a, up), s.P(-a, -a, up)};
    };
    const auto low = ring(.09f, z + .02f), high = ring(.165f, z + .46f), eave = ring(.2f, z + .46f),
               neck = ring(.05f, z + .64f);
    for (size_t k = 0; k < 4; k++) {
        const size_t e = (k + 1) & 3;
        const vec3 out = normalize(cross(low[e] - low[k], high[k] - low[k]));
        s.m.quad(low[k], low[e], high[e], high[k], out, M_LAMP, Color(206, 204, 190), {0, 0}, {1, 1});
        s.m.quad(eave[k], eave[e], neck[e], neck[k], normalize(cross(eave[e] - eave[k], neck[k] - eave[k])), M_STEEL,
                 iron, {0, 0}, {.3f, .2f});
        s.bar(low[k], high[k], .011f, .011f, 5, M_STEEL, iron);
        s.bar(high[k], high[e], .013f, .013f, 5, M_STEEL, iron);
        s.bar(low[k], low[e], .013f, .013f, 5, M_STEEL, iron);
    }
    s.turned(0, 0, {{.06f, z + .62f}, {.075f, z + .67f}, {.03f, z + .7f}, {.035f, z + .74f}, {0, z + .82f}}, n, M_STEEL,
             iron);
}

// A wooden pole that carries wires, with a short arm across its top and the insulators on it.
void woodPole(const Site& s, const Notes& q) {
    const float H = q.num("height", 7.5f), arm = q.num("arm", .9f) / 2;
    const Color wood = q.tint("colour", {150, 122, 98});
    s.bar(s.P(0, 0, -.2f), s.P(0, 0, H), .14f, .095f, s.fine ? 12 : 6, M_WOOD, wood, true);
    s.box(.12f, 0, .035f, arm, H - .32f, H - .24f, M_STEEL, {176, 180, 180}, true, true);
    for (float y : {-arm + .05f, -arm * .2f, arm - .05f})
        s.bar(s.P(.12f, y, H - .24f), s.P(.12f, y, H - .1f), .028f, .02f, 6, M_PLAIN, {226, 226, 220}, true);
}

// The head and shoulders of a man in dark bronze on a low wide stone: nobody's features, only the size and the place.
void bust(const Site& s, const Notes& q) {
    const float base = q.num("base", .55f), k0 = q.num("size", 1);
    const Color stone = q.tint("stone", {186, 182, 170}), bronze = q.tint("colour", {86, 84, 70});
    s.box(0, 0, .38f * k0, .5f * k0, -.3f, base * .6f, M_GRANITE, stone.scale(.94f), true);
    s.box(0, 0, .3f * k0, .4f * k0, base * .6f, base, M_GRANITE, stone, true);
    // height, middle, half depth and half width of its cross-sections, from the cut of the chest up to the crown
    static const float L[][4] = {{0, 0, .33f, .37f},         {.09f, 0, .345f, .385f},    {.2f, -.01f, .3f, .36f},
                                 {.28f, -.02f, .21f, .25f},  {.33f, -.01f, .15f, .165f}, {.4f, .005f, .14f, .145f},
                                 {.46f, .03f, .17f, .15f},   {.55f, .03f, .195f, .165f}, {.66f, .02f, .2f, .172f},
                                 {.76f, .01f, .185f, .155f}, {.83f, 0, .125f, .105f},    {.865f, 0, .012f, .012f}};
    const int n = s.fine ? 40 : 10, K = s.fine ? 44 : 11;
    auto near = [](float a, float b, float w) { return std::exp(-(a - b) * (a - b) / (w * w)); };
    auto at = [&](int i, int k) {
        const float z = L[std::size(L) - 1][0] * std::sqrt(float(k) / float(K)) * (k < K ? .998f : 1.f),
                    a = 2 * PI * float(i) / float(n), side = std::fabs(std::remainder(a, 2 * PI));
        size_t j = 0;
        while (j + 2 < std::size(L) && z > L[j + 1][0]) j++;
        const float e = (z - L[j][0]) / (L[j + 1][0] - L[j][0]), t = e * e * (3 - 2 * e);
        auto mixed = [&](size_t c) { return lerp(L[j][c], L[j + 1][c], t); };
        const float swell = .055f * near(side, 0, .17f) * near(z, .575f, .035f)  // nose, brow, eyes, mouth, chin, ears
                            + .016f * near(side, .3f, .4f) * near(z, .655f, .02f) -
                            .022f * near(side, .36f, .17f) * near(z, .625f, .022f) -
                            .01f * near(side, 0, .32f) * near(z, .518f, .008f) +
                            .02f * near(side, 0, .35f) * near(z, .47f, .025f) +
                            .035f * near(side, PI * .53f, .1f) * near(z, .59f, .04f);
        return s.P((mixed(1) + (mixed(2) + swell) * std::cos(a)) * k0, (mixed(3) + swell) * std::sin(a) * k0,
                   base + z * k0);
    };
    const uint32_t first = uint32_t(s.m.v.size());
    for (int k = 0; k <= K; k++)
        for (int i = 0; i <= n; i++) {
            const vec3 up = at(i, std::min(k + 1, K)) - at(i, std::max(k - 1, 0)), round = at(i + 1, k) - at(i - 1, k);
            const vec3 N = k == K ? vec3(0, 1, 0) : normalize(cross(round, up));
            s.m.vert(at(i, k), N, M_BRONZE, float(i) * .06f, float(k) * .03f, bronze);
        }
    for (int k = 0; k < K; k++)
        for (int i = 0; i < n; i++) {
            const uint32_t a = first + uint32_t(k * (n + 1) + i), b = a + uint32_t(n + 1);
            s.m.tri(a, a + 1, b + 1), s.m.tri(a, b + 1, b);
        }
}

}  // namespace

bool forecourtThing(const Site& s, const std::string& model, const GeoFeature* f) {
    const Notes q{f};
    if (model == "arm barrier") armBarrier(s, q);
    else if (model == "glass booth") glassBooth(s, q);
    else if (model == "leaning board") leaningBoard(s, q);
    else if (model == "room board") roomBoard(s, q);
    else if (model == "bust") bust(s, q);
    else if (model == "post lantern") postLantern(s, q);
    else if (model == "wood pole") woodPole(s, q);
    else return false;
    return true;
}

}  // namespace vv
