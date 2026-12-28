// The corner of Praça do Município where the bank is: shops behind piers of grey granite, two long parapets of beige
// granite slabs that break into teeth round the corner, a red bay window, a pergola over the upper terrace and an attic
// under a heavy edge of raw concrete. Worked out from street pictures of June 2026 taken from five places, most of it
// within ten centimetres; the roof and the back come from the aerial photo of 2025. Names on the boards are those of
// shops and trades, in plain letters.
#include "carve.h"
#include "facade.h"

namespace vv {
namespace {
const Color SLAB(206, 192, 165), CAP(126, 118, 102, 120), GREYSTONE(160, 154, 144), UNDER(82, 94, 84, 150),
    CREAM(230, 221, 200), DULL(214, 204, 182, 130), CLARET(112, 30, 42), TEAL(8, 130, 144), RAW(172, 165, 150, 70),
    MOSSY(136, 141, 118, 90), BRONZE(84, 78, 70), DUSK(50, 54, 56), PALE(234, 238, 238), NIGHT_(34, 35, 38);

// Places are given as u, metres to the south along the front on the square, and o, metres out to the street from the
// face of the parapets. Heights were read from cameras thought to stand .7 m higher than they did.
struct Corner {
    Mesh& m;
    float base;  // the road
    static vec2 at(float u, float o) {
        constexpr float TURN = 196.9f * PI / 180;
        const vec2 s(std::sin(TURN), std::cos(TURN)), in(-s.y, s.x);
        return vec2(2.41f, -74.64f) + s * (u + .2f) + in * (5.07f - o);
    }
    static Ring plan(const std::vector<vec2>& r) {
        Ring q;
        for (vec2 p : r) q.push_back(at(p.x, p.y));
        makeCCW(q);
        return q;
    }
    float up(float z) const { return base + z - .7f; }
    vec3 P(float u, float o, float z) const { return toWorld(at(u, o), up(z)); }
    Wall wall(vec2 a, vec2 b) const { return Wall(at(a.x, a.y), at(b.x, b.y)); }

    // Granite slabs, 1.25 m long, in rows of .68 m.
    void slabs(const Wall& q, float z0, float z1, float from) const {
        m.quad(q.P(0, up(z0)), q.P(q.L, up(z0)), q.P(q.L, up(z1)), q.P(0, up(z1)), q.N(), M_SLABS, SLAB,
               {(from + .4f) / 1.25f, 0}, {(from + .4f + q.L) / 1.25f, (z1 - z0) / 1.36f});
    }
    // A parapet along a line of corners, with the street on its right.
    void parapet(const std::vector<vec2>& line, float z0, float z1, float floor) const {
        float run = -line[0].y;
        for (size_t i = 0; i + 1 < line.size(); i++) {
            const Wall q = wall(line[i], line[i + 1]), back(q.at(q.L, -.16f), q.at(0, -.16f));
            slabs(q, z0, z1, run);
            back.rect(m, 0, back.L, up(floor), up(z1), 0, M_CONCRETE, Color(188, 178, 158, 150));
            q.slab(m, -.02f, q.L + .02f, up(z1), up(z1 + .045f), -.19f, .025f, M_GRANITE, CAP);
            run += q.L;
        }
    }
    // Dark glass in a frame of painted steel: posts at `posts`, bars at `bars`.
    void glazed(const Wall& q, float u0, float u1, float z0, float z1, float o, const std::vector<float>& posts,
                const std::vector<float>& bars, Color frame, float thick = .035f) const {
        q.rect(m, u0, u1, up(z0), up(z1), o, M_CURTAIN, DUSK.withA(255));
        auto post = [&](float u, float a, float b, float w) {
            q.slab(m, u - w, u + w, up(a), up(b), o, o + .05f, M_STEEL, frame);
        };
        auto bar = [&](float z, float a, float b, float w) {
            q.slab(m, a, b, up(z - w), up(z + w), o, o + .045f, M_STEEL, frame);
        };
        post(u0 + thick, z0, z1, thick), post(u1 - thick, z0, z1, thick);
        bar(z0 + thick, u0, u1, thick), bar(z1 - thick, u0, u1, thick);
        for (float u : posts) post(u, z0, z1, thick);
        for (float z : bars) bar(z, u0, u1, thick * .8f);
    }
    // A shop window or door: a room behind the glass, frames of dark bronze.
    void shop(const Wall& q, float u0, float u1, float z0, float z1, float o, int rnd, bool door = false) const {
        const float W = u1 - u0, H = z1 - z0;
        m.quad(q.P(u0, up(z0), o), q.P(u1, up(z0), o), q.P(u1, up(z1), o), q.P(u0, up(z1), o), q.N(), M_SHOP,
               Color(int(W / 4 * 255), int(H / 4 * 255), rnd, 255), {0, 0}, {W, H});
        for (float u : {u0 + .025f, u1 - .025f})
            q.slab(m, u - .025f, u + .025f, up(z0), up(z1), o, o + .05f, M_STEEL, BRONZE);
        for (float z : {z0 + .025f, z1 - .025f})
            q.slab(m, u0, u1, up(z - .025f), up(z + .025f), o, o + .05f, M_STEEL, BRONZE);
        if (!door) return;
        q.slab(m, u0, u1, up(z0 + 2.12f), up(z0 + 2.17f), o, o + .05f, M_STEEL, BRONZE);
        q.slab(m, u1 - .14f, u1 - .11f, up(z0 + .8f), up(z0 + 1.4f), o + .05f, o + .1f, M_ALLOY, Color(206, 210, 212));
    }
    void letters(const Wall& q, const char* text, float u, float z, float o, float h, Color c) const {
        plainLetters(m, text, q.P(u, up(z), o), q.D(), {0, 1, 0}, h, c);
    }

