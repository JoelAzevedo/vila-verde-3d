#include "shopfit.h"
#include "facade.h"

namespace vv {

namespace {
const Color WOOD(146, 108, 72), DARK(52, 44, 40), CHROME(176, 180, 182), CREAM(238, 232, 220), PAPER(236, 234, 228);

Color shade(Color c, float k) { return c.scale(k); }
// A box; the faces that nobody sees from the street are left out.
void block(const Room& r, float u0, float u1, float z0, float z1, float a, float b, Color c, float share = 1) {
    if (a > b) std::swap(a, b);
    const Color f = r.lit(c, b, share), s0 = r.lit(shade(c, .92f), b, share), s1 = r.lit(shade(c, .92f), a, share);
    r.m.quad(r.P(u0, z0, b), r.P(u1, z0, b), r.P(u1, z1, b), r.P(u0, z1, b), r.n, M_INSIDE, f, {0, 0}, {1, 1});
    r.m.quad(r.P(u0, z0, a), r.P(u0, z0, b), r.P(u0, z1, b), r.P(u0, z1, a), -r.d, M_INSIDE, s0, {0, 0}, {1, 1});
    r.m.quad(r.P(u1, z0, b), r.P(u1, z0, a), r.P(u1, z1, a), r.P(u1, z1, b), r.d, M_INSIDE, s0, {0, 0}, {1, 1});
    r.m.quad(r.P(u0, z1, b), r.P(u1, z1, b), r.P(u1, z1, a), r.P(u0, z1, a), {0, 1, 0}, M_INSIDE,
             r.lit(shade(c, 1.06f), b, share), {0, 0}, {1, 1});
    if (z0 > r.z0 + 1.2f)
        r.m.quad(r.P(u0, z0, a), r.P(u1, z0, a), r.P(u1, z0, b), r.P(u0, z0, b), {0, -1, 0}, M_INSIDE, s1, {0, 0},
                 {1, 1});
}
void rod(const Room& r, vec3 a, vec3 b, float ra, float rb, float out, Color c, int n = 6) {
    r.m.tube(a, b, ra, rb, n, M_INSIDE, r.lit(c, out));
}
// Turned, but flattened and with folds: `line` gives half the width and the height from below upwards, `deep` how thick
// it is for its width, `folds` how many go round it and `much` how deep they are at each height.
struct Ringed {
    float w, z, deep, much, shift;
};
void sewn(const Room& r, float u, float out, float z, float turn, const std::vector<Ringed>& line, int folds, Color c,
          int n, int from = 0) {
    const float ct = std::cos(turn), st = std::sin(turn);
    auto point = [&](const Ringed& g, int j) {
        const float a = 2 * PI * float(j) / float(n),
                    f = 1 + g.much * std::cos(a * float(folds)) +
                        g.much * .6f * std::sin(a * float(folds * 2 + 1) + 1.3f),
                    x = g.w * f * std::cos(a), y = g.w * g.deep * f * std::sin(a) + g.shift;
        return r.P(u + x * ct - y * st, z + g.z, out + x * st + y * ct);
    };
    const uint32_t k = uint32_t(r.m.v.size());
    const int h = int(line.size());
    for (int i = from; i < h; i++)
        for (int j = 0; j <= n; j++) {
            const vec3 up = point(line[size_t(std::min(i + 1, h - 1))], j) - point(line[size_t(std::max(i - 1, 0))], j),
                       round = point(line[size_t(i)], j + 1) - point(line[size_t(i)], j - 1);
            vec3 no = cross(up, round);
            const vec3 mid = r.P(u, z + line[size_t(i)].z, out), p = point(line[size_t(i)], j);
            if (dot(no, p - mid) < 0) no = -no;
            const float f = .5f + .5f * std::cos(2 * PI * float(j) / float(n) * float(folds));
            r.m.vert(p, normalize(no + vec3(0, 1e-5f, 0)), M_INSIDE, 0, 0,
                     r.lit(shade(c, 1 - std::min(.4f, line[size_t(i)].much * 5) * (1 - f)), out));
        }
    for (int i = 0; i + 1 < h - from; i++)
        for (int j = 0; j < n; j++) {
            const uint32_t a = k + uint32_t(i * (n + 1) + j), b = a + uint32_t(n + 1);
            r.m.tri(a, a + 1, b + 1);
            r.m.tri(a, b + 1, b);
            r.m.tri(a, b + 1, a + 1);  // seen from the other side as well: which one is outside depends on the turn
            r.m.tri(a, b, b + 1);
        }
}
void flat(const Room& r, float u0, float u1, float z0, float z1, float out, Color c, float share = 1) {
    r.m.quad(r.P(u0, z0, out), r.P(u1, z0, out), r.P(u1, z1, out), r.P(u0, z1, out), r.n, M_INSIDE,
             r.lit(c, out, share), {0, 0}, {1, 1});
}
Color of(const std::vector<Color>& c, float dice) { return c[std::min(c.size() - 1, size_t(dice * float(c.size())))]; }
const std::vector<Color> CLOTHS = {{44, 52, 70}, {70, 74, 80},  {126, 48, 52},   {186, 172, 146},
                                   {38, 40, 44}, {88, 104, 92}, {196, 190, 182}, {122, 92, 70}};
const std::vector<Color> BRIGHT = {{206, 92, 76},   {92, 142, 176},  {226, 196, 96}, {128, 168, 118},
                                   {226, 160, 170}, {236, 232, 222}, {104, 96, 150}};
// what stands on the shelves of a shop: more paper, tin and wood than colour
const std::vector<Color> WARES = {{226, 222, 210}, {188, 62, 52},   {198, 196, 190}, {82, 112, 146},
                                  {150, 116, 84},  {222, 186, 92},  {66, 70, 76},    {232, 230, 224},
                                  {104, 138, 96},  {206, 178, 144}, {128, 130, 134}, {214, 206, 184}};
}  // namespace

Color Room::lit(Color c, float out, float share) const {
    const float deep = std::max(0.f, glass - out);
    const float lamps = std::min(.8f, .07f * light);  // the daylight fades within two or three metres
    return c.withA(clampv(int(255 * share * (lamps + (1 - lamps) * std::exp(-deep * 1.25f))), 0, 255));
}
float Room::dice(int a, int b) const { return h01(seed, 401 + a, b); }

void bare(const Room& r) {
    const float f = r.glass - .012f;
    const int n = 4;  // strips, so that it grows darker towards the rear
    for (int k = 0; k < n; k++) {
        const float a = lerp(f, r.back, float(k) / n), b = lerp(f, r.back, float(k + 1) / n);
        auto strip = [&](vec3 p, vec3 q, vec3 s, vec3 t, vec3 no, Color c,
                         float share) {  // p and q nearer to the street
            const Color ca = r.lit(c, a, share), cb = r.lit(c, b, share);
            const uint32_t i = r.m.vert(p, no, M_INSIDE, 0, 0, ca);
            r.m.vert(q, no, M_INSIDE, 0, 0, ca), r.m.vert(s, no, M_INSIDE, 0, 0, cb),
                r.m.vert(t, no, M_INSIDE, 0, 0, cb);
            r.m.tri(i, i + 1, i + 2), r.m.tri(i, i + 2, i + 3);
        };
        if (r.level) {
            strip(r.P(r.u0, r.z0, a), r.P(r.u1, r.z0, a), r.P(r.u1, r.z0, b), r.P(r.u0, r.z0, b), {0, 1, 0}, r.floor,
                  .7f);
            strip(r.P(r.u1, r.z1, a), r.P(r.u0, r.z1, a), r.P(r.u0, r.z1, b), r.P(r.u1, r.z1, b), {0, -1, 0}, r.ceiling,
                  .5f);
        }
        if (r.left)
            strip(r.P(r.u0, r.z1, a), r.P(r.u0, r.z0, a), r.P(r.u0, r.z0, b), r.P(r.u0, r.z1, b), r.d, r.wall, .6f);
        if (r.right)
            strip(r.P(r.u1, r.z0, a), r.P(r.u1, r.z1, a), r.P(r.u1, r.z1, b), r.P(r.u1, r.z0, b), -r.d, r.wall, .6f);
    }
    flat(r, r.u0, r.u1, r.z0, r.z1, r.back, r.wall);
}

void gown(const Room& r, float u, float out, float z, float h, Color c, float train) {
    const float k = h / 1.62f, w = k;
    // the skirt falls in folds from the waist to the floor and runs out behind
    std::vector<Ringed> skirt;
    const float at[][3] = {{.62f, .0f, .05f},  {.6f, .06f, .048f},    {.53f, .22f, .045f},
                           {.44f, .42f, .04f}, {.35f, .62f, .034f},   {.27f, .8f, .026f},
                           {.2f, .94f, .016f}, {.142f, 1.05f, .004f}, {.128f, 1.1f, 0}};
    for (auto& a : at)
        skirt.push_back({a[0] * w, a[1] * k, .92f, a[2] * 1.3f, -(train * (1 - a[1] / 1.1f) * (1 - a[1] / 1.1f))});
    sewn(r, u, out, z, 0, skirt, 11, c, 44);
    // bodice, up to a neckline that leaves the shoulders free
    sewn(r, u, out, z, 0,
         {{.128f * w, 1.1f * k, .78f, 0, 0},
          {.14f * w, 1.18f * k, .78f, 0, 0},
          {.168f * w, 1.28f * k, .8f, 0, .012f * w},
          {.162f * w, 1.34f * k, .74f, 0, .01f * w}},
         1, shade(c, .97f), 20);
    const Color skin(222, 214, 202);
    sewn(r, u, out, z, 0,
         {{.158f * w, 1.335f * k, .72f, 0, .008f * w},
          {.172f * w, 1.41f * k, .6f, 0, 0},
          {.13f * w, 1.455f * k, .58f, 0, 0},
          {.056f * w, 1.49f * k, .95f, 0, 0},
          {.05f * w, 1.56f * k, 1, 0, 0},
          {.03f * w, 1.6f * k, 1, 0, 0},
          {.004f, 1.62f * k, 1, 0, 0}},
         1, skin, 16);
}
void suit(const Room& r, float u, float out, float z, float h, Color cloth, Color shirt, float turn) {
    const float k = h / 1.72f, ct = std::cos(turn), st = std::sin(turn);
    auto Q = [&](float x, float y, float up) {
        return r.P(u + (x * ct - y * st) * k, z + up * k, out + (x * st + y * ct) * k);
    };
    for (float s : {-1.f, 1.f}) {
        rod(r, Q(s * .085f, 0, .05f), Q(s * .08f, 0, .48f), .062f * k, .07f * k, out, shade(cloth, .94f), 8);
        rod(r, Q(s * .08f, 0, .48f), Q(s * .07f, 0, .88f), .07f * k, .095f * k, out, shade(cloth, .97f), 8);
        rod(r, Q(s * .09f, .02f, .03f), Q(s * .1f, .17f, .03f), .042f * k, .034f * k, out, {40, 30, 26}, 6);
        rod(r, Q(s * .235f, 0, 1.4f), Q(s * .27f, .02f, 1.13f), .058f * k, .05f * k, out, cloth, 8);
        rod(r, Q(s * .27f, .02f, 1.13f), Q(s * .255f, .06f, .86f), .05f * k, .042f * k, out, shade(cloth, .96f), 8);
    }
    sewn(r, u, out, z, turn,
         {{.2f * k, .8f * k, .62f, 0, 0},
          {.19f * k, .95f * k, .62f, 0, 0},
          {.175f * k, 1.08f * k, .62f, 0, 0},
          {.2f * k, 1.26f * k, .6f, 0, 0},
          {.225f * k, 1.4f * k, .52f, 0, 0},
          {.17f * k, 1.47f * k, .5f, 0, 0},
          {.07f * k, 1.5f * k, .9f, 0, 0}},
         1, cloth, 20);
    // shirt, tie and lapels
    auto patch = [&](vec3 a, vec3 b, vec3 c, Color col) {
        const uint32_t i = r.m.vert(a, r.n, M_INSIDE, 0, 0, r.lit(col, out));
        r.m.vert(b, r.n, M_INSIDE, 0, 0, r.lit(col, out)), r.m.vert(c, r.n, M_INSIDE, 0, 0, r.lit(col, out));
        r.m.tri(i, i + 1, i + 2), r.m.tri(i, i + 2, i + 1);
    };
    patch(Q(0, .128f, 1.12f), Q(.058f, .118f, 1.47f), Q(-.058f, .118f, 1.47f), shirt);
    patch(Q(0, .131f, 1.14f), Q(.016f, .124f, 1.46f), Q(-.016f, .124f, 1.46f), shade(cloth, .6f));
    rod(r, Q(0, 0, 1.49f), Q(0, 0, 1.6f), .05f * k, .046f * k, out, {226, 220, 210}, 10);
}
void frock(const Room& r, float u, float out, float z, float h, Color top, Color skirt) {
    const float k = h / 1.55f;
    const Color skin(224, 214, 200);
    for (float s : {-1.f, 1.f})
        rod(r, r.P(u + s * .06f * k, z + .02f, out), r.P(u + s * .055f * k, z + .62f * k, out), .034f * k, .052f * k,
            out, skin, 6);
    sewn(r, u, out, z, 0,
         {{.27f * k, .5f * k, .8f, .05f, 0},
          {.22f * k, .7f * k, .8f, .035f, 0},
          {.15f * k, .92f * k, .78f, .01f, 0},
          {.115f * k, 1.02f * k, .78f, 0, 0}},
         9, skirt, 28);
    sewn(r, u, out, z, 0,
         {{.116f * k, 1.02f * k, .78f, 0, 0},
          {.145f * k, 1.18f * k, .72f, 0, 0},
          {.165f * k, 1.31f * k, .56f, 0, 0},
          {.06f * k, 1.38f * k, .9f, 0, 0}},
         1, top, 16);
    for (float s : {-1.f, 1.f})
        rod(r, r.P(u + s * .16f * k, z + 1.3f * k, out), r.P(u + s * .2f * k, z + .98f * k, out + .02f), .036f * k,
            .024f * k, out, skin, 6);
    rod(r, r.P(u, z + 1.37f * k, out), r.P(u, z + 1.45f * k, out), .036f * k, .034f * k, out, skin, 8);
    sewn(r, u, out, z, 0,
         {{.03f * k, 1.43f * k, 1, 0, 0},
          {.072f * k, 1.5f * k, 1.15f, 0, 0},
          {.078f * k, 1.57f * k, 1.15f, 0, 0},
          {.05f * k, 1.64f * k, 1.1f, 0, 0},
          {.004f, 1.66f * k, 1, 0, 0}},
         1, skin, 12);
}
void table(const Room& r, float u, float out, float z, Color top, bool round, bool laid) {
    if (round) {
        rod(r, r.P(u, z, out), r.P(u, z + .72f, out), .03f, .025f, out, DARK, 6);
        r.m.tube(r.P(u, z + .72f, out), r.P(u, z + .745f, out), .34f, .34f, 18, M_INSIDE, r.lit(top, out), true);
        r.m.tube(r.P(u, z, out), r.P(u, z + .02f, out), .2f, .19f, 12, M_INSIDE, r.lit(DARK, out), true);
    } else {
        block(r, u - .38f, u + .38f, z + .7f, z + .745f, out - .38f, out + .38f, top);
        for (float a : {-.34f, .34f})
            for (float b : {-.34f, .34f})
                rod(r, r.P(u + a, z, out + b), r.P(u + a, z + .7f, out + b), .02f, .022f, out, DARK, 4);
        if (laid) block(r, u - .39f, u + .39f, z + .56f, z + .752f, out - .39f, out + .39f, top);
    }
    if (!laid) return;
    for (float s : {-1.f, 1.f}) {  // plates and glasses
        r.m.tube(r.P(u + s * .2f, z + .752f, out), r.P(u + s * .2f, z + .762f, out), .12f, .13f, 14, M_INSIDE,
                 r.lit(PAPER, out), true);
        rod(r, r.P(u + s * .12f, z + .75f, out + .19f), r.P(u + s * .12f, z + .9f, out + .19f), .012f, .034f, out,
            {190, 202, 204}, 8);
    }
}
void chair(const Room& r, float u, float out, float z, float turn, Color c) {
    const float ct = std::cos(turn), st = std::sin(turn);
    auto Q = [&](float x, float y, float up) { return r.P(u + x * ct - y * st, z + up, out + x * st + y * ct); };
    for (float a : {-.19f, .19f})
        for (float b : {-.19f, .19f}) rod(r, Q(a, b, 0), Q(a, b, b < 0 ? .86f : .45f), .014f, .014f, out, c, 4);
    const Color s = r.lit(shade(c, 1.12f), out);
    r.m.quad(Q(-.21f, -.21f, .46f), Q(.21f, -.21f, .46f), Q(.21f, .21f, .46f), Q(-.21f, .21f, .46f), {0, 1, 0},
             M_INSIDE, s, {0, 0}, {1, 1});
    for (int k = 0; k < 2; k++)
        r.m.quad(Q(-.2f, -.2f, .6f), Q(.2f, -.2f, .6f), Q(.2f, -.2f, .86f), Q(-.2f, -.2f, .86f),
                 normalize(Q(0, k ? 1.f : -1.f, 0) - Q(0, 0, 0)), M_INSIDE, s, {0, 0}, {1, 1});
}
void pendant(const Room& r, float u, float out, float z, Color c, float big) {
    rod(r, r.P(u, z + big * .9f, out), r.P(u, r.z1, out), .006f, .006f, out, DARK, 4);
    r.m.tube(r.P(u, z, out), r.P(u, z + big, out), big, big * .25f, 14, M_INSIDE, r.lit(c, out));
    r.m.tube(r.P(u, z + .01f, out), r.P(u, z - .035f, out), .05f, .02f, 8, M_INSIDELAMP, Color(255, 214, 150), true);
}
void shelves(const Room& r, float u0, float u1, float z0, float z1, float out, const std::string& what, Color c) {
    const float deep = .32f, step = what == "bottles" ? .36f : what == "glasses" ? .24f : what == "boxes" ? .3f : .34f;
    const int n = std::max(1, int((z1 - z0) / step + .5f));
    flat(r, u0, u1, z0, z1, out - deep, shade(c, .8f));
    for (float u : {u0, u1}) block(r, u - .015f, u + .015f, z0, z1, out - deep, out, c);
    for (int k = 0; k <= n; k++) {
        const float z = lerp(z0, z1, float(k) / float(n));
        block(r, u0, u1, z - .012f, z + .012f, out - deep, out, c);
        if (k == n) break;
        const float room = (z1 - z0) / float(n) - .04f;
        float u = u0 + .05f;
        for (int j = 0; u < u1 - .08f && j < 60; j++) {
            const float a = r.dice(j + k * 61, 3), b = r.dice(j + k * 61, 4);
            if (what == "bottles") {
                const float h = room * (.72f + .25f * a), w = .034f;
                const Color g = of({{44, 70, 44}, {90, 48, 26}, {200, 206, 204}, {150, 40, 36}, {196, 160, 84}}, b);
                rod(r, r.P(u + w, z + .012f, out - .14f), r.P(u + w, z + h * .62f, out - .14f), w, w, out, g, 7);
                rod(r, r.P(u + w, z + h * .62f, out - .14f), r.P(u + w, z + h, out - .14f), w * .7f, .012f, out, g, 6);
                u += .09f + .03f * a;
            } else if (what == "glasses") {  // spectacles on their stands
                for (float s : {-.032f, .032f})
                    r.m.tube(r.P(u + .07f + s, z + .1f, out - .12f), r.P(u + .07f + s, z + .1f, out - .112f), .024f,
                             .024f, 8, M_INSIDE, r.lit(a < .6f ? DARK : Color(140, 60, 50), out), true);
                u += .16f;
            } else if (what == "books") {
                const float w = .022f + .03f * a, h = room * (.6f + .32f * b);
                block(r, u, u + w, z + .012f, z + h, out - .24f, out - .05f,
                      of(BRIGHT, r.dice(j + k * 61, 5)).scale(.8f));
                u += w + .003f + (b > .9f ? .1f : 0);
            } else if (what == "folded") {  // jumpers and shirts
                const int m = 2 + int(a * 3);
                const Color g = of(CLOTHS, b);
                for (int s = 0; s < m; s++)
                    block(r, u, u + .28f, z + .014f + .05f * float(s), z + .058f + .05f * float(s), out - .28f,
                          out - .02f, shade(g, .85f + .1f * float(s % 3)));
                u += .34f;
            } else {
                const float w = .1f + .14f * a, h = room * (.4f + .5f * b);
                if (r.dice(j + k * 61, 6) > .12f)
                    block(r, u, u + w, z + .012f, z + h, out - .26f, out - .03f - .05f * a,
                          what == "white" ? shade(PAPER, .8f + .2f * b) : of(WARES, r.dice(j + k * 61, 5)).scale(.88f));
                u += w + .02f + .05f * b;
            }
        }
    }
}
void counter(const Room& r, float u0, float u1, float out0, float out1, float h, Color c, Color top) {
    block(r, u0, u1, r.z0, r.z0 + h, out0, out1, c);
    block(r, u0 - .03f, u1 + .03f, r.z0 + h, r.z0 + h + .035f, out0 - .03f, out1 + .03f, top);
}
void picture(const Room& r, float u0, float u1, float z0, float z1, float out, Color frame, int what) {
    const float e = std::min(.05f, (u1 - u0) * .09f), g = e * 1.6f;
    block(r, u0, u1, z0, z1, out - .025f, out, frame);
    flat(r, u0 + e, u1 - e, z0 + e, z1 - e, out + .003f, {238, 236, 230});
    // no real photograph: a sky, a ground, and one or two figures as plain shapes
    const float a0 = u0 + e + g * .5f, a1 = u1 - e - g * .5f, b0 = z0 + e + g * .5f, b1 = z1 - e - g * .5f, w = a1 - a0,
                h = b1 - b0;
    const std::vector<std::vector<Color>> K = {{{176, 192, 204}, {132, 148, 108}, {240, 236, 230}, {48, 50, 60}},
                                               {{214, 196, 172}, {150, 120, 92}, {222, 170, 160}, {92, 74, 66}},
                                               {{60, 64, 74}, {88, 84, 84}, {232, 214, 190}, {170, 60, 60}},
                                               {{196, 206, 200}, {110, 132, 120}, {230, 224, 210}, {80, 96, 128}}};
    const auto& k = K[size_t(what) % K.size()];
    flat(r, a0, a1, b0, b1, out + .005f, k[0]);
    flat(r, a0, a1, b0, b0 + h * .34f, out + .007f, k[1]);
    const float m = a0 + w * (.36f + .1f * float(what % 3));
    auto figure = [&](float u, float big, Color c) {
        flat(r, u - w * .09f * big, u + w * .09f * big, b0 + h * .08f, b0 + h * .56f * big, out + .009f, c);
        r.m.tube(r.P(u, b0 + h * (.56f * big + .07f), out + .0085f), r.P(u, b0 + h * (.56f * big + .07f), out + .0105f),
                 h * .065f * big, h * .065f * big, 10, M_INSIDE, r.lit({214, 178, 150}, out), true);
    };
    figure(m, 1, k[2]);
    if (what % 4 != 1) figure(m + w * .2f, 1.06f, k[3]);
}
void drape(const Room& r, float u0, float u1, float z0, float z1, float out, Color c, float tied) {
    const int n = std::max(8, int((u1 - u0) / .035f)), h = tied != 0 ? 10 : 1;
    const uint32_t k = uint32_t(r.m.v.size());
    for (int i = 0; i <= h; i++)
        for (int j = 0; j <= n; j++) {
            const float t = float(i) / float(h), x = float(j) / float(n), w = std::sin(x * float(n) * .9f),
                        // held to one side at two thirds of its height
                pull = tied != 0
                           ? .72f * std::exp(-std::pow((t - .3f) / .32f, 2.f)) + (t < .3f ? .34f * (1 - t / .3f) : 0)
                           : 0,
                        u = tied < 0   ? lerp(u0, u1, x * (1 - pull))
                            : tied > 0 ? lerp(u1, u0, (1 - x) * (1 - pull))
                                       : lerp(u0, u1, x);
            const vec3 no = normalize(r.n + r.d * (std::cos(x * float(n) * .9f) * -.9f));
            r.m.vert(r.P(u, lerp(z0, z1, t), out + .022f * w), no, M_INSIDE, 0, 0,
                     r.lit(shade(c, .86f + .14f * w), out));
        }
    for (int i = 0; i < h; i++)
        for (int j = 0; j < n; j++) {
            const uint32_t a = k + uint32_t(i * (n + 1) + j), b = a + uint32_t(n + 1);
            r.m.tri(a, a + 1, b + 1), r.m.tri(a, b + 1, b);
        }
}
void greenery(const Room& r, float u, float out, float z, float h, Color pot) {
    r.m.tube(r.P(u, z, out), r.P(u, z + h * .28f, out), h * .11f, h * .15f, 10, M_INSIDE, r.lit(pot, out), true);
    for (int k = 0; k < 22; k++) {
        const float a = float(k) * 2.4f, t = r.dice(k, 9), l = h * (.35f + .4f * t), s = std::sin(a), c = std::cos(a),
                    lean = .18f + .5f * r.dice(k, 10);
        const vec3 f = r.P(u, z + h * .27f, out), e = r.P(u + c * l * lean, z + h * .3f + l, out + s * l * lean),
                   side = normalize(cross(e - f, vec3(0, 1, 0)) + vec3(1e-4f, 0, 0)) * (h * .05f), mid = (f + e) / 2;
        const Color g = r.lit(Color(58 + int(30 * t), 92 + int(36 * t), 50), out);
        const vec3 no = normalize(r.n + vec3(0, .7f, 0));
        const uint32_t i = r.m.vert(f, no, M_INSIDE, 0, 0, g);
        r.m.vert(mid + side, no, M_INSIDE, 0, 0, g), r.m.vert(e, no, M_INSIDE, 0, 0, g),
            r.m.vert(mid - side, no, M_INSIDE, 0, 0, g);
        r.m.tri(i, i + 1, i + 2), r.m.tri(i, i + 2, i + 3), r.m.tri(i, i + 2, i + 1), r.m.tri(i, i + 3, i + 2);
    }
}
void cask(const Room& r, float u, float out, float z, float big, Color c) {
    const float a[5] = {.8f, .95f, 1, .95f, .8f}, y = z + big;
    for (int k = 0; k < 4; k++)
        r.m.tube(r.P(u, y, out - .22f * float(k)), r.P(u, y, out - .22f * float(k + 1)), big * a[k], big * a[k + 1], 16,
                 M_INSIDE, r.lit(shade(c, .9f), out));
    r.m.tube(r.P(u, y, out - .05f), r.P(u, y, out - .03f), big * .76f, big * .76f, 16, M_INSIDE,
             r.lit(shade(c, 1.15f), out), true);
    for (int k : {0, 1, 3})
        r.m.tube(r.P(u, y, out - .02f - .22f * float(k)), r.P(u, y, out - .07f - .22f * float(k)), big * a[k] * 1.015f,
                 big * a[k] * 1.03f, 16, M_INSIDE, r.lit({70, 70, 72}, out));
}

void bill(const Room& r, float u0, float u1, float z0, float z1, float out, Color ground, Color ink, Color tag,
          int look) {
    const float w = u1 - u0, h = z1 - z0, e = std::min(w, h) * .07f, lift = .0025f;
    flat(r, u0, u1, z0, z1, out, ground);
    auto row = [&](float a, float b, float z, float high, Color c, int k) {  // dashes as long as words
        for (float u = a; u < b - high;) {
            const float l = std::min(b - u, high * (1.6f + 4 * r.dice(k, 201)));
            flat(r, u, u + l, z, z + high, out + 2 * lift, c);
            u += l + high * .55f, k++;
        }
    };
    const bool wide = w > h * 1.25f;
    const float top = z1 - e, a = u0 + e, b = u1 - e, size = std::min(h * .062f, w * .1f);
    const Color soft((ground.r * 2 + ink.r) / 3, (ground.g * 2 + ink.g) / 3, (ground.b * 2 + ink.b) / 3);
    if (look % 3 == 1)  // a disc
        r.m.tube(r.P(lerp(u0, u1, wide ? .72f : .5f), lerp(z0, z1, wide ? .5f : .36f), out),
                 r.P(lerp(u0, u1, wide ? .72f : .5f), lerp(z0, z1, wide ? .5f : .36f), out + lift),
                 std::min(w, h) * .3f, std::min(w, h) * .3f, 24, M_INSIDE, r.lit(soft, out), true);
    else if (look % 3 == 2)
        flat(r, wide ? lerp(u0, u1, .52f) : u0, u1, z0, wide ? z1 : lerp(z0, z1, .52f), out + lift, soft);
    else flat(r, lerp(u0, u1, .16f), lerp(u0, u1, .84f), lerp(z0, z1, .22f), lerp(z0, z1, .52f), out + lift, soft);
    const float end = wide ? lerp(u0, u1, .5f) : b;
    const int rows = 2 + look % 2;
    for (int k = 0; k < rows; k++) row(a, end, top - size * (1.35f * float(k) + 1), size, ink, k * 7 + look);
    for (int k = 0; k < 3; k++) row(a, end, z0 + e + size * .62f * float(k), size * .26f, ink, k * 11 + look + 40);
    if (tag.a > 0) {
        const float x = lerp(u0, u1, .56f), y = lerp(z0, z1, .14f);
        flat(r, x, std::min(b, x + w * .36f), y, y + h * .13f, out + 3 * lift, tag);
        flat(r, x + w * .05f, x + w * .24f, y + h * .035f, y + h * .1f, out + 4 * lift, {36, 34, 32});
    }
}
void balls(const Room& r, float u0, float u1, float out, float z, float big, int rows, Color c) {
    int k = 0;
    for (int j = 0; j < rows; j++)
        for (float u = u0 + big * (1 + float(j)); u < u1 - big * .6f; u += big * 1.9f, k++) {
            const float g = big * (.86f + .22f * r.dice(k, 221)), x = u + big * .4f * (r.dice(k, 222) - .5f),
                        y = z + big * (1 + 1.55f * float(j)), o = out - g - .5f * big * r.dice(k, 223);
            const float up[] = {-1, -.72f, -.25f, .25f, .72f, 1};
            for (int i = 0; i < 5; i++)
                r.m.tube(r.P(x, y + g * up[i], o), r.P(x, y + g * up[i + 1], o),
                         g * std::sqrt(1 - up[i] * up[i]) + .001f, g * std::sqrt(1 - up[i + 1] * up[i + 1]) + .001f, 12,
                         M_INSIDE, r.lit(shade(c, .72f + .09f * float(i)), out));
        }
}

namespace {
void lamps(const Room& r, float every, Color c, bool strips) {  // under the ceiling
    const float W = r.u1 - r.u0, deep = r.glass - r.back;
    for (int i = 0, n = std::max(1, int(W / every + .5f)); i < n; i++)
        for (int j = 0, k = std::max(1, int(deep / 1.8f)); j < k; j++) {
            const float u = r.u0 + W * (float(i) + .5f) / float(n), o = r.glass - deep * (float(j) + .5f) / float(k),
                        z = r.z1 - .012f;
            const float a = strips ? .6f : .075f, b = strips ? .075f : .075f;
            r.m.quad(r.P(u - a, z, o + b), r.P(u + a, z, o + b), r.P(u + a, z, o - b), r.P(u - a, z, o - b), {0, -1, 0},
                     M_INSIDELAMP, c, {0, 0}, {1, 1});
        }
}
void dolls(const Room& r, const std::string& trade) {  // figures behind the glass
    const float W = r.u1 - r.u0, o = r.glass - .42f, z = r.z0 + .1f;
    const int n = std::max(1, int(W / (trade == "children" ? .75f : .95f)));
    block(r, r.u0 + .03f, r.u1 - .03f, r.z0, z, r.glass - .85f, r.glass - .05f, {204, 198, 186});
    for (int k = 0; k < n; k++) {
        const float u = r.u0 + W * (float(k) + .5f + .16f * (r.dice(k) - .5f)) / float(n), a = r.dice(k, 1),
                    b = r.dice(k, 2);
        if (trade == "bridal") {
            if (k % 2 == 0) gown(r, u, o - .22f, z, 1.62f, {244, 240, 232}, .14f);
            else suit(r, u, o, z, 1.74f, a < .5f ? Color(52, 58, 72) : Color(150, 140, 124), PAPER);
        } else if (trade == "children") {
            if (a < .5f) frock(r, u, o, z, .95f + .3f * b, PAPER, of(BRIGHT, b));
            else suit(r, u, o, z, 1.f + .2f * b, of(CLOTHS, b), PAPER);
        } else if (a < .42f)
            suit(r, u, o, z, 1.76f, of(CLOTHS, b), a < .2f ? PAPER : Color(176, 190, 206), .3f * (b - .5f));
        else if (a < .92f) frock(r, u, o, z, 1.62f, of(CLOTHS, b), of(a < .7f ? CLOTHS : BRIGHT, r.dice(k, 3)));
    }
}
void rack(const Room& r, float u0, float u1, float out) {  // a rail with clothes on hangers
    const float z = r.z0 + 1.5f;
    rod(r, r.P(u0, z, out), r.P(u1, z, out), .014f, .014f, out, CHROME, 6);
    for (float u : {u0, u1}) rod(r, r.P(u, r.z0, out), r.P(u, z, out), .014f, .014f, out, CHROME, 6);
    float u = u0 + .06f;
    for (int k = 0; u < u1 - .05f; k++) {
        const float w = .035f + .03f * r.dice(k, 21), h = .7f + .35f * r.dice(k / 4, 22);
        block(r, u, u + w, z - .06f - h, z - .06f, out - .22f, out + .22f,
              of(CLOTHS, r.dice(k / 3, 23)).scale(.8f + .3f * r.dice(k, 24)));
        u += w + .012f;
    }
}
void desk(const Room& r, float u, float out, Color top) {  // with a screen on it
    block(r, u - .75f, u + .75f, r.z0 + .7f, r.z0 + .735f, out - .36f, out + .36f, top);
    block(r, u - .73f, u + .73f, r.z0 + .16f, r.z0 + .7f, out + .28f, out + .3f, shade(top, .9f));
    for (float s : {-.7f, .7f})
        rod(r, r.P(u + s, r.z0, out - .3f), r.P(u + s, r.z0 + .7f, out - .3f), .018f, .018f, out, CHROME, 4);
    block(r, u + .12f, u + .66f, r.z0 + .86f, r.z0 + 1.2f, out - .06f, out - .03f, {34, 36, 40});
    block(r, u + .34f, u + .44f, r.z0 + .735f, r.z0 + .88f, out - .1f, out - .06f, {60, 62, 66});
    chair(r, u - .3f, out + .72f, r.z0, PI, {58, 62, 70});
}
}  // namespace

Color usualWall(const std::string& trade) {
    static const std::map<std::string, Color> K = {
        {"cafe", {158, 134, 108}},  {"bar", {122, 98, 78}},     {"restaurant", {172, 154, 130}},
        {"goods", {196, 194, 186}}, {"bank", {202, 202, 196}},  {"jewels", {176, 156, 130}},
        {"books", {178, 160, 134}}, {"empty", {146, 143, 136}}, {"hair", {200, 194, 188}}};
    const auto i = K.find(trade);
    return i == K.end() ? Color(208, 203, 192) : i->second;
}
float usualLight(const std::string& trade) {
    static const std::map<std::string, float> K = {
        {"jewels", 2.6f},  {"optician", 2.2f},   {"bridal", 2.6f},    {"photo", 2.4f},    {"pharmacy", 2},
        {"butcher", 1.9f}, {"bank", 1.7f},       {"clothes", 1.6f},   {"children", 1.8f}, {"hair", 1.6f},
        {"flowers", 1.5f}, {"appliances", 1.7f}, {"furniture", 1.5f}, {"bar", .9f}};
    const auto i = K.find(trade);
    return i == K.end() ? 1.3f : i->second;
}

void furnish(const Room& r, const std::string& trade) {
    const float W = r.u1 - r.u0, deep = r.glass - r.back, rear = r.back + .34f, z = r.z0,
                high = std::min(r.z1 - z - .25f, 2.1f);
    const Color warm(255, 222, 172), cold(255, 250, 240);
    if (trade == "clothes" || trade == "bridal" || trade == "children") {
        dolls(r, trade);
        lamps(r, 1.3f, warm, false);
        if (deep > 2.4f) {
            rack(r, r.u0 + .2f, r.u0 + W * .46f, r.back + .5f);
            shelves(r, r.u0 + W * .56f, r.u1 - .15f, z + .1f, z + high, rear, "folded", {214, 204, 188});
        }
    } else if (trade == "restaurant") {
        const int n = std::max(1, int(W / 1.5f));
        for (int k = 0; k < n; k++) {
            const float u = r.u0 + W * (float(k) + .5f) / float(n);
            for (float o = r.glass - .62f; o > r.back + 1.5f; o -= 1.75f) {
                table(r, u, o, z, {226, 220, 206}, false, true);
                chair(r, u - .62f, o, z, -PI / 2, {74, 52, 38});
                chair(r, u + .62f, o, z, PI / 2, {74, 52, 38});
                pendant(r, u, o, z + 1.72f, {58, 50, 44}, .15f);
            }
        }
        if (deep > 3) {
            counter(r, r.u0 + .3f, r.u0 + W * .62f, r.back + .85f, r.back + 1.3f, 1.05f, {108, 74, 48}, {54, 44, 38});
            shelves(r, r.u0 + .35f, r.u0 + W * .6f, z + 1.1f, z + high, rear, "bottles", {92, 64, 42});
        }
        picture(r, r.u0 + W * .7f, r.u0 + W * .7f + .8f, z + 1.35f, z + 1.95f, r.back + .03f, {84, 62, 44},
                int(r.dice(31) * 4));
    } else if (trade == "cafe" || trade == "bar") {
        if (deep > 2.4f)
            counter(r, r.u0 + .4f, r.u1 - .4f, r.back + .9f, r.back + 1.45f, 1.1f,
                    trade == "bar" ? Color(70, 52, 42) : Color(196, 176, 148), {60, 54, 50});
        shelves(r, r.u0 + .5f, r.u1 - .5f, z + 1.1f, z + high, rear, "bottles", {118, 90, 64});
        const int n = std::max(1, int(W / 1.6f));
        for (int k = 0; k < n; k++) {
            const float u = r.u0 + W * (float(k) + .5f) / float(n), o = r.glass - .6f - .25f * r.dice(k, 32);
            table(r, u, o, z, {120, 86, 58}, true, false);
            chair(r, u - .5f, o - .05f, z, -PI / 2, {64, 48, 40});
            chair(r, u + .5f, o + .05f, z, PI / 2, {64, 48, 40});
        }
        lamps(r, 1.6f, warm, false);
    } else if (trade == "bank") {
        const int n = std::max(1, int(W / 2.3f));
        for (int k = 0; k < n; k++)
            desk(r, r.u0 + W * (float(k) + .5f) / float(n), r.glass - 1.5f - .5f * float(k % 2), {216, 210, 198});
        block(r, r.u0 + W * .1f, r.u0 + W * .52f, z + 1.f, z + 2.2f, r.back + .02f, r.back + .06f, {40, 92, 164});
        for (int k = 0; k < 3; k++) chair(r, r.u1 - .5f - .55f * float(k), r.back + .5f, z, 0, {52, 70, 104});
        lamps(r, 1.5f, cold, true);
    } else if (trade == "optician") {
        for (int k = 0; k < 2; k++)
            shelves(r, r.u0 + W * (.04f + .5f * float(k)), r.u0 + W * (.46f + .5f * float(k)), z + .8f, z + high, rear,
                    "glasses", {240, 240, 238});
        if (deep > 2.6f)
            counter(r, r.u0 + W * .25f, r.u0 + W * .75f, r.glass - 1.9f, r.glass - 1.4f, .78f, {232, 232, 230},
                    {206, 214, 216});
        for (int k = 0; k < std::max(2, int(W / .8f)); k++) {  // busts with glasses near the window
            const float u = r.u0 + .4f + .8f * float(k), o = r.glass - .35f, h = .55f + .35f * r.dice(k, 41);
            if (u > r.u1 - .3f) break;
            block(r, u - .16f, u + .16f, z, z + h, o - .16f, o + .16f, {238, 238, 236});
            for (float s : {-.034f, .034f})
                r.m.tube(r.P(u + s, z + h + .1f, o), r.P(u + s, z + h + .1f, o + .008f), .027f, .027f, 9, M_INSIDE,
                         r.lit(DARK, o), true);
        }
        lamps(r, 1.2f, cold, false);
    } else if (trade == "pharmacy") {
        shelves(r, r.u0 + .1f, r.u1 - .1f, z + .3f, z + high, rear, "white", {236, 238, 236});
        if (deep > 2.8f)
            counter(r, r.u0 + W * .15f, r.u0 + W * .8f, r.back + 1.1f, r.back + 1.6f, 1.02f, {236, 238, 236},
                    {120, 168, 128});
        for (int k = 0; k < (W > 2.4f ? 2 : 0); k++)
            shelves(r, r.u0 + W * (.06f + .52f * float(k)), r.u0 + W * (.06f + .52f * float(k)) + W * .34f, z + .1f,
                    z + 1.25f, r.glass - .5f, "goods", {238, 240, 238});
        lamps(r, 1.4f, cold, true);
    } else if (trade == "butcher") {
        const float front = r.glass - std::min(.95f, deep * .3f), behind = front - .8f;
        block(r, r.u0 + .15f, r.u1 - .15f, z, z + .72f, behind, front, {74, 76, 78});
        block(r, r.u0 + .13f, r.u1 - .13f, z + .72f, z + .77f, behind, front + .02f, {116, 176, 84});
        for (float u = r.u0 + .2f; u < r.u1 - .45f;
             u += .37f) {  // trays with meat, laid out on a slope towards the street
            const int k = int(u * 10);
            for (int row = 0; row < 2; row++) {
                const float a = r.dice(k, 51 + row), t0 = .02f + .5f * float(row), t1 = t0 + .46f;
                const Color c = a < .25f   ? Color(214, 150, 128)
                                : a < .8f  ? Color(158, 46, 44)
                                : a < .92f ? Color(226, 198, 160)
                                           : Color(96, 128, 62);
                auto at = [&](float x, float t) {
                    return r.P(x, z + .82f + .3f * t, lerp(front - .04f, behind + .1f, t));
                };
                const vec3 no = normalize(cross(r.d, at(u, 1) - at(u, 0)));
                r.m.quad(at(u, t0), at(u + .34f, t0), at(u + .34f, t1), at(u, t1), no, M_INSIDE,
                         r.lit({232, 234, 232}, front), {0, 0}, {1, 1});
                for (int j = 0; j < 4; j++) {
                    const float x = u + .025f + .078f * float(j), h = .025f + .03f * r.dice(k + j, 57 + row);
                    r.m.quad(at(x, t0 + .05f) + no * h, at(x + .068f, t0 + .05f) + no * h,
                             at(x + .068f, t1 - .05f) + no * h, at(x, t1 - .05f) + no * h, no, M_INSIDE,
                             r.lit(shade(c, .8f + .4f * r.dice(k + j, 61 + row)), front), {0, 0}, {1, 1});
                }
            }
        }
        r.m.quad(r.P(r.u0 + .2f, z + 1.3f, behind + .12f), r.P(r.u1 - .2f, z + 1.3f, behind + .12f),
                 r.P(r.u1 - .2f, z + 1.34f, behind + .12f), r.P(r.u0 + .2f, z + 1.34f, behind + .12f), r.n,
                 M_INSIDELAMP, {255, 206, 190}, {0, 0}, {1, 1});
        block(r, r.u0 + .13f, r.u1 - .13f, z + 1.34f, z + 1.37f, behind, behind + .3f, {214, 220, 222});
        rod(r, r.P(r.u0 + .2f, z + 2.05f, r.back + .4f), r.P(r.u1 - .2f, z + 2.05f, r.back + .4f), .018f, .018f, r.back,
            CHROME, 6);
        for (float u = r.u0 + .5f; u < r.u1 - .4f; u += .46f)
            rod(r, r.P(u, z + 2.f, r.back + .4f), r.P(u, z + 1.45f, r.back + .4f), .035f, .09f, r.back + .4f,
                {150, 70, 60}, 7);
        lamps(r, 1.4f, cold, true);
    } else if (trade == "hair") {
        const int n = std::max(1, int(W / 1.3f));
        for (int k = 0; k < n; k++) {
            const float u = r.u0 + W * (float(k) + .5f) / float(n);
            block(r, u - .36f, u + .36f, z + .85f, z + 1.95f, r.back + .02f, r.back + .04f, {168, 182, 190});
            block(r, u - .42f, u + .42f, z + .74f, z + .78f, r.back + .02f, r.back + .34f, {60, 52, 48});
            chair(r, u, r.back + 1.f, z + .12f, PI, {34, 34, 38});
        }
        greenery(r, r.u0 + .35f, r.glass - .35f, z, 1.1f, {206, 200, 190});
        lamps(r, 1.2f, cold, false);
    } else if (trade == "office") {
        const int n = std::max(1, int(W / 2.2f));
        for (int k = 0; k < n; k++) desk(r, r.u0 + W * (float(k) + .5f) / float(n), r.glass - 1.7f, {190, 164, 130});
        shelves(r, r.u0 + W * .55f, r.u1 - .2f, z + .2f, z + high, rear, "books", {214, 206, 190});
        greenery(r, r.u1 - .4f, r.glass - .4f, z, 1.25f, {120, 92, 70});
        lamps(r, 1.6f, cold, true);
    } else if (trade == "books") {
        shelves(r, r.u0 + .1f, r.u1 - .1f, z + .15f, z + high, rear, "books", {196, 170, 134});
        for (int k = 0; k < std::max(1, int(W / 1.5f)); k++)
            shelves(r, r.u0 + .2f + 1.5f * float(k), std::min(r.u1 - .1f, r.u0 + 1.4f + 1.5f * float(k)), z + .1f,
                    z + 1.15f, r.glass - .35f, k % 2 ? "books" : "goods", {214, 196, 164});
        lamps(r, 1.5f, warm, true);
    } else if (trade == "photo") {
        const int n = std::max(2, int(W / .85f));
        for (int k = 0; k < n; k++) {  // framed photographs on the wall, and some on easels behind the glass
            const float u = r.u0 + W * (float(k) + .5f) / float(n), s = .26f + .1f * r.dice(k, 61);
            picture(r, u - s, u + s, z + 1.2f, z + 1.2f + s * 2.5f, r.back + .04f, k % 2 ? Color(232, 230, 224) : DARK,
                    k);
            if (r.dice(k, 62) < .72f) {
                const float o = r.glass - .4f - .25f * r.dice(k, 63), y = z + .55f + .3f * r.dice(k, 64),
                            g = .22f + .1f * r.dice(k, 65);
                picture(r, u - g, u + g, y, y + g * 2.6f, o,
                        r.dice(k, 66) < .5f ? Color(196, 164, 104) : Color(240, 238, 232), k + 2);
                for (float e : {-g * .7f, g * .7f})
                    rod(r, r.P(u + e, z, o - .1f), r.P(u + e * .4f, y + g * 2.7f, o - .03f), .011f, .011f, o, WOOD, 5);
            }
        }
        if (deep > 2.4f)
            counter(r, r.u0 + W * .3f, r.u0 + W * .8f, r.back + .9f, r.back + 1.35f, 1, {40, 40, 42}, {206, 204, 60});
        lamps(r, 1.1f, warm, false);
    } else if (trade == "furniture") {
        for (int k = 0; k < std::max(1, int(W / 2.2f)); k++) {
            const float u = r.u0 + 1.1f + 2.2f * float(k), o = r.glass - .9f;
            const Color c = of(CLOTHS, r.dice(k, 71));
            block(r, u - .85f, u + .85f, z + .12f, z + .42f, o - .4f, o + .4f, c);
            block(r, u - .85f, u + .85f, z + .42f, z + .8f, o - .42f, o - .2f, shade(c, .92f));
            for (float s : {-.85f, .68f})
                block(r, u + s, u + s + .17f, z + .12f, z + .62f, o - .4f, o + .4f, shade(c, .88f));
        }
        picture(r, r.u0 + W * .3f, r.u0 + W * .3f + 1.1f, z + 1.3f, z + 2, r.back + .03f, DARK, 2);
        lamps(r, 1.4f, warm, false);
    } else if (trade == "jewels") {  // dark steps with busts and rings behind the glass
        const Color velvet(44, 36, 52), gold(222, 180, 92), silver(206, 210, 214);
        for (int k = 0; k < 3; k++)
            block(r, r.u0 + .32f, r.u1 - .32f, z, z + .62f + .16f * float(k), r.glass - .22f - .2f * float(k + 1),
                  r.glass - .22f - .2f * float(k), velvet);
        for (int k = 0; float(k) * .2f < W - .9f; k++) {
            const float u = r.u0 + .45f + .2f * float(k), a = r.dice(k, 91);
            const int row = k % 3;
            const float o = r.glass - .32f - .2f * float(row), y = z + .62f + .16f * float(row);
            if (a < .4f) {  // a neck with a chain
                sewn(r, u, o, y, 0,
                     {{.055f, 0, .6f, 0, 0}, {.07f, .06f, .6f, 0, 0}, {.03f, .13f, .8f, 0, 0}, {.026f, .2f, .8f, 0, 0}},
                     1, {232, 226, 214}, 10);
                r.m.tube(r.P(u, y + .075f, o + .046f), r.P(u, y + .082f, o + .05f), .036f, .034f, 10, M_INSIDE,
                         r.lit(a < .25f ? gold : silver, o));
            } else
                for (int j = 0; j < 3; j++)  // rings and watches on a tray
                    block(r, u - .07f + .05f * float(j), u - .04f + .05f * float(j), y, y + .035f, o - .02f, o + .02f,
                          j % 2 ? gold : silver);
        }
        if (deep > 2.6f)
            counter(r, r.u0 + W * .15f, r.u0 + W * .85f, r.back + 1.f, r.back + 1.5f, .95f, {120, 92, 70},
                    {196, 206, 208});
        shelves(r, r.u0 + .2f, r.u1 - .2f, z + 1.f, z + high, rear, "glasses", {226, 218, 204});
        lamps(r, 1.f, warm, false);
    } else if (trade == "flowers") {
        for (int k = 0; k < std::max(4, int(W / .3f)); k++) {
            const float u = r.u0 + .2f + (W - .4f) * r.dice(k, 93), t = r.dice(k, 94), o = r.glass - .3f - 1.5f * t,
                        h = .55f + .7f * r.dice(k, 95) * (.5f + t);
            greenery(r, u, o, z + (t > .5f ? .45f : 0), h,
                     of({{178, 98, 66}, {224, 220, 210}, {92, 96, 98}}, r.dice(k, 96)));
            const Color bloom =
                of({{214, 60, 84}, {240, 196, 70}, {236, 232, 226}, {200, 96, 170}, {232, 120, 70}}, r.dice(k, 97));
            for (int j = 0; j < 7; j++) {
                const vec3 p = r.P(u + .24f * h * (r.dice(k, 100 + j) - .5f),
                                   z + (t > .5f ? .45f : 0) + h * (.62f + .3f * r.dice(k, 110 + j)),
                                   o + .2f * h * (r.dice(k, 120 + j) - .3f));
                r.m.tube(p, p + r.n * .012f, .034f, .02f, 6, M_INSIDE, r.lit(bloom, o), true);
            }
        }
        counter(r, r.u0 + W * .3f, r.u0 + W * .8f, r.back + .8f, r.back + 1.4f, .95f, {150, 118, 84}, {206, 198, 184});
        lamps(r, 1.4f, warm, false);
    } else if (trade == "appliances") {
        const Color white(236, 238, 238), steel(176, 180, 184);
        for (int k = 0; float(k) * .72f < W - .8f; k++) {
            const float u = r.u0 + .15f + .72f * float(k), o = r.glass - .35f - .5f * float(k % 2);
            const bool tall = r.dice(k, 131) < .3f;
            const Color c = r.dice(k, 132) < .7f ? white : steel;
            block(r, u, u + .6f, z, z + (tall ? 1.82f : .85f), o - .6f, o, c);
            if (tall) block(r, u, u + .6f, z + 1.18f, z + 1.19f, o, o + .004f, DARK);
            else
                r.m.tube(r.P(u + .3f, z + .45f, o), r.P(u + .3f, z + .45f, o + .02f), .2f, .17f, 16, M_INSIDE,
                         r.lit({70, 78, 84}, o), true);
        }
        for (int k = 0; float(k) * 1.2f < W - 1.1f; k++)
            block(r, r.u0 + .2f + 1.2f * float(k), r.u0 + 1.2f + 1.2f * float(k), z + 1.2f, z + 1.78f, r.back + .02f,
                  r.back + .07f, {24, 26, 30});
        lamps(r, 1.5f, cold, true);
    } else if (trade == "goods") {
        shelves(r, r.u0 + .1f, r.u1 - .1f, z + .15f, z + high, rear, "goods", {206, 200, 188});
        for (int k = 0; k < std::max(1, int(W / 1.4f)); k++)
            shelves(r, r.u0 + .15f + 1.4f * float(k), std::min(r.u1 - .1f, r.u0 + 1.3f + 1.4f * float(k)), z + .08f,
                    z + .95f, r.glass - .3f, r.dice(k, 81) < .5f ? "goods" : "boxes", {222, 216, 204});
        lamps(r, 1.5f, cold, true);
    }
}

}  // namespace vv
