#include "models.h"

#include <functional>

namespace vv {

// ---- trees ----------------------------------------------------------------------------------------------------------
// A trunk, main branches that reach for the outline of the crown, side branches, and on them leafy branchlets: bent
// cards with a picture of a twig. Red of a leaf's colour tells how open it lies (deep in the crown it is dark), green
// shifts its tint, alpha is the picture.
static vec3 onSphere(Rng& g) {
    float z = g.range(-1, 1), a = g.f() * 2 * PI, r = std::sqrt(1 - z * z);
    return {r * std::cos(a), z, r * std::sin(a)};
}
struct Plan {
    float trunk, girth;              // height of the lowest branch, radius of the trunk
    float wide, low, high;           // half width of the crown, its lower and upper end
    int mains, sides, twigs, shell;  // branches, side branches of each, branchlets on each, branchlets on the outline
    float leaf;                      // length of a branchlet
    float hang;                      // below zero they droop, above they stand up
    int layer;
    Color bark;
    uint64_t seed;
    float cone = 0;          // 0 round crown, 1 pointed
    float flat = 0;          // widest point: 0 in the middle, above zero higher up
    float open = .5f;        // how ragged the outline is
    int tone = 15;           // colour of the leaves, see the leaf shader; 15 is their own
    Color limb{0, 0, 0, 0};  // of the branches, where they are not like the stem
    int bloom = 15;          // colour of the flowers, and the share of the outer branchlets that carry them
    float share = 0;
};
static float outline(const Plan& p, float t) {  // width of the crown at a height, 0..1
    if (t <= 0 || t >= 1) return 0;
    const float u = std::pow(t, 1 + p.flat), round = std::sqrt(std::max(0.f, 1 - (2 * u - 1) * (2 * u - 1))),
                point = std::pow(1 - t, .8f) * std::min(1.f, t * 7);
    return lerp(round, point, p.cone);
}
// The closest models hang a twig as four pieces of its picture that each turn their own way, not as one flat card.
static void pieces(Mesh& m, Rng& g, vec3 foot, vec3 axis, vec3 side, vec3 face, float w, float h, vec3 n, Color c) {
    static const vec4 PART[4] = {
        {.1f, .1f, .56f, .54f}, {.44f, .12f, .92f, .56f}, {.14f, .46f, .58f, .92f}, {.42f, .5f, .86f, .97f}};
    for (const vec4& q : PART) {
        const float u = (q.x + q.z) / 2, v = (q.y + q.w) / 2;
        const vec3 at = foot + side * ((2 * u - 1) * w) + axis * (v * h) + face * (h * g.range(-.12f, .12f));
        const vec3 lean = onSphere(g) * .62f, y = normalize(axis + lean),
                   x = normalize(side + onSphere(g) * .4f - y * dot(side, y));
        const vec3 X = normalize(x - y * dot(x, y)) * ((q.z - q.x) * w), Y = y * ((q.w - q.y) * h / 2);
        const uint32_t k = m.vert(at - X - Y, n, M_LEAF, q.x, q.y, c);
        m.vert(at + X - Y, n, M_LEAF, q.z, q.y, c);
        m.vert(at + X + Y, n, M_LEAF, q.z, q.w, c);
        m.vert(at - X + Y, n, M_LEAF, q.x, q.w, c);
        m.tri(k, k + 1, k + 2);
        m.tri(k, k + 2, k + 3);
    }
}
static void branchlet(Mesh& m, Rng& g, const Plan& p, vec3 foot, vec3 axis, float size, vec3 middle, bool bent,
                      bool close = false) {
    axis = normalize(axis);
    vec3 side = normalize(cross(axis, onSphere(g))), face = normalize(cross(side, axis));
    const vec3 tip = foot + axis * size * .6f, d = tip - middle;
    const float half = (p.high - p.low) / 2;
    const vec3 q(d.x / p.wide, d.y / half, d.z / p.wide), away = normalize(vec3(d.x, d.y * p.wide / half * .8f, d.z));
    if (dot(face, away) < 0) {
        face = -face;
        side = -side;
    }
    const float r = length(q),
                open = clampv(.46f + .6f * smoothst(.25f, 1.02f, r) * (.72f + .28f * clampv(q.y + .5f, 0.f, 1.f)), 0.f,
                              1.f);
    // the larger sprites of the simpler models hide the gaps, so they carry some of the shade themselves
    const Color c(int(255 * open * (bent ? 1.f : g.range(.66f, .98f))), int(g.range(90, 165)),
                  p.tone < 15 ? p.tone * 16 : 255, p.layer);
    const bool frond = p.layer == LF_PALM;  // one feathered leaf, whose picture lies on its side
    const float w = size * (frond ? .33f : .5f);
    const vec3 n = normalize(away * .8f + face * .42f + vec3(0, .22f, 0));
    auto corner = [&](vec3 at, vec3 N, float u, float v) {
        return frond ? m.vert(at, N, M_LEAF, v, u, c) : m.vert(at, N, M_LEAF, u, v, c);
    };
    if (!bent) {
        uint32_t k = corner(foot - side * w, n, 0, 0);
        corner(foot + side * w, n, 1, 0);
        corner(foot + axis * size + side * w, n, 1, 1);
        corner(foot + axis * size - side * w, n, 0, 1);
        m.tri(k, k + 1, k + 2);
        m.tri(k, k + 2, k + 3);
        return;
    }
    if (close && !frond) return pieces(m, g, foot, axis, side, face, w, size, n, c);
    const vec3 half1 = foot + axis * size * .52f + face * size * .05f,
               end = foot + axis * size * .96f + vec3(0, p.hang * size * .22f, 0) - face * size * .06f;
    const vec3 up = normalize(n + axis * .35f), dn = normalize(n - axis * .3f);
    uint32_t k = corner(foot - side * w, dn, 0, 0);
    corner(foot + side * w, dn, 1, 0);
    corner(half1 - side * w, n, 0, .52f);
    corner(half1 + side * w, n, 1, .52f);
    corner(end - side * w * .96f, up, 0, 1);
    corner(end + side * w * .96f, up, 1, 1);
    for (uint32_t i : {0u, 1u, 3u, 0u, 3u, 2u, 2u, 3u, 5u, 2u, 5u, 4u}) m.i.push_back(k + i);
}
static Mesh grow(Plan p, int lod) {  // 0 for a walker next to it, 1 across the street, 2 farther away
    Mesh m;
    const bool close = lod == 0;
    const Color limb = p.limb.a ? p.limb : p.bark;
    if (lod == 0) {
        p.leaf *= .7f;
        p.twigs = p.twigs * 9 / 5;
        p.shell = p.shell * 9 / 5;
    }
    lod = std::max(0, lod - 1);
    Rng twigs(p.seed * 977 +
              5);  // leaves have numbers of their own, so that all models of a tree have the same branches
    const float H = p.high - p.low;
    const vec3 middle(0, (p.low + p.high) / 2 - H * .08f, 0);
    auto at = [&](float az, float t, float k) {
        const float r = p.wide * outline(p, t) * k *
                        (1 - p.open * .3f + p.open * .3f * std::sin(az * 3 + t * 5 + float(p.seed % 7)));
        return vec3(std::cos(az) * r, p.low + H * t, std::sin(az) * r);
    };
    // trunk
    vec3 a(0, -.4f, 0);
    const float top = std::max(p.trunk + .2f, p.low + H * (.5f + .3f * p.cone));
    const int K = lod ? 3 : 6;
    std::vector<vec3> line{a};
    for (int k = 1; k <= K; k++) {
        const float t = float(k) / K, w = p.girth * .9f;
        vec3 b(w * std::sin(t * 5 + float(p.seed % 5)) * t, top * t, w * std::cos(t * 4 + float(p.seed % 3)) * t);
        m.tube(a, b, p.girth * (1 - .78f * (t - 1.f / K)) * (k == 1 ? 1.25f : 1), p.girth * (1 - .78f * t), lod ? 5 : 9,
               M_BARK, p.bark);
        line.push_back(b);
        a = b;
    }
    auto trunk = [&](float y) {
        const float t = clampv(y / top, 0.f, 1.f) * K;
        const int k = std::min(K - 1, int(t));
        return mix(line[size_t(k)], line[size_t(k) + 1], t - k);
    };
    const float size = p.leaf * (lod ? 1.6f : 1);
    for (int k = 0; k < p.mains; k++) {
        Rng g(p.seed * 131 + uint64_t(k));
        const float t = (k + .5f) / p.mains, az = k * 2.39996f + g.range(-.35f, .35f),
                    y0 = lerp(p.trunk, top * .97f, std::pow(t, .85f)),
                    te = clampv(lerp(.2f, .97f, t) + g.range(-.08f, .08f), .06f, .98f);
        const vec3 s = trunk(y0), e = at(az, te, g.range(.74f, .94f)),
                   c = mix(s, e, .5f) + vec3(0, (p.cone > .5f ? -.05f : .1f) * length(e - s), 0);
        auto curve = [&](float u) { return mix(mix(s, c, u), mix(c, e, u), u); };
        const float r0 = p.girth * lerp(.44f, .2f, t);
        if (!lod || k % 2 == 0)
            for (int i = 0, n = lod ? 2 : 4; i < n; i++)
                m.tube(curve(float(i) / n), curve(float(i + 1) / n), lerp(r0, .012f, float(i) / n),
                       lerp(r0, .012f, float(i + 1) / n), lod ? 3 : 5, M_BARK, limb);
        const int S = lod ? 1 : p.sides;
        for (int j = 0; j < S; j++) {
            const float u = lerp(.38f, .98f, (j + .5f) / S);
            const vec3 q = curve(u), to = at(az + g.range(-.95f, .95f), clampv(te + g.range(-.26f, .24f), .03f, .97f),
                                             g.range(.8f, 1.f));
            vec3 f = mix(q, to, g.range(.6f, .95f));
            if (!lod) {
                const vec3 mid = mix(q, f, .5f) + vec3(0, .06f * length(f - q), 0);
                m.tube(q, mid, r0 * .3f, r0 * .17f, 4, M_BARK, limb);
                m.tube(mid, f, r0 * .17f, .007f, 3, M_BARK, limb);
            }
            const vec3 dir = normalize(f - q);
            const int T = lod ? 3 : p.twigs;
            for (int i = 0; i < T; i++) {
                const vec3 z = mix(q, f, lerp(.3f, 1.f, (i + .6f) / T));
                branchlet(m, twigs, p, z, dir * .8f + onSphere(twigs) * .75f + vec3(0, p.hang * .5f, 0),
                          size * twigs.range(.78f, 1.12f), middle, !lod, close);
            }
        }
    }
    const int N = lod ? p.shell / 3 : p.shell;
    for (int k = 0; k < N; k++) {  // closes the outline
        const float t = (k + .5f) / N, tt = lerp(.02f, .985f, .5f - .5f * std::cos(t * PI) * .6f + (t - .5f) * .4f),
                    az = k * 2.39996f + twigs.range(-.3f, .3f);
        const vec3 z = at(az, clampv(tt, .02f, .985f), twigs.range(.66f, .93f)), out = normalize(z - middle);
        if (p.share > 0 && twigs.chance(p.share)) {  // a bunch of flowers, or young shoots of another colour
            Plan q = p;
            q.tone = p.bloom;
            if (p.layer != LF_CYPRESS) q.layer = LF_SHRUB;
            branchlet(m, twigs, q, z + out * (size * .25f), out + onSphere(twigs) * .5f, size * .7f, middle, !lod,
                      close);
            continue;
        }
        branchlet(m, twigs, p, z, out * .55f + onSphere(twigs) * .85f + vec3(0, p.hang * .5f + .1f, 0),
                  size * twigs.range(.8f, 1.15f), middle, !lod, close);
    }
    return m;
}
static const Plan& planOf(IT t) {
    static const Plan oak{2.2f, .27f, 4.f,  1.7f, 9.3f, 14, 7, 9, 900, .88f, 0, LF_OAK, Color(146, 126, 106),
                          5,    0,    .15f, .9f},
        plane{2.9f, .24f, 3.8f, 2.5f, 10.4f, 14, 7, 9, 980, .9f, -.1f, LF_PLANE, Color(196, 188, 166), 8, 0, .1f, .6f},
        lime{2.9f, .19f, 3.2f, 2.6f, 9.9f, 14, 7, 9, 960, .78f, -.2f, LF_LIME, Color(140, 128, 112),
             21,   .25f, -.1f, .35f},
        orange{1.3f, .098f, 1.45f, 1.2f, 3.75f, 9, 5, 6, 520, .44f, 0, LF_SHRUB, Color(104, 94, 82),
               31,   0,     .1f,   .75f, 6},
        avenue{4.2f, .38f, 5.4f, 4.2f, 12.6f, 0, 0, 0, 0, .86f, -.1f, LF_PLANE, Color(206, 200, 178, 90), 8, 0, 0, 0},
        ginkgo{2.f, .13f, 2.f, 1.9f, 9.8f, 24, 6, 6, 40, .86f, .3f, LF_GINKGO, Color(150, 140, 124), 41, .62f, 0, .8f},
        olive{1.2f, .17f, 2.25f, 1.f, 4.6f, 12, 6, 7, 620, .62f, .1f, LF_OLIVE, Color(150, 136, 116), 13, 0, .1f, .9f},
        pine{8.4f, .27f, 3.2f, 8.2f, 16.6f, 18, 6, 6, 300, .95f, .35f, LF_PINE, Color(150, 104, 80),
             77,   .3f,  .1f,  1.2f},
        gum{8.5f, .3f,  2.9f, 7.6f, 24, 22, 5, 6, 420, 1.1f, -.7f, LF_EUCALYPT, Color(224, 214, 200),
            55,   .25f, .1f,  1.3f},
        cypress{.5f, .13f, .82f, .25f, 9.f, 10, 2, 4, 760, .58f, 1.1f, LF_CYPRESS, Color(130, 104, 84),
                33,  .55f, 0,    .2f},
        cedar{.8f, .3f,  3.7f, .5f, 15.f, 30, 6, 6, 1100, 1.05f, -.95f, LF_CYPRESS, Color(124, 92, 72),
              91,  .78f, 0,    1.1f},
        bush{.12f, .035f, .8f, .02f, 1.5f, 7, 3, 4, 150, .42f, .3f, LF_SHRUB, Color(120, 100, 80), 3, 0, 0, .8f},
        linden{2.f, .2f, 3.7f, 1.7f, 6.9f, 14, 7, 9, 1050, .8f, -.4f, LF_LIME, Color(124, 112, 98), 63, 0, .05f, .3f},
        sapling{4.5f, .1f,  1.9f, 4.f, 9.8f, 10, 5, 7, 330, .84f, -.1f, LF_PLANE, Color(186, 180, 156),
                71,   .15f, 0,    .9f},
        plum{1.75f, .105f, 2.5f, 1.6f, 4.75f, 15, 7, 7, 900, .46f, .85f, LF_SHRUB, Color(150, 146, 132),
             87,    0,     .45f, .75f, 8},
        birch{3.f,
              .15f,
              2.9f,
              2.7f,
              11.8f,
              15,
              6,
              6,
              460,
              .5f,
              -1.35f,
              LF_LIME,
              Color(236, 234, 226, 40),
              19,
              .22f,
              -.2f,
              1.5f,
              15,
              Color(116, 100, 90)},
        pollard{1.8f, .17f, 1.6f, 1.9f, 4.4f, 3, 6, 7, 0, .4f, .1f, LF_LIME, Color(112, 104, 92), 51, 0, .3f, .9f},
        crape{1.15f, .042f, 1.3f, 1.55f, 3.35f, 8, 4, 4, 46, .3f, .25f, LF_SHRUB, Color(126, 110, 94),
              29,    0,     .2f,  1.4f},
        pinoak{1.7f, .075f, 2.15f, 1.6f, 7.1f, 17, 5, 5, 130, .48f, -.15f, LF_PLANE, Color(150, 140, 126),
               97,   .92f,  0,     1.5f},
        silk{1.5f, .1f, 2.85f, 2.75f, 4.55f, 9, 7, 11, 260, .44f, -.3f, LF_PALM, Color(142, 130, 112),
             61,   0,   2.4f,  1.1f},
        golden{.95f, .07f, 1.05f, .9f,  3.3f, 13,           5, 5,   300, .36f, .3f, LF_CYPRESS, Color(92, 72, 58),
               23,   .55f, 0,     1.5f, 14,   {0, 0, 0, 0}, 4, .45f},
        stonepine{3.4f, .36f, 6.7f, 3.f, 13.3f, 18, 7, 9, 1150, 1.2f, .4f, LF_PINE, Color(150, 112, 92),
                  83,   0,    .55f, .55f},
        oleander{.3f, .04f, 1.35f, .5f, 2.8f, 11,           4,  6,   340, .42f, .3f, LF_EUCALYPT, Color(150, 138, 118),
                 47,  0,    .3f,   .7f, 15,   {0, 0, 0, 0}, 13, .42f},
        fruit{.62f, .1f, 2.05f, .7f,   3.55f, 12, 6, 7, 560, .42f, -.12f, LF_SHRUB, Color(122, 110, 94),
              53,   0,   .3f,   1.25f, 6};
    switch (t) {
        case I_PLANE: return plane;
        case I_LIME: return lime;
        case I_ORANGE: return orange;
        case I_GINKGO: return ginkgo;
        case I_AVENUE: return avenue;
        case I_OLIVE: return olive;
        case I_PINE: return pine;
        case I_EUCALYPT: return gum;
        case I_CYPRESS: return cypress;
        case I_CEDAR: return cedar;
        case I_SHRUB: return bush;
        case I_LINDEN: return linden;
        case I_SAPLING: return sapling;
        case I_PLUM: return plum;
        case I_POLLARD: return pollard;
        case I_BIRCH: return birch;
        case I_CRAPE: return crape;
        case I_PINOAK: return pinoak;
        case I_SILK: return silk;
        case I_GOLDEN: return golden;
        case I_STONEPINE: return stonepine;
        case I_OLEANDER: return oleander;
        case I_FRUIT: return fruit;
        default: return oak;
    }
}
// One smooth skin along a bent line.
static void sweep(Mesh& m, const std::vector<vec3>& p, const std::vector<float>& r, int sides, Color c) {
    vec3 s(1, 0, 0);
    float run = 0;
    uint32_t last = 0;
    for (size_t i = 0; i < p.size(); i++) {
        const vec3 t = normalize(p[std::min(i + 1, p.size() - 1)] - p[i ? i - 1 : 0]);
        s = s - t * dot(s, t);
        s = normalize(length(s) < .05f ? cross(t, {.3f, .1f, 1}) : s);
        const vec3 o = cross(s, t);
        if (i) run += length(p[i] - p[i - 1]);
        const uint32_t k = uint32_t(m.v.size());
        for (int j = 0; j <= sides; j++) {
            const float w = 2 * PI * float(j) / float(sides);
            const vec3 n = s * std::cos(w) + o * std::sin(w);
            m.vert(p[i] + n * r[i], n, M_BARK, w * r[0], run, c);
        }
        if (i)
            for (uint32_t j = 0; j < uint32_t(sides); j++) {
                m.tri(last + j, last + j + 1, k + j + 1);
                m.tri(last + j, k + j + 1, k + j);
            }
        last = k;
    }
}
// The planes of the avenue: a mottled trunk, a few heavy limbs that wind outwards, leaves in clumps at their ends.
static Mesh avenueTree(int lod) {
    Mesh m;
    const Plan& p = planOf(I_AVENUE);
    Rng g(808);
    const int S = lod == 0 ? 11 : lod == 1 ? 8 : 5;
    const float leaf = p.leaf * (lod == 0 ? .74f : lod == 1 ? 1.f : 1.65f);
    const int per = lod == 0 ? 44 : lod == 1 ? 24 : 7;
    std::vector<vec3> crowns;  // the middle of every clump
    auto clump = [&](vec3 c, float R) {
        Rng g(9000 + crowns.size());  // numbers of its own, so that all models have the same branches
        crowns.push_back(c);
        for (int k = 0; k < per; k++) {
            const float y = 1 - 2 * (float(k) + .5f) / float(per), a = float(k) * 2.39996f + g.range(-.3f, .3f),
                        q = std::sqrt(1 - y * y), r = g.range(.4f, 1.f);
            const vec3 d(q * std::cos(a), y, q * std::sin(a)), at = c + vec3(d.x * R, d.y * R * .74f, d.z * R) * r;
            const vec3 axis = normalize(d * .7f + onSphere(g) * .7f + vec3(0, -.1f, 0));
            vec3 side = normalize(cross(axis, onSphere(g))), face = normalize(cross(side, axis));
            const vec3 away = normalize(d + vec3(0, .45f, 0));
            if (dot(face, away) < 0) face = -face, side = -side;
            const float open = clampv(.58f + .24f * r + .16f * y + .06f * (at.y - 8) / 4, .3f, 1.f),
                        w = leaf * g.range(.4f, .56f), h = 2 * w;
            const Color col(int(255 * open), int(g.range(80, 150)), 255, p.layer);
            const vec3 n = normalize(away * .8f + face * .45f), o = at - axis * (h * .4f);
            if (lod > 1) {
                const uint32_t i = m.vert(o - side * w, n, M_LEAF, 0, 0, col);
                m.vert(o + side * w, n, M_LEAF, 1, 0, col);
                m.vert(o + axis * h + side * w, n, M_LEAF, 1, 1, col);
                m.vert(o + axis * h - side * w, n, M_LEAF, 0, 1, col);
                m.tri(i, i + 1, i + 2);
                m.tri(i, i + 2, i + 3);
                continue;
            }
            if (lod == 0) {
                pieces(m, g, o, axis, side, face, w, h, n, col);
                continue;
            }
            const vec3 mid = o + axis * h * .52f + face * h * .06f, end = o + axis * h * .95f - vec3(0, h * .1f, 0);
            const uint32_t i = m.vert(o - side * w, n, M_LEAF, 0, 0, col);
            m.vert(o + side * w, n, M_LEAF, 1, 0, col);
            m.vert(mid - side * w, n, M_LEAF, 0, .52f, col);
            m.vert(mid + side * w, n, M_LEAF, 1, .52f, col);
            m.vert(end - side * w, normalize(n + axis * .4f), M_LEAF, 0, 1, col);
            m.vert(end + side * w, normalize(n + axis * .4f), M_LEAF, 1, 1, col);
            for (uint32_t q2 : {0u, 1u, 3u, 0u, 3u, 2u, 2u, 3u, 5u, 2u, 5u, 4u}) m.i.push_back(i + q2);
        }
    };
    std::function<void(vec3, vec3, float, float, int)> limb = [&](vec3 s, vec3 d, float r, float len, int depth) {
        const int n = depth == 0 ? 8 : 5, sides = std::max(3, S - 2 * depth), skip = lod > 1 ? 2 : 1;
        std::vector<vec3> line{s - d * (r * .6f)};
        std::vector<float> girth{r * 1.12f};
        for (int i = 0; i < n; i++) {
            const float t = float(i + 1) / float(n);
            d = normalize(d + onSphere(g) * (depth ? .3f : .27f) + vec3(0, depth ? .1f : t > .6f ? .22f : -.02f, 0));
            const vec3 e = s + d * (len / float(n));
            const float r1 = r * (depth ? .78f : .875f);
            if ((n - 1 - i) % skip == 0) {
                line.push_back(e);
                girth.push_back(r1);
            }
            if (depth < 2 && i + 1 < n && (depth ? i == n / 2 : i >= 3)) {
                const vec3 side = normalize(cross(d, onSphere(g)));
                limb(e, normalize(d * .5f + side * .85f + vec3(0, .35f, 0)), r1 * (depth ? .6f : .56f),
                     len * g.range(.36f, .5f), depth + 1);
            }
            if (depth && i + 1 == n / 2 + 1 && lod < 2) clump(e, .85f);
            s = e;
            r = r1;
        }
        if (lod < 2 || depth < 2) sweep(m, line, girth, sides, p.bark);
        if (lod < 2 || depth < 2) clump(s, depth ? 1.1f : 1.35f);
    };
    // trunk, wide at the foot and swollen where it forks
    sweep(m,
          {{0, -.5f, 0},
           {.01f, 0, 0},
           {.02f, .3f, 0},
           {.03f, .8f, .02f},
           {.08f, 1.9f, .04f},
           {.04f, 3.1f, .09f},
           {.09f, 4.1f, .06f},
           {.12f, 4.75f, .04f}},
          {.64f, .57f, .47f, .41f, .375f, .355f, .385f, .27f}, S + 3, p.bark);
    for (int k = 0; k < 5; k++) {
        const float a = float(k) * 2 * PI / 5 + g.range(-.3f, .3f), up = g.range(.55f, 1.05f);
        limb(vec3(.1f, k < 2 ? 4.05f : 4.55f, .05f) + vec3(std::cos(a), 0, std::sin(a)) * .14f,
             normalize(vec3(std::cos(a), up, std::sin(a))), g.range(.17f, .23f), g.range(5.2f, 6.6f), 0);
    }
    limb({.12f, 4.6f, .04f}, normalize(vec3(.1f, 1, -.1f)), .23f, 5.2f, 0);
    // more clumps close the dome, so that the crowns of neighbours meet over the road; a few gaps stay
    for (int k = 0; k < 74; k++) {
        const float y = 1.f - 1.22f * (float(k) + .5f) / 74, q = std::sqrt(std::max(0.f, 1 - y * y)),
                    a = float(k) * 2.39996f + g.range(-.25f, .25f), r = g.range(.74f, .97f);
        const vec3 c(.1f + 5.5f * r * q * std::cos(a), 8.f + (y > 0 ? 4.1f : 2.6f) * r * y, 5.5f * r * q * std::sin(a));
        float near = 1e9f;
        vec3 from = c;
        for (vec3 o : crowns)
            if (const float d = length(o - c); d < near) near = d, from = o;
        if (near < 1.35f || g.chance(.12f)) continue;
        if (lod < 2 && near < 4.5f)
            sweep(m, {from, mix(from, c, .5f) + vec3(0, .18f, 0), c}, {.045f, .03f, .012f}, 4, p.bark);
        clump(c, g.range(.95f, 1.25f));
    }
    return m;
}
// A ginkgo: a straight stem and long arms that climb from it, each in a narrow sleeve of leaves, with air between them.
static Mesh ginkgoTree(int lod) {
    Mesh m;
    const Plan& p = planOf(I_GINKGO);
    Plan q = p;  // for the light on the leaves a sleeve is a small crown of its own
    q.wide = .62f, q.low = -.62f, q.high = .62f;
    Rng g(4107);
    const int S = lod == 0 ? 10 : lod == 1 ? 7 : 4;
    const float step = lod == 0 ? .066f : lod == 1 ? .11f : .42f, size = lod == 0 ? .31f : lod == 1 ? .4f : .85f;
    uint64_t sleeves = 0;
    auto stem = [](float y) { return vec3(.05f * std::sin(y * .9f), y, .05f * std::sin(y * .7f + 1)); };
    auto sleeve = [&](vec3 a, vec3 b, float from) {
        Rng l(700 + sleeves++);  // numbers of its own, so that all models have the same branches
        const vec3 d = normalize(b - a);
        const int n = std::max(1, int(length(b - a) * (1 - from) / step + .5f));
        for (int k = 0; k < n; k++) {
            const vec3 at = mix(a, b, lerp(from, 1.f, (float(k) + l.f()) / float(n)));
            vec3 o = onSphere(l);
            o = normalize(o - d * dot(o, d) + vec3(0, .12f, 0));
            branchlet(m, l, q, at - o * .05f, d * l.range(.15f, .9f) + o * .9f + vec3(0, .12f, 0),
                      size * l.range(.75f, 1.15f), at - o * .12f - vec3(0, .14f, 0), lod < 2, lod == 0);
        }
    };
    std::vector<vec3> line;
    std::vector<float> girth;
    for (int k = 0, n = lod < 2 ? 12 : 5; k <= n; k++) {
        const float t = float(k) / float(n);
        line.push_back(stem(lerp(-.4f, 9.6f, t)));
        girth.push_back(lerp(p.girth, .012f, std::pow(t, .85f)) * (k ? 1.f : 1.25f));
    }
    sweep(m, line, girth, S, p.bark);
    const int N = 27;
    for (int k = 0; k < N; k++) {
        const float t = (float(k) + .5f) / N, y = lerp(2.25f, 9.f, std::pow(t, 1.08f)),
                    az = float(k) * 2.39996f + g.range(-.5f, .5f), rise = lerp(.24f, 1.2f, t) + g.range(-.14f, .14f),
                    reach = (t < .2f ? lerp(2.3f, 3.f, t / .2f) : lerp(3.f, .5f, std::pow((t - .2f) / .8f, 1.1f))) *
                            g.range(.62f, 1.1f),
                    len = reach / std::max(.42f, std::cos(rise)), r = lerp(.042f, .02f, t);
        const vec3 d(std::cos(az) * std::cos(rise), std::sin(rise), std::sin(az) * std::cos(rise)),
            s = stem(y), mid = s + d * (len * .5f) - vec3(0, len * .035f, 0), e = s + d * len + vec3(0, len * .05f, 0);
        sweep(m, {s, mid, e}, {r, r * .62f, .006f}, std::max(3, S - 4), p.bark);
        sleeve(s, mid, .3f);
        sleeve(mid, e, 0);
        const vec3 across = normalize(cross(d, {0, 1, 0}));
        const int n = reach > 1.7f ? 5 : reach > 1 ? 3 : 1;
        for (int j = 0; j < n; j++) {
            const float u = lerp(.28f, .88f, (float(j) + g.range(.3f, .7f)) / float(n)), L = len * g.range(.17f, .36f),
                        way = (j + k) % 2 ? 1.f : -1.f;
            const vec3 a = u < .5f ? mix(s, mid, u * 2) : mix(mid, e, u * 2 - 1),
                       b = a + normalize(d + across * (way * g.range(.5f, 1.1f)) + vec3(0, g.range(-.05f, .5f), 0)) * L;
            if (lod < 2) sweep(m, {a, b}, {r * .4f, .005f}, 3, p.bark);
            sleeve(a, b, .1f);
        }
    }
    sleeve(stem(4.5f), stem(9.6f), 0);
    return m;
}
// A street tree that is cut back every winter: a thick crooked trunk that forks low, stumps with swollen heads, and
// from these a few arching sprays with small leaves in rows, so that the sky shows through.
static Mesh pollardTree(int lod) {
    Mesh m;
    const Plan& p = planOf(I_POLLARD);
    Rng g(5151), l(733);
    const int S = lod == 0 ? 11 : lod == 1 ? 8 : 5;
    sweep(m,
          {{0, -.4f, 0},
           {.01f, 0, .01f},
           {.05f, .45f, -.03f},
           {-.01f, 1.05f, .05f},
           {.05f, 1.55f, .02f},
           {.03f, 1.95f, 0}},
          {.25f, .2f, .165f, .155f, .185f, .13f}, S, p.bark);
    const vec3 middle(0, 3.f, 0);
    auto spray = [&](vec3 s, vec3 d, float L) {
        const vec3 e = s + d * L - vec3(0, .2f * L, 0), k = s + d * (L * .5f) + vec3(0, .08f * L, 0);
        auto at = [&](float t) { return mix(mix(s, k, t), mix(k, e, t), t); };
        if (lod < 2) sweep(m, {s, at(.35f), at(.7f), e}, {.022f, .014f, .009f, .003f}, 4, Color(120, 128, 84));
        const vec3 side = normalize(cross(d, {0, 1, 0}));
        const int n = lod == 0 ? 11 : lod == 1 ? 7 : 3;
        for (int i = 0; i < n; i++) {
            const float t = lerp(.22f, 1.f, (float(i) + l.f()) / float(n)), way = i & 1 ? 1.f : -1.f;
            branchlet(m, l, p, at(t), d * .55f + side * (way * l.range(.5f, 1.f)) + vec3(0, l.range(-.25f, .25f), 0),
                      p.leaf * (lod == 2 ? 1.7f : 1) * l.range(.8f, 1.2f), middle, lod < 2, lod == 0);
        }
    };
    for (int k = 0; k < 4; k++) {
        const float a = float(k) * 1.75f + g.range(-.3f, .3f), lean = k == 3 ? .95f : g.range(.45f, .75f);
        vec3 s(.03f, k == 3 ? 1.5f : 1.85f, 0), d = normalize(vec3(std::cos(a) * lean, 1, std::sin(a) * lean));
        std::vector<vec3> line{s - d * .1f, s};
        std::vector<float> girth{.13f, k == 3 ? .07f : .115f};
        const int n = k == 3 ? 2 : 4;
        for (int i = 0; i < n; i++) {
            d = normalize(d + vec3(g.range(-.55f, .55f), .35f, g.range(-.55f, .55f)));
            s = s + d * g.range(.36f, .52f);
            line.push_back(s);
            girth.push_back(girth.back() * (i + 1 == n ? 1.22f : .88f));
            if (i == 1 && n > 2)
                for (int j = 0; j < 2; j++) {
                    const float b = a + g.range(-1.6f, 1.6f);
                    spray(s, normalize(vec3(std::cos(b), g.range(.2f, .7f), std::sin(b))), g.range(.5f, .8f));
                }
        }
        line.push_back(s + d * .07f);
        girth.push_back(girth.back() * .55f);
        sweep(m, line, girth, std::max(4, S - 2), p.bark);
        const int N = n > 2 ? 6 : 3;
        for (int j = 0; j < N; j++) {
            const float b = float(j) * 2 * PI / float(N) + g.range(-.4f, .4f), up = g.range(.15f, 1.f);
            spray(s, normalize(vec3(std::cos(b), up, std::sin(b))), g.range(.65f, 1.2f));
        }
    }
    return m;
}
float crownWidth(IT t) { return 2 * planOf(t).wide + planOf(t).leaf * .7f; }

static Color leafC(Color c, int layer) { return c.withA(layer); }
static void card(Mesh& m, vec3 c, vec3 x, vec3 y, vec3 n, Color col) {
    uint32_t k = m.vert(c - x - y, n, M_LEAF, 0, 0, col);
    m.vert(c + x - y, n, M_LEAF, 1, 0, col);
    m.vert(c + x + y, n, M_LEAF, 1, 1, col);
    m.vert(c - x + y, n, M_LEAF, 0, 1, col);
    m.tri(k, k + 1, k + 2);
    m.tri(k, k + 2, k + 3);
}
static Mesh palm(int lod) {
    Mesh m;
    Rng g(11);
    for (int k = 0; k < 6; k++)
        m.tube({.05f * k * k * .1f, k * 1.05f - (k ? 0 : .4f), 0}, {.05f * (k + 1) * (k + 1) * .1f, (k + 1) * 1.05f, 0},
               .3f - .012f * k, .3f - .012f * (k + 1), lod ? 5 : 9, M_BARK, Color(168, 146, 118));
    vec3 c(.18f, 6.35f, 0);
    int n = lod ? 16 : 30;
    for (int k = 0; k < n; k++) {
        float a = k * 2.4f, up = .95f - 1.35f * float(k) / n;
        vec3 d(std::cos(a), 0, std::sin(a)), s(-d.z, 0, d.x), p = c;
        float L = 2.7f;
        const int K = 4;
        vec3 dir = normalize(d + vec3(0, up, 0));
        for (int q = 0; q < K; q++) {
            vec3 e = p + dir * (L / K);
            float w = .52f;
            int v = int(150 + 100 * clampv(.5f + dir.y, 0.f, 1.f));
            vec3 nn = normalize(cross(s, dir) * -1.f + vec3(0, .6f, 0));
            if (nn.y < 0) nn = -nn;
            Color col = leafC(Color(v, 128, 255), LF_PALM);
            uint32_t i = m.vert(p - s * w, nn, M_LEAF, float(q) / K, 0, col);
            m.vert(e - s * w, nn, M_LEAF, float(q + 1) / K, 0, col);
            m.vert(e + s * w, nn, M_LEAF, float(q + 1) / K, 1, col);
            m.vert(p + s * w, nn, M_LEAF, float(q) / K, 1, col);
            m.tri(i, i + 1, i + 2);
            m.tri(i, i + 2, i + 3);
            p = e;
            dir = normalize(dir + vec3(0, -.34f, 0));
        }
    }
    return m;
}

static void bar(Mesh& m, vec3 a, vec3 b, float r, Color c, Mat mt = M_PLAIN, int s = 5) {
    m.tube(a, b, r, r, s, mt, c);
}
static void block(Mesh& m, vec3 lo, vec3 hi, Mat mt, Color c) {
    m.box({(lo.x + hi.x) / 2, -(lo.z + hi.z) / 2}, {1, 0}, (hi.x - lo.x) / 2, (hi.z - lo.z) / 2, lo.y, hi.y, mt, c);
}

// The blue plate of a pedestrian crossing. `P` puts a point of it in its place: how far out of the plate, how high, how
// far to its left.
template <class F> static void crossingPlate(Mesh& m, F P) {
    const Color blue(22, 72, 156), ink(18, 18, 20), white(240, 240, 238);
    const vec3 n = normalize(P(1, 0, 0) - P(0, 0, 0));
    auto plate = [&](float x0, float x1, Mat mat, Color c) {
        const vec3 a = P(x0, 2.18f, -.33f), b = P(x1, 2.84f, .33f);
        block(m, {std::min(a.x, b.x), a.y, std::min(a.z, b.z)}, {std::max(a.x, b.x), b.y, std::max(a.z, b.z)}, mat, c);
    };
    plate(.03f, .05f, M_PLAIN, blue);
    plate(.02f, .03f, M_STEEL, Color(140, 144, 146));
    const uint32_t f = m.vert(P(.053f, 2.25f, .27f), n, M_PLAIN, 0, 0, white);
    m.vert(P(.053f, 2.25f, -.27f), n, M_PLAIN, 1, 0, white);
    m.vert(P(.053f, 2.77f, 0), n, M_PLAIN, .5f, 1, white);
    m.tri(f, f + 1, f + 2);
    // somebody walking
    auto limb = [&](float y0, float z0, float y1, float z1, float r) {
        const vec2 d = normalize(vec2(y1 - y0, z1 - z0)), e(-d.y, d.x);
        const float x = .056f;
        m.quad(P(x, y0 + e.x * r, z0 + e.y * r), P(x, y0 - e.x * r, z0 - e.y * r), P(x, y1 - e.x * r, z1 - e.y * r),
               P(x, y1 + e.x * r, z1 + e.y * r), n, M_PLAIN, ink, {0, 0}, {1, 1});
    };
    limb(2.6f, 0, 2.56f, 0, .024f);
    limb(2.53f, .005f, 2.42f, -.005f, .026f);
    limb(2.42f, -.005f, 2.29f, .07f, .014f);
    limb(2.42f, -.005f, 2.29f, -.07f, .014f);
    limb(2.51f, 0, 2.42f, .075f, .011f);
    limb(2.51f, 0, 2.43f, -.07f, .011f);
    for (int k = -2; k <= 2; k++) limb(2.265f, k * .09f - .022f, 2.265f, k * .09f + .022f, .009f);
}

Mesh propMesh(IT t, int lod) {
    Mesh m;
    const Color steel(92, 98, 100), conc(196, 192, 182), white(238, 238, 234);
    switch (t) {
        case I_PALM: return palm(std::max(0, lod - 1));
        case I_OAK:
        case I_PLANE:
        case I_LIME:
        case I_ORANGE:
        case I_PINE:
        case I_EUCALYPT:
        case I_CYPRESS:
        case I_CEDAR:
        case I_OLIVE:
        case I_LINDEN:
        case I_SAPLING:
        case I_PLUM:
        case I_BIRCH:
        case I_CRAPE:
        case I_PINOAK:
        case I_SILK:
        case I_GOLDEN:
        case I_STONEPINE:
        case I_OLEANDER:
        case I_FRUIT:
        case I_SHRUB: return grow(planOf(t), lod);
        case I_AVENUE: return avenueTree(lod);
        case I_POLLARD: return pollardTree(lod);
        case I_GINKGO: return ginkgoTree(lod);
        case I_VINE: {  // one 5 m length of trellis
            Rng g(21);
            if (lod) {  // from afar: posts, and a few large tufts of leaves
                for (float x : {-2.5f, 0.f})
                    block(m, {x - .05f, -.3f, -.05f}, {x + .05f, 1.95f, .05f}, M_PLAIN, Color(150, 140, 122));
                for (int k = 0; k < 10; k++) {
                    const float z = k & 1 ? 1.f : -1.f, x = -2.5f + (k + .5f) * .5f;
                    card(m, {x, g.range(1.42f, 1.62f), .1f * z}, vec3(1, 0, 0) * .55f,
                         normalize(vec3(0, 1, -.25f * z)) * .56f, normalize(vec3(g.range(-.3f, .3f), .75f, z * .7f)),
                         leafC(Color(150 + int(105 * g.f()), int(g.range(90, 165)), 255), LF_VINE));
                }
                return m;
            }
            for (float x : {-2.5f, 0.f}) bar(m, {x, -.3f, 0}, {x, 1.95f, 0}, .045f, Color(150, 140, 122), M_PLAIN, 4);
            for (float y : {1.05f, 1.85f}) bar(m, {-2.5f, y, 0}, {2.5f, y, 0}, .008f, steel, M_PLAIN, 3);
            for (int k = 0; k < 3; k++) {
                float x = -2 + k * 1.7f;
                m.tube({x, -.2f, 0}, {x + .1f, 1, .03f}, .04f, .03f, 4, M_BARK, Color(120, 98, 80));
            }
            for (int k = 0; k < 46; k++) {
                const float x = -2.5f + (k + g.f()) * 5 / 46, y = g.range(.95f, 1.8f), z = g.f() < .5f ? -1.f : 1.f;
                const vec3 a = normalize(vec3(g.range(-.8f, .8f), g.range(-.35f, .9f), z * g.range(.1f, .9f))),
                           X = normalize(cross(a, {.2f, .1f, z}));
                card(m, vec3(x, y, .06f * z) + a * .26f, X * .27f, a * .29f,
                     normalize(vec3(g.range(-.4f, .4f), .75f, z * .7f)),
                     leafC(Color(150 + int(105 * g.f()), int(g.range(90, 165)), 255), LF_VINE));
            }
            return m;
        }
        case I_HEDGE: {
            m.box({0, 0}, {1, 0}, .82f, .3f, -.2f, 1.32f, M_HEDGE, Color(182, 214, 140));
            if (lod) return m;
            Rng g(4);
            for (int k = 0; k < 34; k++) {
                const float z = k % 3 == 2 ? 0.f : k & 1 ? 1.f : -1.f;
                const vec3 a = normalize(vec3(g.range(-.6f, .6f), z == 0 ? 1.f : g.range(.1f, .8f), z * .8f)),
                           X = normalize(cross(a, {.3f, .2f, z == 0 ? 1.f : z}));
                card(m, vec3(g.range(-.8f, .8f), z == 0 ? 1.22f : g.range(.2f, 1.2f), z * .24f) + a * .11f, X * .17f,
                     a * .17f, normalize(a + vec3(0, .4f, 0)),
                     leafC(Color(150 + int(105 * g.f()), int(g.range(90, 165)), 255), LF_SHRUB));
            }
            return m;
        }
        case I_LAMP: {
            m.tube({0, -.2f, 0}, {0, 8, 0}, .09f, .055f, 8, M_PLAIN, steel);
            m.tube({0, 0, 0}, {0, .9f, 0}, .13f, .11f, 8, M_PLAIN, steel);
            bar(m, {0, 7.95f, 0}, {1.7f, 8.35f, 0}, .035f, steel);
            block(m, {1.45f, 8.28f, -.13f}, {2.1f, 8.4f, .13f}, M_PLAIN, steel);
            m.quad({1.52f, 8.275f, -.1f}, {2.04f, 8.275f, -.1f}, {2.04f, 8.275f, .1f}, {1.52f, 8.275f, .1f}, {0, -1, 0},
                   M_LAMP, white, {0, 0}, {1, 1});
            return m;
        }
        case I_LAMP2: {  // dark post with two discs of light at different heights
            const Color ir(92, 95, 96);
            m.tube({0, -.2f, 0}, {0, 4.95f, 0}, .072f, .055f, 12, M_PLAIN, ir, true);
            for (int k = 0; k < 2; k++) {
                const float s = k ? -1.f : 1.f, y = k ? 4.6f : 4.77f, R = .33f, x = s * (R + .24f);
                bar(m, {0, y - .02f, 0}, {x, y + .02f, 0}, .022f, ir, M_PLAIN, 6);
                m.tube({x, y - .02f, 0}, {x, y + .035f, 0}, R, R * .93f, 22, M_PLAIN, ir, true);
                m.tube({x, y + .035f, 0}, {x, y + .075f, 0}, R * .93f, R * .5f, 22, M_PLAIN, ir, true);
                m.tube({x, y - .02f, 0}, {x, y - .022f, 0}, R, R * .8f, 22, M_PLAIN, ir);
                m.tube({x, y - .018f, 0}, {x, y - .024f, 0}, R * .8f, R * .8f, 22, M_LAMP, white, true);
            }
            return m;
        }
        case I_POLE: {
            m.tube({0, -.5f, 0}, {0, 10, 0}, .17f, .11f, 8, M_CONCRETE, conc);
            block(m, {-.06f, 9.3f, -1.35f}, {.06f, 9.42f, 1.35f}, M_PLAIN, steel);
            for (float z : {-1.15f, 0.f, 1.15f})
                m.tube({0, z == 0 ? 10.f : 9.42f, z}, {0, z == 0 ? 10.2f : 9.64f, z}, .05f, .07f, 6, M_PLAIN,
                       Color(110, 62, 44));
            return m;
        }
        case I_LAMP3: {
            const Color g(150, 153, 154);
            m.tube({0, -.2f, 0}, {0, 7.1f, 0}, .075f, .045f, 10, M_PLAIN, g, true);
            m.tube({0, 0, 0}, {0, .55f, 0}, .095f, .095f, 10, M_PLAIN, g, true);
            m.tube({0, 7.05f, 0}, {.12f, 7.2f, 0}, .035f, .035f, 6, M_PLAIN, Color(70, 73, 75), true);
            const vec3 d = normalize(vec3(1, .2f, 0)), u = normalize(vec3(-.2f, 1, 0)), a(.06f, 7.18f, 0);
            auto P = [&](float x, float y, float z) { return a + d * x + u * y + vec3(0, 0, z); };
            const vec3 b[8] = {P(0, 0, -.14f),   P(.5f, 0, -.14f),     P(.5f, 0, .14f),     P(0, 0, .14f),
                               P(0, .1f, -.12f), P(.48f, .06f, -.12f), P(.48f, .06f, .12f), P(0, .1f, .12f)};
            const int F[5][4] = {{4, 7, 6, 5}, {0, 4, 5, 1}, {1, 5, 6, 2}, {2, 6, 7, 3}, {3, 7, 4, 0}};
            for (auto& f : F) m.quad(b[f[0]], b[f[1]], b[f[2]], b[f[3]], M_PLAIN, Color(74, 77, 79));
            m.quad(b[0], b[1], b[2], b[3], M_PLAIN, Color(74, 77, 79));
            m.quad(P(.1f, -.005f, -.1f), P(.45f, -.005f, -.1f), P(.45f, -.005f, .1f), P(.1f, -.005f, .1f), u * -1.f,
                   M_LAMP, white, {0, 0}, {1, 1});
            return m;
        }
        case I_GLOBE: {
            const Color g(134, 139, 142);
            m.tube({0, -.2f, 0}, {0, 3.88f, 0}, .045f, .036f, 10, M_PLAIN, g, true);
            m.tube({0, 0, 0}, {0, .95f, 0}, .062f, .06f, 10, M_PLAIN, Color(104, 109, 113), true);
            m.tube({0, 3.8f, 0}, {0, 3.9f, 0}, .05f, .09f, 12, M_PLAIN, Color(84, 88, 90), true);
            const float R = .25f, y0 = 4.1f;
            const int K = lod ? 4 : 7, N = lod ? 10 : 20;
            for (int k = 0; k < 2 * K; k++) {  // clear glass below, a mirror above
                const float a = PI * float(k) / float(2 * K), b = PI * float(k + 1) / float(2 * K);
                m.tube({0, y0 - R * std::cos(a), 0}, {0, y0 - R * std::cos(b), 0}, R * std::sin(a) + .001f,
                       R * std::sin(b) + .001f, N, k < K ? M_LAMP : M_STEEL,
                       k < K ? Color(206, 216, 222) : Color(224, 228, 231));
            }
            return m;
        }
        case I_POST:
        case I_POSTLAMP: {
            const Color c(158, 152, 141);
            m.tube({0, -.4f, 0}, {0, 8.7f, 0}, .15f, .095f, 8, M_CONCRETE, c);
            m.box({0, 0}, {1, 0}, .1f, .1f, 8.68f, 8.72f, M_CONCRETE, c, true);
            for (float y : {7.6f, 8.05f, 8.4f})  // hooks and clamps for the cables
                m.tube({0, y, 0}, {0, y + .07f, 0}, .125f, .125f, 8, M_STEEL, Color(92, 94, 94));
            if (t == I_POSTLAMP) {
                bar(m, {.1f, 7.9f, 0}, {1.35f, 8.35f, 0}, .026f, steel);
                m.tube({1.25f, 8.32f, 0}, {1.85f, 8.42f, 0}, .07f, .11f, 8, M_PLAIN, Color(196, 198, 196), true);
                m.quad({1.38f, 8.255f, -.08f}, {1.82f, 8.305f, -.08f}, {1.82f, 8.305f, .08f}, {1.38f, 8.255f, .08f},
                       {0, -1, 0}, M_LAMP, white, {0, 0}, {1, 1});
            }
            return m;
        }
        case I_TOWER: {
            auto L = [&](float y) { return lerp(1.5f, .3f, clampv(y / 15.f, 0.f, 1.f)); };
            const Color g(158, 162, 162);
            float ys[] = {0, 3.2f, 6, 8.6f, 11, 13.2f, 15.2f, 17.4f};
            for (int s = 0; s < 4; s++) {
                float a = s & 1 ? 1.f : -1.f, b = s & 2 ? 1.f : -1.f;
                bar(m, {a * L(0), -.4f, b * L(0)}, {a * L(15), 15, b * L(15)}, .06f, g, M_PLAIN, 4);
                bar(m, {a * .3f, 15, b * .3f}, {a * .12f, 18, b * .12f}, .05f, g, M_PLAIN, 4);
            }
            for (int k = 0; k < 7; k++) {
                float y0 = ys[k], y1 = ys[k + 1], p = L(y0), q = L(y1);
                for (int s = 0; s < 4; s++) {
                    auto C = [&](int i, float h, float y) {
                        static const float X[] = {-1, 1, 1, -1}, Z[] = {-1, -1, 1, 1};
                        return vec3(X[i & 3] * h, y, Z[i & 3] * h);
                    };
                    bar(m, C(s, p, y0), C(s + 1, q, y1), .028f, g, M_PLAIN, 3);
                    bar(m, C(s + 1, p, y0), C(s, q, y1), .028f, g, M_PLAIN, 3);
                    bar(m, C(s, q, y1), C(s + 1, q, y1), .028f, g, M_PLAIN, 3);
                }
            }
            for (float y : {15.2f, 17.f}) {
                bar(m, {0, y, -1.7f}, {0, y, 1.7f}, .05f, g, M_PLAIN, 4);
                bar(m, {0, y - .8f, 0}, {0, y, 1.7f}, .03f, g, M_PLAIN, 3);
                bar(m, {0, y - .8f, 0}, {0, y, -1.7f}, .03f, g, M_PLAIN, 3);
            }
            return m;
        }
        case I_BENCH: {  // a long seat of red-brown slats, a shorter back, two bent legs of dark steel
            const Color w(142, 84, 60), dark(58, 60, 62);
            for (int k = 0; k < 5; k++) {
                const float z = -.24f + .1f * float(k);
                block(m, {-1.3f, .425f + (k ? 0.f : -.008f), z - .042f}, {1.3f, .462f + (k ? 0.f : -.008f), z + .042f},
                      M_WOOD, w.scale(.92f + .04f * float((k * 7) % 4)));
            }
            for (int k = 0; k < 3; k++) {  // the back leans
                const float y = .6f + .115f * float(k), z = .235f + .03f * float(k);
                m.quad({-.64f, y, z}, {-.64f, y + .09f, z + .024f}, {.64f, y + .09f, z + .024f}, {.64f, y, z},
                       {0, .25f, -.97f}, M_WOOD, w, {0, 0}, {.09f, 1.28f});
                m.quad({.64f, y, z + .032f}, {.64f, y + .09f, z + .056f}, {-.64f, y + .09f, z + .056f},
                       {-.64f, y, z + .032f}, {0, -.25f, .97f}, M_WOOD, w.scale(.95f), {0, 0}, {.09f, 1.28f});
                m.quad({-.64f, y + .09f, z + .024f}, {-.64f, y + .09f, z + .056f}, {.64f, y + .09f, z + .056f},
                       {.64f, y + .09f, z + .024f}, {0, 1, 0}, M_WOOD, w, {0, 0}, {.03f, 1.28f});
            }
            for (float x : {-.52f, .52f}) {
                const vec3 way[] = {{x, 0, -.2f},  {x, .02f, .06f},  {x, .12f, .16f},
                                    {x, .4f, .2f}, {x, .62f, .275f}, {x, .95f, .36f}};
                for (int k = 0; k < 5; k++) bar(m, way[k], way[k + 1], .022f, dark, M_STEEL, 6);
                bar(m, {x, .4f, .2f}, {x, .41f, -.27f}, .02f, dark, M_STEEL, 6);
            }
            return m;
        }
        case I_BINS: {
            const Color c[3] = {Color(38, 96, 168), Color(226, 186, 44), Color(44, 132, 70)};
            for (int k = 0; k < 3; k++) {
                float x = (k - 1) * 1.55f;
                block(m, {x - .66f, .05f, -.62f}, {x + .66f, 1.5f, .62f}, M_PLAIN, c[k]);
                block(m, {x - .7f, 1.5f, -.66f}, {x + .7f, 1.62f, .66f}, M_PLAIN, c[k].scale(.8f));
                m.tube({x, 1.12f, .6f}, {x, 1.12f, .66f}, .17f, .17f, 10, M_PLAIN, Color(24, 24, 26), true);
            }
            return m;
        }
        case I_BUSSTOP: {
            for (float x : {-1.9f, 1.9f})
                for (float z : {-.6f, .6f}) bar(m, {x, 0, z}, {x, 2.4f, z}, .04f, steel);
            block(m, {-2.1f, 2.4f, -.85f}, {2.1f, 2.5f, .85f}, M_PLAIN, Color(70, 78, 80));
            m.quad({-1.9f, .3f, -.6f}, {1.9f, .3f, -.6f}, {1.9f, 2.2f, -.6f}, {-1.9f, 2.2f, -.6f}, {0, 0, 1}, M_RAIL,
                   Color(170, 196, 200, 60), {0, 0}, {3.8f, 1.9f});
            block(m, {-1.3f, .42f, -.5f}, {1.3f, .47f, -.12f}, M_WOOD, Color(150, 104, 66));
            bar(m, {2.5f, 0, .5f}, {2.5f, 2.6f, .5f}, .035f, steel);
            block(m, {2.28f, 2.1f, .48f}, {2.72f, 2.6f, .52f}, M_PLAIN, Color(40, 88, 160));
            return m;
        }
        case I_MAST: {
            m.tube({0, -.5f, 0}, {0, 18, 0}, .2f, .1f, 8, M_PLAIN, Color(176, 180, 180));
            block(m, {-.12f, 17.2f, -1.5f}, {.12f, 17.35f, 1.5f}, M_PLAIN, steel);
            for (float z : {-1.2f, -.4f, .4f, 1.2f})
                block(m, {.1f, 17.3f, z - .24f}, {.36f, 17.75f, z + .24f}, M_LAMP, white);
            return m;
        }
        case I_TOMB: {
            block(m, {-1.05f, 0, -.5f}, {1.05f, .42f, .5f}, M_GRANITE, Color(210, 206, 200));
            block(m, {-1, .42f, -.45f}, {1, .5f, .45f}, M_SOLAR, Color(64, 62, 64));
            block(m, {.86f, .5f, -.42f}, {.98f, 1.15f, .42f}, M_GRANITE, Color(226, 222, 216));
            block(m, {.9f, 1.15f, -.04f}, {.95f, 1.62f, .04f}, M_GRANITE, white);
            block(m, {.9f, 1.4f, -.18f}, {.95f, 1.47f, .18f}, M_GRANITE, white);
            return m;
        }
        case I_ZEBRA:  // the plate faces along +x
            m.tube({0, -.3f, 0}, {0, 2.85f, 0}, .03f, .03f, 8, M_STEEL, Color(176, 180, 182));
            crossingPlate(m, [](float out, float y, float to) { return vec3(out, y, to); });
            return m;
        case I_ZEBRALAMP: {  // dark post beside a crossing: a lamp over the street, along +x, and the plate, facing -z
            const Color ir(62, 65, 68);
            m.box({0, 0}, {1, 0}, .06f, .06f, -.2f, 4.62f, M_PLAIN, ir);
            m.box({0, 0}, {1, 0}, .15f, .15f, -.2f, .02f, M_PLAIN, Color(150, 152, 150));
            block(m, {-.06f, 4.62f, -.05f}, {.42f, 4.7f, .05f}, M_PLAIN, ir);
            block(m, {.24f, 4.7f, -.1f}, {.9f, 4.78f, .1f}, M_PLAIN, ir);
            m.quad({.34f, 4.695f, -.08f}, {.86f, 4.695f, -.08f}, {.86f, 4.695f, .08f}, {.34f, 4.695f, .08f}, {0, -1, 0},
                   M_LAMP, white, {0, 0}, {1, 1});
            for (float y : {2.45f, 2.78f}) block(m, {.05f, y, -.03f}, {.62f, y + .03f, 0}, M_STEEL, Color(140, 144, 146));
            crossingPlate(m, [](float out, float y, float to) { return vec3(.4f + to, y + .1f, -out - .01f); });
            return m;
        }
        case I_YIELD: {
            m.tube({0, -.3f, 0}, {0, 2.75f, 0}, .03f, .03f, 8, M_STEEL, Color(176, 180, 182));
            for (int k = 0; k < 3; k++) {
                const float r = k == 0 ? .5f : k == 1 ? .49f : .33f, x = k == 0 ? .028f : .032f + .004f * k;
                const vec3 n(k ? 1.f : -1.f, 0, 0);
                const Color c = k == 0 ? Color(150, 154, 156) : k == 1 ? Color(196, 28, 32) : white;
                const uint32_t f = m.vert({x, 2.42f - r, 0}, n, M_PLAIN, 0, 0, c);
                m.vert({x, 2.42f + r * .5f, -r * .866f}, n, M_PLAIN, 1, 0, c);
                m.vert({x, 2.42f + r * .5f, r * .866f}, n, M_PLAIN, 0, 1, c);
                m.tri(f, f + 1, f + 2);
            }
            return m;
        }
        case I_TERRACE: {
            const Color metal(150, 154, 156), seat(172, 128, 84), cloth(238, 230, 212);
            m.tube({0, 0, 0}, {0, .72f, 0}, .035f, .03f, 8, M_STEEL, metal);
            m.tube({0, 0, 0}, {0, .03f, 0}, .24f, .22f, 14, M_STEEL, metal, true);
            m.tube({0, .71f, 0}, {0, .74f, 0}, .38f, .38f, 20, M_WOOD, Color(196, 160, 118), true);
            m.tube({0, .74f, 0}, {0, 2.45f, 0}, .022f, .022f, 8, M_WOOD, seat);
            const int S = 8;
            for (int k = 0; k < S; k++) {  // parasol with a short valance
                const float a = 2 * PI * k / S, b = 2 * PI * (k + 1) / S, R = 1.35f;
                const vec3 A(std::cos(a) * R, 2.12f, std::sin(a) * R), B(std::cos(b) * R, 2.12f, std::sin(b) * R),
                    T(0, 2.52f, 0), dn(0, -.17f, 0);
                vec3 n = normalize(cross(B - T, A - T));
                if (n.y < 0) n = -n;
                m.quad(A, B, T, T, n, M_PLAIN, cloth, {0, 0}, {1, 1});
                m.quad(A + dn, B + dn, B, A, normalize(vec3(A.x + B.x, 0, A.z + B.z)), M_PLAIN, cloth.scale(.92f),
                       {0, 0}, {1, .17f});
            }
            for (int k = 0; k < 4; k++) {
                const float a = PI / 4 + k * PI / 2 + (k & 1 ? .16f : -.1f), c = std::cos(a), s = std::sin(a);
                auto P = [&](float out, float side, float y) {
                    return vec3(c * out - s * side, y, s * out + c * side);
                };
                const float r = .66f;
                for (int q = 0; q < 4; q++) {
                    const float o = r + (q & 1 ? .19f : -.19f), e = q & 2 ? .19f : -.19f;
                    bar(m, P(o, e, 0), P(o, e, q & 1 ? .88f : .45f), .012f, metal, M_STEEL, 4);
                }
                m.quad(P(r - .2f, -.2f, .455f), P(r - .2f, .2f, .455f), P(r + .2f, .2f, .455f), P(r + .2f, -.2f, .455f),
                       {0, 1, 0}, M_WOOD, seat, {0, 0}, {.4f, .4f});
                m.quad(P(r + .2f, -.2f, .62f), P(r + .2f, .2f, .62f), P(r + .22f, .2f, .88f), P(r + .22f, -.2f, .88f),
                       {-c, 0, -s}, M_WOOD, seat, {0, 0}, {.4f, .26f});
            }
            return m;
        }
        case I_LITTER: {  // a box with a rounded hood, open on both sides
            const Color g(112, 104, 96), in(24, 24, 26);
            block(m, {-.2f, .06f, -.17f}, {.2f, .74f, .17f}, M_STEEL, g);
            block(m, {-.17f, 0, -.14f}, {.17f, .06f, .14f}, M_STEEL, g.scale(.6f));
            for (float x : {-.19f, .19f}) block(m, {x - .012f, .74f, -.17f}, {x + .012f, .94f, .17f}, M_STEEL, g);
            block(m, {-.17f, .7f, -.14f}, {.17f, .745f, .14f}, M_PLAIN, in);
            const int K = 6;
            for (int k = 0; k < K; k++) {  // the hood is an arch from front to back
                const float a = PI * float(k) / K, b = PI * float(k + 1) / K;
                const vec3 p(0, .93f + .1f * std::sin(a), -.18f * std::cos(a)),
                    q(0, .93f + .1f * std::sin(b), -.18f * std::cos(b)), h(.21f, 0, 0);
                const vec3 n = normalize(vec3(0, std::sin((a + b) / 2), -.55f * std::cos((a + b) / 2)));
                m.quad(p + h, p - h, q - h, q + h, n, M_STEEL, g, {0, 0}, {.42f, .1f});
                m.quad(p - h, p + h, q + h, q - h, -n, M_STEEL, g.scale(.6f), {0, 0}, {.42f, .1f});
                for (float s : {-1.f, 1.f})
                    m.quad(vec3(.21f * s, .93f, p.z), vec3(.21f * s, .93f, q.z), q + h * s, p + h * s, {s, 0, 0},
                           M_STEEL, g, {0, 0}, {.1f, .1f});
            }
            return m;
        }
        default: return m;
    }
}

float propRange(IT t) {
    if (isCar(t)) return t == I_COACH ? 1600 : 1100;
    switch (t) {
        case I_VINE: return 420;
        case I_HEDGE: return 520;
        case I_LAMP: return 800;
        case I_LAMP2:
        case I_GLOBE: return 620;
        case I_LAMP3: return 700;
        case I_POST:
        case I_POSTLAMP: return 900;
        case I_POLE: return 1300;
        case I_TOWER: return 2600;
        case I_BENCH: return 160;
        case I_BINS: return 420;
        case I_BUSSTOP: return 520;
        case I_MAST: return 2400;
        case I_TOMB: return 420;
        case I_ZEBRA:
        case I_YIELD: return 260;
        case I_ZEBRALAMP: return 420;
        case I_TERRACE: return 240;
        case I_LITTER: return 150;
        case I_SHRUB: return 320;
        default: return 1e9f;
    }
}

}  // namespace vv