    // a word `wide` metres long with its middle at u
    void centred(const Wall& q, const char* text, float u, float z, float o, float wide, Color c) const {
        Mesh none;
        const float h = wide / plainLetters(none, text, {0, 0, 0}, {1, 0, 0}, {0, 1, 0}, 1, c);
        letters(q, text, u - wide / 2, z, o, h, c);
    }

    void groundFloor() const;
    void firstFloor() const;
    void terrace() const;
    void attic() const;
};

// Both parapets have the same line: along the square, three teeth round the corner, then the side to the south.
const std::vector<vec2> LINE = {{-9.6f, -1.5f},   {-9.6f, 0},       {16.35f, 0},      {16.35f, -.42f}, {17.42f, -.42f},
                                {17.42f, -1.42f}, {18.55f, -1.36f}, {18.55f, -2.42f}, {19.6f, -2.48f}};
constexpr float END = -13.87f, WALL = -1.4f;

void Corner::groundFloor() const {
    const float foot = -.4f, sill = .92f, head = 3.94f, deep = -.14f;
    const Wall q = wall({-9.6f, WALL}, {16.2f, WALL});  // the front on the square
    auto u = [](float x) { return x + 9.6f; };
    const std::vector<vec2> open = {{-8.5f, -5.2f}, {-4.62f, -.5f}, {-.03f, 2.54f},  {3.05f, 4.1f},  {4.52f, 6.4f},
                                    {7.08f, 8.62f}, {9.02f, 11.f},  {11.41f, 13.4f}, {13.8f, 15.74f}};
    std::vector<Open> holes;
    for (size_t k = 0; k < open.size(); k++)
        holes.push_back({u(open[k].x), u(open[k].y), up(k == 4 || k == 1 ? .8f : sill), up(head)});
    pierce(m, q, up(foot), up(4.3f), holes, M_GRANITE, GREYSTONE);
    for (size_t k = 0; k < open.size(); k++) {
        const float a = u(open[k].x), b = u(open[k].y);
        if (k == 4) {  // the way in to the floors above
            recess(m, q, a, b, up(.8f), up(head), 1.7f, M_GRANITE, GREYSTONE, GREYSTONE.scale(.92f));
            m.quad(q.P(a, up(head) - .01f, -1.7f), q.P(b, up(head) - .01f, -1.7f), q.P(b, up(head) - .01f, 0),
                   q.P(a, up(head) - .01f, 0), {0, -1, 0}, M_WOOD, Color(172, 112, 62), {0, 0}, {b - a, 1.7f});
            glazed(q, a + .04f, b - .04f, .82f, head - .04f, -1.66f, {a + 1.16f}, {2.95f}, CLARET);
            q.rect(m, a + .08f, a + 1.1f, up(.9f), up(1.85f), -1.63f, M_PLAIN, PALE);
            q.rect(m, a + .08f, a + 1.1f, up(3.f), up(3.86f), -1.63f, M_PLAIN, Color(44, 46, 96));
            continue;
        }
        recess(m, q, a, b, up(k == 1 ? .8f : sill), up(head), -deep, M_PLAIN, NIGHT_, GREYSTONE.scale(.95f));
        if (k == 1) {  // the jeweller: show cases on both sides of the way in, the shutter half up
            shop(q, a, a + 1.55f, .84f, 3.02f, deep + .02f, 9);
            shop(q, b - 1.35f, b, .84f, 3.02f, deep + .02f, 21);
            shop(q, a + 1.55f, b - 1.35f, .84f, 3.02f, -.9f, 140, true);
            for (const float e : {a + 1.55f, b - 1.35f}) {  // glass returns to the door
                const Wall r = e < a + 2 ? Wall(q.at(e, deep), q.at(e, -.9f)) : Wall(q.at(e, -.9f), q.at(e, deep));
                r.rect(m, 0, r.L, up(.84f), up(3.02f), 0, M_CURTAIN, DUSK.withA(255));
            }
            q.rect(m, a + .03f, b - .03f, up(3.f), up(head), deep + .06f, M_SLATS, Color(150, 150, 145, 22));
            q.slab(m, a + .03f, b - .03f, up(2.95f), up(3.01f), deep, deep + .08f, M_STEEL, Color(120, 120, 116));
            continue;
        }
        if (k == 8) {  // a cash machine in a printed panel
            q.rect(m, a, b, up(sill), up(head), deep + .02f, M_PLAIN, PALE);
            q.rect(m, a, b, up(1.05f), up(1.62f), deep + .024f, M_PLAIN, Color(92, 174, 184));
            q.slab(m, a + .16f, a + .69f, up(1.36f), up(2.22f), deep, deep + .1f, M_PLAIN, Color(70, 74, 78));
            q.rect(m, a + .23f, a + .62f, up(1.72f), up(2.06f), deep + .105f, M_CURTAIN, Color(40, 60, 74).withA(255));
            q.slab(m, a + .2f, a + .65f, up(1.5f), up(1.64f), deep, deep + .2f, M_PLAIN, Color(48, 51, 55));
            q.slab(m, a + .2f, a + .65f, up(2.24f), up(2.4f), deep, deep + .06f, M_PLAIN, Color(240, 242, 242));
            letters(q, "MULTIBANCO", a + .22f, 2.29f, deep + .065f, .06f, Color(40, 70, 130));
            continue;
        }
        shop(q, a, b, sill, head, deep + .02f, k > 4 ? 124 + 5 * int(k) : int(k) * 37 + 11);
        if (k == 3) letters(q, "ESCRITÓRIOS", a + .1f, 3.52f, deep + .03f, .11f, Color(150, 112, 62));
        if (k > 4)                          // prints in the windows of the bank
            for (int i = 0; i < 12; i++) {  // a pale wave
                const float s0 = lerp(a + .06f, b - .06f, float(i) / 12),
                            s1 = lerp(a + .06f, b - .06f, float(i + 1) / 12),
                            h0 = 1.5f + .13f * std::sin(s0 * 2.3f + float(k)),
                            h1 = 1.5f + .13f * std::sin(s1 * 2.3f + float(k));
                for (int j = 0; j < 2; j++) {
                    const float f = j ? .55f : 1.f, y0 = lerp(sill + .06f, h0, f), y1 = lerp(sill + .06f, h1, f),
                                o = deep + .024f + .002f * float(j);
                    m.quad(q.P(s0, up(sill + .06f), o), q.P(s1, up(sill + .06f), o), q.P(s1, up(y1), o),
                           q.P(s0, up(y0), o), q.N(), M_PLAIN, j ? Color(120, 188, 196) : Color(206, 224, 226), {0, 0},
                           {1, 1});
                }
            }
    }
    // dark awnings over the shops at the north end
    const Color cloth(86, 82, 77);
    for (const vec2 r : {vec2(-9.4f, -5.2f), vec2(-5.05f, -.62f), vec2(-.5f, 2.96f)}) {
        const vec3 a = P(r.x, WALL + .02f, 3.88f), b = P(r.y, WALL + .02f, 3.88f), c = P(r.y, .23f, 2.84f),
                   d = P(r.x, .23f, 2.84f), low(0, .1f, 0);
        const vec3 n = normalize(cross(c - d, a - d));
        m.quad(d, c, b, a, n, M_CLOTH, cloth, {0, 0}, {r.y - r.x, 1.9f});
        m.quad(a - n * .01f, b - n * .01f, c - n * .01f, d - n * .01f, -n, M_CLOTH, cloth.scale(.8f), {0, 0},
               {r.y - r.x, 1.9f});
        m.quad(d - low, c - low, c, d, q.N(), M_CLOTH, cloth, {0, 0}, {r.y - r.x, .1f});
    }
    // the corner: glass between two piers, with the door of the bank
    const Wall cut = wall({16.36f, -1.56f}, {18.64f, -3.61f}), rest = wall({18.98f, -3.98f}, {18.9f, -8.05f});
    for (const Wall& p : {wall({16.2f, WALL}, {16.36f, -1.56f}), wall({18.64f, -3.61f}, {18.98f, -3.98f})})
        p.rect(m, 0, p.L, up(foot), up(4.3f), 0, M_GRANITE, GREYSTONE);
    cut.rect(m, 0, cut.L, up(foot), up(.83f), 0, M_GRANITE, GREYSTONE);
    cut.rect(m, 0, cut.L, up(3.25f), up(4.3f), 0, M_GRANITE, GREYSTONE);
    // glass down to the one low step before it; inside a counter and cash machines
    shop(cut, 0, 1.42f, .83f, 3.25f, -.02f, 133);
    shop(cut, 1.54f, 2.36f, .83f, 3.25f, -.02f, 133, true);
    shop(cut, 2.48f, cut.L, .83f, 3.25f, -.02f, 133);
    for (const float u : {1.42f, 2.36f})
        cut.slab(m, u, u + .12f, up(.83f), up(3.25f), -.04f, .05f, M_ALLOY, Color(150, 148, 142));
    cut.slab(m, 1.6f, 2.32f, up(2.52f), up(2.6f), 0, .012f, M_PLAIN, Color(32, 34, 36));
    for (int k = 0; k < 3; k++)  // notices on the glass beside the handle
        cut.rect(m, 2.08f, 2.3f, up(1.84f + .33f * float(k)), up(2.12f + .33f * float(k)), .035f, M_PLAIN,
                 k == 2 ? Color(70, 176, 178)
                 : k    ? Color(226, 228, 220)
                        : Color(214, 96, 88));
    const Wall step = wall({16.2f, -1.02f}, {19.2f, -3.66f});
    step.slab(m, 0, step.L, up(foot), up(.8f), -.6f, 0, M_GRANITE, GREYSTONE.scale(1.08f));
    pierce(m, rest, up(foot), up(4.3f), {{.05f, 2.75f, up(1.2f), up(3.3f)}, {2.85f, 3.68f, up(1.2f), up(3.3f)}},
           M_GRANITE, GREYSTONE);
    recess(m, rest, .05f, 2.75f, up(1.2f), up(3.3f), .1f, M_PLAIN, NIGHT_, GREYSTONE);
    shop(rest, .05f, 2.75f, 1.2f, 3.3f, -.08f, 139);
    rest.rect(m, 2.85f, 3.68f, up(1.2f), up(3.3f), -.03f, M_SLATS, Color(86, 84, 80, 24));
    // the fascia of the bank goes round the corner
    const std::vector<vec2> band = {{7.07f, -1.17f}, {16.41f, -.97f}, {19.1f, -3.55f}, {19.02f, -8.4f}};
    for (size_t i = 0; i + 1 < band.size(); i++) {
        const Wall f = wall(band[i], band[i + 1]);
        f.slab(m, 0, f.L, up(3.23f), up(3.9f), -.26f, 0, M_PLAIN, TEAL);
        const float h = .36f, wide = 9.9f * h * .72f;
        letters(f, "NOVO BANCO", i ? (f.L - wide) / 2 : 2.9f, 3.39f, .012f, h, Color(228, 236, 238));
    }
    // the plain wall behind it, and the back
    const Wall south = wall({18.8f, -8.05f}, {18.8f, END}), east = wall({18.8f, END}, {-9.6f, END}),
               north = wall({-9.6f, END}, {-9.6f, -1.5f});
    south.rect(m, 0, south.L, up(foot), up(1.05f), .02f, M_PLASTER, Color(176, 168, 152, 120));
    south.rect(m, 0, south.L, up(1.05f), up(7.5f), 0, M_PLASTER, CREAM);
    wall({18.9f, -8.05f}, {18.8f, -8.05f}).rect(m, 0, .1f, up(foot), up(4.3f), 0, M_GRANITE, GREYSTONE);
    east.rect(m, 0, east.L, up(foot), up(7.7f), 0, M_PLASTER, DULL);
    north.rect(m, 0, north.L, up(foot), up(8.22f), 0, M_PLASTER, DULL);
}

void Corner::firstFloor() const {
    const float lo = 3.92f, floor = 4.42f, ceiling = 6.85f, head = 6.82f;
    std::vector<vec2> line = LINE;
    line.push_back({19.6f, -3.9f});
    line.push_back({19.33f, -3.9f});
    parapet(line, lo, 5.28f, floor);
    const Wall under = wall({19.55f, -3.9f}, {19.55f, -8.07f}), turn = wall({19.55f, -8.07f}, {18.8f, -8.07f});
    slabs(under, 3.94f, 4.62f, 0), slabs(turn, 3.94f, 4.62f, 4.17f);
    under.slab(m, 0, under.L, up(4.62f), up(4.66f), -.3f, .02f, M_GRANITE, CAP);
    std::vector<vec2> deck = line;
    deck.pop_back();
    for (const vec2 p : {vec2(19.55f, -8.07f), vec2(18.8f, -8.07f), vec2(18.57f, -3.61f), vec2(16.25f, -1.52f)})
        deck.push_back(p);
    level(m, {path(plan(deck))}, up(lo), false, M_CONCRETE, UNDER);
    level(m, {path(plan(deck))}, up(floor), true, M_CONCRETE, Color(170, 164, 150, 140));

    // offices along the square: wide windows between narrow piers, and a screen from each to the next
    const Wall q = wall({-9.6f, -1.5f}, {16.25f, -1.52f});
    std::vector<Open> holes;
    for (int k = -2; k < 4; k++) {
        const float a = 9.85f + 4.6f * float(k);
        holes.push_back({a, k == 3 ? a + 1.75f : a + 3.55f, up(4.5f), up(head)});
    }
    pierce(m, q, up(floor), up(ceiling), holes, M_PLASTER, CREAM);
    for (const Open& h : holes) {
        recess(m, q, h.u0, h.u1, h.z0, h.z1, .16f, M_PLAIN, NIGHT_, CREAM.scale(.9f));
        const float W = h.u1 - h.u0, mid = W > 3 ? (h.u0 + h.u1) / 2 : h.u0 + W * .46f;
        glazed(q, h.u0, h.u1, 4.5f, head, -.14f, {mid}, {6.42f}, CLARET, .045f);
        glazed(q, mid - .02f, W > 3 ? mid + W * .27f : h.u1, 4.56f, 6.4f, -.115f, {}, {}, CLARET, .05f);  // slides
    }
    for (const float u : {-4.86f, -.26f, 4.34f, 8.74f, 14.02f}) {
        const Wall s = wall({u, -.52f}, {u, -1.5f}), t = wall({u - .05f, -1.5f}, {u - .05f, -.52f});
        for (const Wall* f : {&s, &t}) {  // its top falls to the outside
            const bool out = f == &s;
            const float z0 = up(floor), a = up(out ? 6.12f : 6.8f), b = up(out ? 6.8f : 6.12f);
            m.quad(f->P(0, z0), f->P(f->L, z0), f->P(f->L, b), f->P(0, a), f->N(), M_PLAIN, Color(232, 230, 222),
                   {0, 0}, {1, 1});
        }
        const vec3 A = P(u - .025f, -.52f, 6.12f), B = P(u - .025f, -1.5f, 6.8f), C = P(u - .025f, -.52f, floor);
        m.tube(A, B, .035f, .035f, 6, M_STEEL, CLARET);
        m.tube(C, A, .035f, .035f, 6, M_STEEL, CLARET);
    }
    m.tube(P(16.02f, -1.17f, floor), P(16.02f, -1.17f, ceiling), .08f, .08f, 10, M_STEEL, CLARET.scale(1.15f));
    // across the corner, then the bay
    const Wall cut = wall({16.25f, -1.52f}, {18.57f, -3.61f}), pier = wall({18.57f, -3.61f}, {18.89f, -3.78f});
    cut.rect(m, 0, cut.L, up(floor), up(4.8f), 0, M_PLASTER, CREAM);
    glazed(cut, 0, cut.L, 4.8f, ceiling, -.03f, {.78f, 1.56f, 2.36f}, {6.42f}, CLARET, .045f);
    pier.rect(m, 0, pier.L, up(floor), up(ceiling), 0, M_PLASTER, CREAM);
    const Wall cheek = wall({18.89f, -3.78f}, {19.33f, -3.92f}), bay = wall({19.33f, -3.92f}, {19.33f, -7.98f}),
               far = wall({19.33f, -7.98f}, {18.8f, -8.02f});
    glazed(cheek, 0, cheek.L, 4.66f, ceiling, 0, {}, {5.25f, 6.55f}, CLARET);
    glazed(bay, 0, bay.L, 4.66f, ceiling, 0, {1.32f, 2.66f}, {5.25f, 6.55f}, CLARET, .05f);
    far.rect(m, 0, far.L, up(4.6f), up(ceiling), 0, M_STEEL, CLARET);

    // boards on the parapet
    const Wall f = wall({-9.6f, 0}, {16.35f, 0});
    f.slab(m, 12.2f, 14.39f, up(4.36f), up(4.93f), .02f, .16f, M_PLAIN, Color(112, 42, 132));
    letters(f, "SEGUROS", 12.42f, 4.53f, .165f, .24f, PALE);
    f.slab(m, 16.18f, 16.92f, up(4.81f), up(5.2f), .02f, .06f, M_PLAIN, NIGHT_);
    centred(f, "ADVOGADO", 16.55f, 4.97f, .065f, .62f, PALE);
    f.slab(m, 23.46f, 25.84f, up(4.63f), up(5.27f), .02f, .05f, M_PLAIN, Color(240, 241, 240));
    letters(f, "CREDIQUEST", 23.62f, 4.83f, .055f, .22f, Color(38, 58, 84));
    // spotlight brackets and a camera under the slab
    for (const float u : {7.1f, 16.1f})
        m.tube(P(u, WALL, 3.86f), P(u + .35f, -.75f, 3.8f), .055f, .055f, 8, M_STEEL, Color(150, 146, 128));
}

void Corner::terrace() const {
    const float lo = 6.85f, hi = 8.22f, floor = 7.35f;
    std::vector<vec2> line = LINE;
    line.push_back({19.6f, -8.05f});
    line.push_back({18.9f, -8.05f});
    parapet(line, lo, hi, floor);
    parapet({{18.9f, -8.05f}, {18.9f, END}, {18.7f, END}}, 7.48f, 8.32f, floor);
    std::vector<vec2> deck = line;
    for (const vec2 p : {vec2(18.8f, -8.05f), vec2(18.57f, -3.61f), vec2(16.25f, -1.52f)}) deck.push_back(p);
    level(m, {path(plan(deck))}, up(lo), false, M_CONCRETE, UNDER);
    level(m, {path(plan({{18.9f, -8.05f}, {18.9f, END}, {18.75f, END}, {18.75f, -8.05f}}))}, up(7.48f), false,
          M_CONCRETE, UNDER);
    deck = line;
    for (const vec2 p : {vec2(18.9f, END), vec2(-9.6f, END)}) deck.push_back(p);
    level(m, {path(plan(deck))}, up(floor), true, M_CONCRETE, Color(186, 180, 166, 150));
    const Wall f = wall({-9.6f, 0}, {16.35f, 0});
    f.slab(m, 24.7f, 25.55f, up(7.7f), up(8.3f), .02f, .06f, M_PLAIN, Color(38, 44, 58));
    centred(f, "ADVOGADOS", 25.12f, 7.95f, .065f, .7f, PALE);
    // a claret rail on the side to the south
    const std::vector<vec2> rail = {{16.5f, -.6f}, {17.55f, -1.6f}, {18.7f, -2.6f}, {19.4f, -2.62f}, {19.4f, -7.9f}};
    for (size_t i = 0; i + 1 < rail.size(); i++)
        m.tube(P(rail[i].x, rail[i].y, 8.47f), P(rail[i + 1].x, rail[i + 1].y, 8.47f), .025f, .025f, 6, M_STEEL,
               CLARET);
    m.tube(P(19.4f, -7.9f, 8.47f), P(18.75f, -7.95f, 8.5f), .025f, .025f, 6, M_STEEL, CLARET);
    m.tube(P(18.75f, -7.95f, 8.55f), P(18.75f, -13.7f, 8.55f), .025f, .025f, 6, M_STEEL, CLARET);
    for (float o = -2.7f; o > -7.9f; o -= 1.7f)
        m.tube(P(19.4f, o, hi), P(19.4f, o, 8.47f), .02f, .02f, 5, M_STEEL, CLARET);
    for (float o = -8.1f; o > -13.8f; o -= 1.85f)
        m.tube(P(18.75f, o, 8.32f), P(18.75f, o, 8.55f), .02f, .02f, 5, M_STEEL, CLARET);
}

void Corner::attic() const {
    const float floor = 7.35f, soffit = 10.12f, west = -3.7f, edge = -3.06f, step = -9.9f, out = -14.f, north = -9.1f;
    // walls set back behind the terrace
    const Wall front = wall({north, west}, {17.45f, west});
    std::vector<Open> holes;
    for (float a = .9f; a + 3.6f < front.L; a += 4.6f) holes.push_back({a, a + 3.5f, up(floor + .1f), up(9.7f)});
    pierce(m, front, up(floor), up(soffit), holes, M_PLASTER, CREAM);
    for (const Open& h : holes) {
        recess(m, front, h.u0, h.u1, h.z0, h.z1, .14f, M_PLAIN, NIGHT_, CREAM.scale(.9f));
        glazed(front, h.u0, h.u1, floor + .1f, 9.7f, -.12f, {(h.u0 + h.u1) / 2}, {9.2f}, CLARET, .045f);
    }
    const Wall s1 = wall({17.45f, west}, {17.45f, -9.17f}), s2 = wall({17.f, -9.17f}, {17.f, END}),
               jog = wall({17.45f, -9.17f}, {17.f, -9.17f}), east = wall({17.f, END}, {north, END});
    const std::vector<Open> w1 = {{2.53f, 4.24f, up(8.4f), up(9.58f)}}, w2 = {{2.23f, 3.75f, up(8.4f), up(9.58f)}};
    pierce(m, s1, up(floor), up(soffit), w1, M_PLASTER, CREAM);
    pierce(m, s2, up(floor), up(soffit), w2, M_PLASTER, CREAM);
    for (int k = 0; k < 2; k++) {
        const Wall& s = k ? s2 : s1;
        const Open& o = k ? w2[0] : w1[0];
        recess(m, s, o.u0, o.u1, o.z0, o.z1, .12f, M_SLATS, Color(232, 232, 226, 12), CREAM.scale(.92f));
        const float a = k ? .35f : .55f;  // the outside part of an air conditioner
        s.slab(m, a, a + .82f, up(9.42f), up(9.98f), .06f, .36f, M_METAL, Color(222, 222, 214));
        s.rect(m, a + .08f, a + .56f, up(9.47f), up(9.93f), .365f, M_SLATS, Color(120, 122, 120, 10));
    }
    jog.rect(m, 0, jog.L, up(floor), up(soffit), 0, M_PLASTER, CREAM);
    east.rect(m, 0, east.L, up(floor), up(soffit), 0, M_PLASTER, DULL);
    wall({north, END}, {north, west}).rect(m, 0, west - END, up(floor), up(soffit), 0, M_PLASTER, DULL);

    // the edge of the roof: raw concrete, a man's height deep and streaked, higher towards the back
    auto high = [](float o) {
        return o > -9.9f ? lerp(11.44f, 11.85f, (-3.06f - o) / 6.84f) : 11.85f + (-9.9f - o) * .125f;
    };
    const std::vector<vec2> rim = {{north, edge}, {18.2f, edge}, {18.2f, step},
                                   {17.8f, step}, {17.8f, out},  {north, out}};
    for (size_t i = 0; i < rim.size(); i++) {
        const vec2 a = rim[i], b = rim[(i + 1) % rim.size()];
        const Wall q = wall(a, b);
        const int parts = std::max(1, int(q.L / 2.5f + .5f));
        for (int k = 0; k < parts; k++) {
            const float t0 = float(k) / float(parts), t1 = float(k + 1) / float(parts), g = k ? .012f : 0.f;
            const float z0 = up(high(lerp(a.y, b.y, t0))), z1 = up(high(lerp(a.y, b.y, t1)));
            const float u0 = q.L * t0 + g, u1 = q.L * t1 - (k + 1 < parts ? g : 0.f);
            m.quad(q.P(u0, up(soffit)), q.P(u1, up(soffit)), q.P(u1, z1), q.P(u0, z0), q.N(), M_CONCRETE, RAW, {u0, 0},
                   {u1, 1.5f});
            m.quad(q.P(u0, z0), q.P(u1, z1), q.P(u1, z1, -.22f), q.P(u0, z0, -.22f), {0, 1, 0}, M_CONCRETE,
                   Color(214, 214, 206, 180), {u0, 0}, {u1, .22f});
            m.quad(q.P(u1, z1 - .3f, -.22f), q.P(u0, z0 - .3f, -.22f), q.P(u0, z0, -.22f), q.P(u1, z1, -.22f), -q.N(),
                   M_CONCRETE, RAW, {u0, 0}, {u1, .3f});
        }
    }
    level(m, {path(plan(rim))}, up(soffit), false, M_CONCRETE, Color(150, 146, 134, 120));
    for (int k = 0; k < 2; k++) {  // pale sheets that run across, in two slopes
        const float o0 = k ? step : edge - .2f, o1 = k ? out + .2f : step, u1 = k ? 17.6f : 18.f;
        const vec3 a = P(u1, o0, high(o0) - .16f), b = P(u1, o1, high(o1) - .16f),
                   c = P(north + .2f, o1, high(o1) - .16f), d = P(north + .2f, o0, high(o0) - .16f);
        m.quad(a, b, c, d, normalize(cross(b - a, d - a)), M_METAL, Color(208, 218, 208), {0, 0},
               {o0 - o1, u1 - north});
    }
    // beams of concrete, green with age, from the parapet up to that edge
    for (float u = -9.35f; u < 15.4f; u += .455f) {
        const vec2 a = at(u, .02f), b = at(u, edge - .02f);
        const Wall side(a, b);
        const float h = .2f, z0 = up(8.84f), z1 = up(10.3f), t = .05f;
        for (const float o : {t, -t}) {
            const vec3 A = side.P(0, z0 - h, o), B = side.P(side.L, z1 - h, o), C = side.P(side.L, z1, o),
                       D = side.P(0, z0, o);
            if (o > 0) m.quad(A, B, C, D, side.N(), M_CONCRETE, MOSSY, {0, 0}, {side.L, h});
            else m.quad(B, A, D, C, -side.N(), M_CONCRETE, MOSSY, {0, 0}, {side.L, h});
        }
        const vec3 n = normalize(cross(side.P(side.L, z1, t) - side.P(0, z0, t), side.P(0, z0, -t) - side.P(0, z0, t)));
        m.quad(side.P(0, z0, t), side.P(side.L, z1, t), side.P(side.L, z1, -t), side.P(0, z0, -t), n, M_CONCRETE,
               MOSSY.scale(1.06f), {0, 0}, {side.L, 2 * t});
        m.quad(side.P(0, z0 - h, -t), side.P(side.L, z1 - h, -t), side.P(side.L, z1 - h, t), side.P(0, z0 - h, t), -n,
               M_CONCRETE, MOSSY.scale(.8f), {0, 0}, {side.L, 2 * t});
        m.quad(side.P(0, z0 - h, -t), side.P(0, z0 - h, t), side.P(0, z0, t), side.P(0, z0, -t), -side.D(), M_CONCRETE,
               MOSSY, {0, 0}, {2 * t, h});
    }
}
}  // namespace

Ring bankOutline() {
    return Corner::plan({{-9.6f, WALL}, {16.2f, WALL}, {18.95f, -3.98f}, {18.8f, -8.05f}, {18.8f, END}, {-9.6f, END}});
}
void meshBank(const World& w, const Building&, Mesh& m) {
    const Corner c{m, w.ter.at(vec2(2.41f, -74.64f))};
    c.groundFloor();
    c.firstFloor();
    c.terrace();
    c.attic();
}

}  // namespace vv
