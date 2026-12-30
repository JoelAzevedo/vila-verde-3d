#include "start.h"

#include "geojson.h"
#include "words.h"

namespace vv {

namespace {
const Color INK(46, 36, 30), SOFT(74, 63, 56), DIM(92, 80, 72), RED(158, 42, 43), DEEP(130, 32, 33),
    CREAM(250, 246, 240), SHADE(44, 36, 32);
const Linen TABLECLOTH{{238, 225, 197}, .15f, 40, false}, HANDKERCHIEF{{250, 248, 243}, .12f, 26, true};
const float RIM = 24;                            // round a piece, for its edge and the shadow of its threads, in units
const float OUT = .22f, IN = .4f, SLIDE = .55f;  // seconds in which a fact goes, one comes, the map makes room
// The serif of these screens, see Text. The size of a text is the height from its highest to its lowest letter, which
// is 1.28 times what a page calls the size of a letter; a line of `lead` letters has its base line a little below its
// middle.
const float BELOW = .366f;

double readingTime(const std::string& s) { return 1.6 + double(s.size()) / 20; }
float ease(float t) {
    t = clampv(t, 0.f, 1.f);
    return t * t * (3 - 2 * t);
}
float pitch(float p) { return std::max(4.f, std::round(2 * p)) / 2; }  // threads between the dots would make stripes
Linen woven(Linen kind, float scale,
            float pitch) {  // for this scale; fainter where the dots of the window cannot show it
    kind.swell *= scale;
    kind.deep *= clampv(pitch / 1.5f - .6f, .2f, 1.f);
    return kind;
}
GLuint texture(const Picture& p, bool smaller) {  // its colours multiplied by their alpha, so that the edges stay clean
    std::vector<uint8_t> px(p.px.size());
    for (size_t i = 0; i < px.size(); i += 4) {
        for (size_t c = 0; c < 3; c++) px[i + c] = uint8_t(p.px[i + c] * p.px[i + 3] / 255);
        px[i + 3] = p.px[i + 3];
    }
    GLuint t = 0;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, p.w, p.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    if (smaller) glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, smaller ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return t;
}
}  // namespace

std::vector<Fact> readHistory() {
    std::vector<Fact> out;
    Json all;
    bool ok;
    if (!parseJson(readFile(findData("history.json"), &ok), all) || !ok) return out;
    for (auto& j : all.items) {
        Fact f;
        const Json& w = j["when"];
        f.when[0] = w.type == Json::String ? w.text : w["en"].text;
        f.when[1] = w.type == Json::String ? w.text : w["pt"].text;
        f.text[0] = j["en"].text;
        f.text[1] = j["pt"].text;
        out.push_back(f);
    }
    return out;
}

void StartScreen::open(const Text& t, uint64_t seed) {
    font = &t;
    facts = readHistory();
    if (!facts.empty()) fact = size_t(mix64(seed) % facts.size());
    if (!art.read()) art = Sewing();
    Json all;
    bool ok;
    if (parseJson(readFile(findData("stories.json"), &ok), all) && ok) stories = int(all.items.size());
}
void StartScreen::drop(Part part) {
    if (things[part].tex) glDeleteTextures(1, &things[part].tex);
    things[part].tex = 0;
    things[part].made = 0;
}
void StartScreen::close() {
    for (int p = 0; p < PARTS; p++) drop(Part(p));
    art = Sewing();
    streets = Picture();
}

// Lines of about the same length, as many as the room asks for
StartScreen::Words StartScreen::words(const std::string& s, float x, float top, float letter, float lead, float room,
                                      int face, Color c) const {
    Words t;
    t.x = x, t.top = top, t.letter = letter, t.lead = lead, t.face = face, t.c = c;
    t.lines = font->lines(s, letter, room, face);
    float low = room / 2, high = room;
    for (int k = 0; k < 9 && t.lines.size() > 1; k++) {
        const float half = (low + high) / 2;
        const auto tighter = font->lines(s, letter, half, face);
        if (tighter.size() > t.lines.size()) low = half;
        else t.lines = tighter, high = half;
    }
    return t;
}
void StartScreen::write(Ui& u, const Words& t, float alpha, vec2 aside) const {
    const float size = t.letter;
    for (size_t i = 0; i < t.lines.size(); i++)
        u.text(t.x + aside.x - font->width(t.lines[i], size, t.face) / 2,
               t.top + aside.y + (t.lead * (float(i) + .5f) + BELOW) * t.letter, size, t.lines[i],
               t.c.withA(int(255 * alpha)), 0, t.face);
}

// Where everything goes, with the measures of the styles in web/index.html. A window that lies has the map on the left,
// and on the right the doves, a few words and the button. One that stands has everything below one another. The sheet
// with the facts comes where the words were.
void StartScreen::place(float w, float h, float scale, double now) {
    const int language = lang == Lang::Portuguese;
    if (w != W || h != H || scale != S || language != spoken) {
        if (w != W || h != H || scale != S) sizedAt = now;
        W = w, H = h, S = scale, spoken = language;
        lines.clear();
        const float wide = W / S, high = H / S;  // in the pixels of a page
        tall = (W < H && wide <= 1100) || (wide < 820 && high >= 481);
        const bool low = high < 481;
        const auto put = [&](Part part, int piece, vec2 at, float s, float rim) {
            if (art.pieces.empty()) return;
            const Sewing::Piece& p = art.pieces[size_t(piece)];
            Thing& t = things[part];
            t.s = s * S;
            t.w = std::round((float(p.w) + 2 * rim) * t.s);
            t.h = std::round((float(p.h) + 2 * rim) * t.s);
            t.at = {std::round(at.x * S - t.w / 2) + t.w / 2, std::round(at.y * S - t.h / 2) + t.h / 2};
        };
        const std::string line = tr("The town at 1:1 scale — interactive map & historical guide",
                                    "A vila à escala 1:1 — mapa interativo e guia histórico");
        const std::string number = std::to_string(stories);
        const std::string text =
            language ? "Percorre as ruas de Vila Verde em 3D e descobre as histórias, os marcos e a memória de " +
                           number + "\u00a0locais emblemáticos."
                     : "Walk the streets of Vila Verde in 3D and uncover the stories, landmarks, and memory of " +
                           number + "\u00a0iconic places.";
        const std::string verse =
            "“In streets of thread and color, I stitched the whole town; wear it close to your heart, my love, for it is "
            "as much yours as mine.”";
        const char* open = tr("Explore the 3D model", "Explorar o modelo 3D");
        // all of it in pixels of a page
        const float mid = wide / 2;
        float pad, n, sub, gap, side, top = 0, name, x, y, column, room, d, letter;
        const auto size = [&](float px, const std::string& s, int face) { return font->width(s, px, face); };
        subtitle = about = translation = {};
        if (tall) {
            pad = clampv(high * .076f, 46.f, 80.f), n = clampv(std::min(wide - 44, high * .6f) / 870, .3f, .62f);
            sub = clampv(high * .0225f, 15.f, 21.f), gap = clampv(high * .024f, 12.f, 30.f);
            const float told = language ? 0 : clampv(127 - high * .1f, 58.f, 80.f), extra = 210;
            const float free = high - pad - 136 * n - 1.7f * sub - gap - told - 118;
            const bool all = free - extra >= 260;  // there is room for the doves and the words below the button
            side = clampv(std::min(wide - 36, all ? free - extra : free), 200.f, 600.f);
            name = pad + 68 * n;
            subtitle = words(line, mid, pad + 136 * n + .35f * sub, sub, 1.35f, wide - 36, Text::SERIF, SOFT);
            x = mid, y = pad + 136 * n + .35f * sub + 1.35f * sub * float(subtitle.lines.size()) + gap;
            float at = y + side;
            if (!language) {
                translation = words(verse, mid, at + 20, 12.5f, 1.45f, side, Text::ITALIC, DIM);
                at += 20 + 12.5f * 1.45f * float(translation.lines.size());
            }
            big = clampv(side * .034f, 16.5f, 20.f), at += clampv(high * .028f, 16.f, 32.f);
            go.at.y = at, at += 3.24f * big;
            d = all ? clampv(side * .0005f, .19f, .3f) : 0;
            if (all) {
                at += clampv(high * .036f, 20.f, 40.f) + 326 * d;
                letter = clampv(side * .044f, 16.f, 20.f);
                about = words(text, mid, at + .6f * letter, letter, 1.56f, std::min(wide - 36, 18 * letter),
                              Text::SERIF, SOFT);
            }
            column = mid;
            const float ws = std::min(wide - 20, 620.f), z = ws / 1160, above = pad + 136 * n + gap;
            const float less = clampv(std::min(wide - 36, high - above - ws * .742f - 44), 140.f, 600.f);
            put(SHEET, Sewing::TALL_FACTS, {mid, above + less + 14 + 430 * z}, z, RIM);
            later = less / side, moved = vec2(0, above + less / 2 - y - side / 2) * S;
            put(LEFT, Sewing::DOVE, {mid - 246 * d, about.top - .6f * about.letter - 163 * d}, d, 0);
            put(RIGHT, Sewing::MATE, {mid + 246 * d, about.top - .6f * about.letter - 163 * d}, d, 0);
        } else {
            pad = clampv(high * .036f, 14.f, 46.f);
            n = low ? clampv(high * .00092f, .28f, .5f) : clampv(high * .0008f, .32f, .68f);
            sub = low ? 14.5f : clampv(high * .0235f, 14.5f, 20.f), gap = clampv(high * .032f, 12.f, 38.f);
            const float head = pad + 136 * n + 1.7f * sub;
            float foot = low ? 26 : 66;
            for (int k = 0; k < 3; k++) {  // a small handkerchief needs more lines for the translation below it
                side = clampv(std::min(high - head - gap - foot, .42f * wide), 200.f, 524.f);
                if (!language) translation = words(verse, 0, 0, 12.5f, 1.45f, side, Text::ITALIC, DIM);
                foot = std::max(foot, language ? 0 : 26 + 12.5f * 1.45f * float(translation.lines.size()));
            }
            top = std::max(0.f, (high - head - gap - side - foot) / 2);
            name = top + pad + 68 * n;
            subtitle = words(line, mid, top + pad + 136 * n + .35f * sub, sub, 1.35f, wide - 36, Text::SERIF, SOFT);
            const float inner = std::min(wide - 2 * clampv(.03f * wide, 18.f, 40.f), 1120.f);
            const float between = clampv(.05f * wide, 24.f, 72.f);
            column = (inner - between) / 2, x = mid - (column + between) / 2, y = top + head + gap;
            const float right = mid + (column + between) / 2, centre = y + side / 2;
            if (!language) translation = words(verse, x, y + side + 16, 12.5f, 1.45f, side, Text::ITALIC, DIM);
            letter = clampv(side * .0375f, 15.5f, 19.f), big = clampv(side * .036f, 16.5f, 18.5f);
            d = low ? 0 : clampv(side * .00068f, .15f, .35f);
            room = std::min(column, 21 * letter);
            about = words(text, right, 0, letter, 1.56f, room, Text::SERIF, SOFT);
            const float before = d > 0 ? 326 * d + .75f * letter : 0;
            const float all = before + 1.56f * letter * float(about.lines.size()) + 1.5f * letter + 3.24f * big;
            const float first = centre - all / 2;
            about.top = first + before, go.at.y = first + all - 3.24f * big;
            put(LEFT, Sewing::DOVE, {right - 246 * d, first + 163 * d}, d, 0);
            put(RIGHT, Sewing::MATE, {right + 246 * d, first + 163 * d}, d, 0);
            put(SHEET, Sewing::FACTS, {right, centre}, side / 690, RIM);
            column = right, later = 1, moved = {};
        }
        const float all = 858 * n;  // the name, 20 units of table cloth, the label
        put(NAME, Sewing::VILA_VERDE, {mid - all / 2 + 323 * n, name}, n, 0);
        put(TAG, Sewing::LABEL, {mid + all / 2 - 96 * n, name}, n, RIM);
        things[TAG].turn = -2 * PI / 180;
        for (Part p : {MAP, STREETS, PLAN}) put(p, Sewing::LARGE, {x, y + side / 2}, side / 1160, RIM);
        const float across = 6.74f * big + size(big, open, Text::SERIF_BOLD);  // signs, spaces and words
        go = {vec2(column - across / 2, go.at.y) * S, vec2(across, 3.24f * big) * S};
        big *= S;
        const float edge = wide - clampv(.022f * wide, 6.f, 34.f);
        for (int l = 0; l < 2; l++) tongue[l] = {vec2(edge - 89 + 45 * float(l), 8) * S, vec2(44, 44) * S};
        for (Words* t : {&subtitle, &about, &translation}) t->x *= S, t->top *= S, t->letter *= S;
        Thing& table = things[TABLE];
        table.w = W, table.h = H, table.at = {W / 2, H / 2};
    }
    // While someone drags the edge of the window, the pictures are only stretched.
    if (art.pieces.empty() || (things[TABLE].tex && now - sizedAt < .2)) return;
    const auto old = [&](Part p) { return things[p].s > 0 && std::fabs(things[p].made / things[p].s - 1) > 1e-3f; };
    if (const float unit = clampv(H / S / 1280, .3f, .9f) * S; !things[TABLE].tex || things[TABLE].made != W * H) {
        Picture p;
        p.size(int(W), int(H));
        const float thread = pitch(3.8f * unit);
        weave(p, 0, 0, p.w, p.h, thread, woven(TABLECLOTH, unit, thread), 5);
        inBands(p.h, [&](int from, int to) {  // a lamp above it
            for (int y = from; y < to; y++)
                for (int x = 0; x < p.w; x++) {
                    const float a = (float(x) / W - .5f) * 1.05f, b = float(y) / H - .46f;
                    const float v = std::min(1.f, 1.03f - .15f * std::pow(a * a + b * b, .85f));
                    uint8_t* c = p.at(x, y);
                    for (int i = 0; i < 3; i++) c[i] = uint8_t(float(c[i]) * v);
                }
        });
        drop(TABLE);
        things[TABLE].tex = texture(p, false);
        things[TABLE].made = W * H;
    }
    const int before = fine;
    fine = 1130 * things[MAP].s <= 960 ? 2 : 1;
    if (old(NAME)) sew(NAME, {Sewing::VILA_VERDE}, false), sew(TAG, {Sewing::LABEL}, true);
    if (choosing) {
        if (old(LEFT)) sew(LEFT, {Sewing::DOVE}, false), sew(RIGHT, {Sewing::MATE}, false);
        if (old(STREETS)) sew(STREETS, {Sewing::TOWN}, false);
    }
    if (old(MAP) || fine != before) {
        sew(MAP, {Sewing::LARGE}, true);
        const Thing& m = things[PLAN];
        Picture p;
        p.size(int(m.w) * fine, int(m.h) * fine);
        art.trace(p, m.s * float(fine));
        drop(PLAN);
        things[PLAN].tex = texture(p, true);
        things[PLAN].made = m.s;
        if (done >= 0) {  // the streets begin again, up to where they were
            const int n = done;
            done = -1;
            grow(n);
        }
    }
    if (old(SHEET)) sew(SHEET, {tall ? Sewing::TALL_FACTS : Sewing::FACTS}, true), drop(WORD);
}
void StartScreen::sew(Part part, std::initializer_list<int> pieces, bool linen) {
    Thing& t = things[part];
    const float q = t.s * float(fine);
    Picture p;
    p.size(int(t.w) * fine, int(t.h) * fine);
    for (int n : pieces) {
        const Sewing::Piece& piece = art.pieces[size_t(n)];
        if (linen) {
            const int w = int(float(piece.w) * q), h = int(float(piece.h) * q);
            const float m = pitch(2.5f * q);
            const Linen kind = woven(HANDKERCHIEF, q, m / float(fine));
            weave(p, (p.w - w) / 2, (p.h - h) / 2, w, h, m, kind, uint64_t(n) + 11);
        }
        art.lay(p, n, 0, piece.count(), q);
    }
    drop(part);
    t.tex = texture(p, true);
    t.made = t.s;
}
void StartScreen::grow(int to) {
    const Thing& t = things[STREETS];
    if (art.pieces.empty() || t.s <= 0) return;
    if (done < 0) {
        streets.size(int(t.w) * fine, int(t.h) * fine);
        drop(STREETS);
        Picture empty;
        empty.size(int(t.w), int(t.h));
        things[STREETS].tex = texture(empty, false);
        things[STREETS].made = t.s;
        done = 0;
    }
    to = std::min(to, art.pieces[Sewing::TOWN].count());
    if (to <= done) return;
    const Patch p = art.lay(streets, Sewing::TOWN, done, to, t.s * float(fine));
    done = to;
    if (!p.any()) return;
    const int x0 = p.x0 / fine, y0 = p.y0 / fine, w = (p.x1 + fine - 1) / fine - x0, h = (p.y1 + fine - 1) / fine - y0;
    std::vector<uint8_t> part(size_t(w) * size_t(h) * 4);  // as many dots as the window has
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            int sum[4] = {0, 0, 0, 0};
            for (int j = 0; j < fine; j++)
                for (int i = 0; i < fine; i++) {
                    const uint8_t* c = streets.at((x0 + x) * fine + i, (y0 + y) * fine + j);
                    for (int a = 0; a < 3; a++) sum[a] += c[a] * c[3];
                    sum[3] += c[3];
                }
            uint8_t* o = &part[(size_t(y) * size_t(w) + size_t(x)) * 4];
            for (int a = 0; a < 3; a++) o[a] = uint8_t(sum[a] / (255 * fine * fine));
            o[3] = uint8_t(sum[3] / (fine * fine));
        }
    glBindTexture(GL_TEXTURE_2D, t.tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexSubImage2D(GL_TEXTURE_2D, 0, x0, y0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, part.data());
}
StartScreen::Hit StartScreen::under(vec2 m) const {
    if (tongue[0].has(m)) return TO_PORTUGUESE;
    if (tongue[1].has(m)) return TO_ENGLISH;
    if (go.has(m)) return BUTTON;
    const Thing& t = things[MAP];  // it opens the model as well
    const float half = 580 * t.s;
    return std::fabs(m.x - t.at.x) < half && std::fabs(m.y - t.at.y) < half ? CLOTH : NOTHING;
}

StartScreen::Thing StartScreen::sized(Part p, float larger, vec2 aside) const {
    Thing t = things[p];
    t.at = t.at + aside;
    t.w *= larger, t.h *= larger, t.s *= larger;
    return t;
}
void StartScreen::show(Ui& u, const Thing& t, float alpha) const {
    if (t.tex && t.s > 0 && alpha > 0) u.picture(t.tex, t.at, vec2(t.w, t.h) * .5f, t.turn, alpha);
}
// Under a piece of cloth: a narrow shadow at its edge and a wide one.
void StartScreen::shadow(Ui& u, const Thing& t, float alpha) const {
    const vec2 half = vec2(t.w, t.h) * .5f - vec2(1, 1) * (14 * t.s);
    u.shade(t.at + vec2(0, S), half, t.turn, 3 * S, SHADE.withA(int(87 * alpha)));
    u.shade(t.at + vec2(0, 5 * S), half, t.turn, 16 * S, SHADE.withA(int(61 * alpha)));
}
void StartScreen::head(Ui& u, float text) const {
    Thing table = things[TABLE];
    table.s = 1;
    show(u, table);
    show(u, things[NAME]);
    if (things[TAG].tex) {
        Thing cloth = things[TAG];
        cloth.w -= 20 * cloth.s, cloth.h -= 20 * cloth.s;
        shadow(u, cloth, 1);
    }
    show(u, things[TAG]);
    write(u, subtitle, text);
}

// Stitches along the edge of a box with round corners, `in` dots inside it
void StartScreen::seam(Ui& u, Box b, float in, float round, float stitch, float gap, float wide, Color c) const {
    const vec2 a = b.at + vec2(in, in), s = b.size - vec2(in, in) * 2;
    const float x = s.x - 2 * round, y = s.y - 2 * round, turn = PI / 2 * round, all = 2 * (x + y) + 4 * turn;
    const auto at = [&](float d) {  // a point of it, from its upper left end round with the clock
        const vec2 mid[4] = {a + vec2(s.x - round, round), a + s - vec2(round, round), a + vec2(round, s.y - round),
                             a + vec2(round, round)};
        const vec2 way[4] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};
        d = std::fmod(d, all);
        for (int k = 0;; k = (k + 1) % 4) {
            const float l = k % 2 ? y : x;
            const vec2 out = way[(k + 3) % 4];  // to the outside of this side
            if (d < l) return mid[k] - way[k] * (l - d) + out * round;
            if ((d -= l) < turn)
                return mid[k] + out * (round * std::cos(d / round)) + way[k] * (round * std::sin(d / round));
            d -= turn;
        }
    };
    const int many = std::max(4, int(all / (stitch + gap) + .5f));
    const float one = all / float(many), part = stitch / (stitch + gap);
    for (int i = 0; i < many; i++) {
        const float from = one * float(i), to = from + one * part;
        u.strand(at(from), at((from + to) / 2), wide, c);
        u.strand(at((from + to) / 2), at(to), wide, c);
    }
}

// Two letters for each language, the present one in red with a line under it
void StartScreen::languages(Ui& u, float alpha) const {
    const float letter = 15.5f * S;
    for (int l = 0; l < 2; l++) {
        const bool here = l == (lang == Lang::English);
        const int face = here ? Text::SERIF_BOLD : Text::SERIF;
        const char* s = l ? "EN" : "PT";
        const bool near = over == (l ? TO_ENGLISH : TO_PORTUGUESE);
        const Color c = (here || near ? RED : Color(90, 78, 70)).withA(int(255 * alpha));
        const float w = font->width(s, letter, face), x = tongue[l].mid().x - w / 2,
                    y = tongue[l].mid().y + BELOW * letter;
        u.text(x, y, letter, s, c, 0, face);
        if (here) u.box(x, y + 4.2f * S, w, 1.6f * S, 0, c);
    }
    u.box(tongue[1].at.x - S, tongue[1].mid().y - 7.5f * S, S, 15 * S, 0, Color(141, 124, 105, int(255 * alpha)));
}

// The one button: a compass, what it opens, and an arrow that moves on a little when the mouse is there
void StartScreen::button(Ui& u, float alpha) const {
    const auto fade = [&](Color c, float a) { return c.withA(int(255 * a * alpha)); };
    const float r = 10 * S;
    u.shade(go.mid() + vec2(0, S), go.size * .5f, 0, 2 * S, fade(SHADE, .3f));
    u.shade(go.mid() + vec2(0, 5 * S), go.size * .5f, 0, 14 * S, fade(SHADE, .18f));
    u.box(go.at.x, go.at.y, go.size.x, go.size.y, r, fade(mix(RED, DEEP, lift[1]), 1));
    seam(u, go, 4.5f * S, 6.5f * S, 3 * S, 3 * S, S, fade(CREAM, .45f));
    const float y = go.at.y + 1.59f * big,
                sign = 1.3f * big / 24;  // the middle of the line; dots to a unit of the signs
    const Color c = fade(CREAM, 1);
    const vec2 m(go.at.x + 1.35f * big + 12 * sign, y);
    const float thin = 1.75f * sign;
    u.ring(m.x, m.y, 9.2f * sign + thin / 2, thin, c);
    for (vec2 d : {vec2(0, 1), vec2(0, -1), vec2(1, 0), vec2(-1, 0)})
        u.strand(m + d * (7.4f * sign), m + d * (9.2f * sign), thin, c);
    const vec2 dial[4] = {vec2(3.9f, -3.9f), vec2(1.5f, 1.5f), vec2(-3.9f, 3.9f), vec2(-1.5f, -1.5f)};
    for (int i = 0; i < 4; i++) u.strand(m + dial[i] * sign, m + dial[(i + 1) % 4] * sign, thin, c);
    const float x = go.at.x + 3.37f * big;
    const char* s = tr("Explore the 3D model", "Explorar o modelo 3D");
    u.text(x, y + BELOW * big, big, s, c, 0, Text::SERIF_BOLD);
    const float step = 1.15f * big / 22;
    const vec2 tip(go.at.x + go.size.x - 1.5f * big - 3 * step + 3 * S * lift[1], y);
    u.strand(tip - vec2(16.5f * step, 0), tip, 1.75f * step, c);
    for (float up : {-1.f, 1.f}) u.strand(tip + vec2(-6, 5.8f * up) * step, tip, 1.75f * step, c);
}

// What a click on the map does, on a small label at its lower edge
void StartScreen::badge(Ui& u, float alpha) const {
    if (alpha <= .01f) return;
    const char* s = tr("Click the map to explore", "Clica no mapa para explorar");
    const float letter = 14 * S, w = font->width(s, letter, Text::SERIF);
    const Thing& t = things[MAP];
    const vec2 size(w + 2 * letter, 2.13f * letter),
        mid(t.at.x, t.at.y + 580 * t.s + 15 * S - size.y / 2 + (2 - 5 * lift[0]) * S);
    const Box b{mid - size * .5f, size};
    const auto fade = [&](Color c, float a) { return c.withA(int(255 * a * alpha)); };
    u.shade(mid + vec2(0, S), size * .5f, 0, 3 * S, fade(SHADE, .3f));
    u.box(b.at.x, b.at.y, size.x, size.y, 3 * S, fade(Color(251, 247, 238), 1));
    seam(u, b, 3.5f * S, 2 * S, 3 * S, 2.5f * S, S, fade(RED, .45f));
    u.text(mid.x - w / 2, mid.y + (BELOW - .03f) * letter, letter, s, fade(RED, 1), 0, Text::SERIF);
}

void StartScreen::choice(Ui& u, float w, float h, float scale, double now) {
    place(w, h, scale, now);
    const float dt = seen < 0 ? 0 : float(std::min(.1, now - seen));
    seen = now;
    for (int k = 0; k < 2; k++)
        lift[k] = lerp(lift[k], over == (k ? BUTTON : CLOTH) ? 1.f : 0.f, 1 - std::exp(-12 * dt));
    head(u, 1);
    const vec2 up(0, -3 * S * lift[0]);
    const Thing map = sized(MAP, 1, up);
    shadow(u, map, 1);
    u.shade(map.at + vec2(0, 12 * S), vec2(map.w, map.h) * .5f - vec2(1, 1) * (14 * map.s), 0, 28 * S,
            SHADE.withA(int(36 * lift[0])));
    show(u, map);
    show(u, sized(STREETS, 1, up));
    badge(u, lift[0]);
    write(u, translation, 1);
    for (Part p : {LEFT, RIGHT}) show(u, things[p]);
    write(u, about, 1);
    button(u, 1);
    languages(u, 1);
}

void StartScreen::needle(Ui& u, vec2 tip, float g, double now, float alpha) const {
    const float push = float(std::sin(now * 7)), a = -.62f + .07f * push, l = 13 * g;
    const vec2 d(std::cos(a), std::sin(a)), from = tip - d * ((.4f + .9f * push) * g), to = from + d * l, n = perpL(d),
                                            eye = to - d * (1.1f * g), below(.3f * g, .6f * g);
    const auto fade = [&](Color c, float a) { return c.withA(int(255 * a * alpha)); };
    std::vector<vec2> q;  // the thread hangs from the eye back to the last stitch
    for (int i = 0; i <= 20; i++) {
        const float t = float(i) / 20, s = 1 - t;
        q.push_back(eye * (s * s) + (tip + vec2(4 * g, 10 * g)) * (2 * s * t) + tip * (t * t));
    }
    for (int pass = 0; pass < 2; pass++)
        for (size_t i = 1; i < q.size(); i++)
            if (pass) u.strand(q[i - 1], q[i], .42f * g, fade(Color(44, 122, 70).scale(i % 2 ? .95f : .8f), 1));
            else u.strand(q[i - 1] + below * .6f, q[i] + below * .6f, .4f * g, fade(INK, .13f));
    u.strand(from + below, to + below, .7f * g, fade(INK, .24f));
    for (int i = 0; i < 12; i++) {  // thicker towards the eye
        const float t = float(i) / 12, w = lerp(.22f, .84f, std::min(1.f, t * 1.8f)) * g;
        u.strand(from + d * (l * t), from + d * (l * (t + 1 / 12.f)), w, fade(Color(112, 116, 122), 1));
    }
    u.strand(from + d * (2 * g) - n * (.12f * g), to - d * (.4f * g) - n * (.12f * g), .26f * g,
             fade(Color(232, 235, 238), 1));
    u.strand(eye - d * (.5f * g), eye + d * (.5f * g), .34f * g, fade(Color(58, 52, 48), 1));
}

void StartScreen::loading(Ui& u, float w, float h, float scale, const char* stage, float share, float left,
                          double now) {
    place(w, h, scale, now);
    if (since < 0) since = before = now;
    bar = std::max(bar, lerp(bar, share, 1 - std::exp(-3.5f * float(now - before))));  // follows gently
    before = now;
    // The words go and the thread of the map as well; what stays is the drawing under it, and its streets are sewn
    // anew. In a window that stands, the map makes room for the sheet with the facts.
    const float t = float(std::min(now - leftAt, 100.)), gone = clampv(t / .4f, 0.f, 1.f),
                quiet = 1 - clampv(t / .2f, 0.f, 1.f);
    const float way = ease(t / SLIDE), larger = lerp(1.f, later, way);
    const vec2 aside = moved * way;
    const int l = lang == Lang::Portuguese;
    head(u, tall ? quiet : 1);
    shadow(u, sized(MAP, larger, aside), 1);
    show(u, sized(MAP, larger, aside));
    show(u, sized(PLAN, larger, aside), std::min(1.f, 2 * gone));
    if (t < SLIDE) {
        show(u, sized(STREETS, larger, aside), 1 - gone);
        if (quiet > 0) {
            for (Part p : {LEFT, RIGHT}) show(u, things[p], quiet);
            write(u, translation, quiet);
            write(u, about, quiet);
            button(u, quiet);
            languages(u, quiet);
        }
        return;
    }
    if (things[LEFT].tex) drop(LEFT), drop(RIGHT);
    if (!art.pieces.empty()) {
        const int all = art.pieces[Sewing::TOWN].count();
        grow(int(std::max(.012f, bar) * float(all)));
        const Thing map = sized(MAP, larger, aside);
        show(u, sized(STREETS, larger, aside));
        const float at = float(done) / float(all) * float(art.path.size() - 1);
        const size_t i = std::min(size_t(at), art.path.size() - 2);
        needle(u, map.at + mix(art.path[i], art.path[i + 1], at - float(i)) * map.s, 7 * map.s, now,
               clampv((t - SLIDE) / .3f, 0.f, 1.f));
    }

    const float come = clampv((t - SLIDE) / .4f, 0.f, 1.f);
    const Thing& sheet = things[SHEET];
    shadow(u, sheet, come * come * come);  // or it would show through
    show(u, sheet, come);
    const auto fade = [&](Color c, float a) { return c.withA(int(255 * a * come)); };
    const float x = sheet.at.x - sheet.w / 2 + (RIM + (tall ? 96 : 84)) * sheet.s, room = 2 * (sheet.at.x - x);
    const float least = H / S < 336 ? 10.6f : H / S < 380 ? 11.4f : 12.4f;
    const float letter = tall ? clampv(48 * sheet.s, 14.8f * S, 23 * S) : clampv(28.5f * sheet.s, least * S, 31 * S);
    const float small = std::max(.77f * letter, 12.4f * S),
                top = sheet.at.y - sheet.h / 2 + (RIM + (tall ? 208 : 178)) * sheet.s;
    Thing& word = things[WORD];  // embroidered, 20 units of cloth to the left of it
    if (!word.tex && !art.pieces.empty()) {
        const int piece = l ? Sewing::CARREGAR : Sewing::LOADING;
        const Sewing::Piece& p = art.pieces[size_t(piece)];
        word.s = sheet.s * (tall ? 1.42f : .88f);
        word.w = std::round(float(p.w) * word.s);
        word.h = std::round(float(p.h) * word.s);
        sew(WORD, {piece}, false);
    }
    word.at = {std::round(x - 20 * word.s) + word.w / 2,
               std::round(sheet.at.y - sheet.h / 2 + (RIM + (tall ? 118 : 108)) * sheet.s - word.h / 2) + word.h / 2};
    show(u, word, come);
    const std::string step = std::to_string(int(bar * 100 + .5f)) + (l ? " %" : "%") + " · " + stage;
    u.text(x, top + (.65f + BELOW) * small, small, step, fade(Color(96, 78, 60), 1), 0, Text::SERIF);

    if (facts.empty()) return;
    if (!leaving && now - since > readingTime(facts[fact].text[l]) && left > 4) {
        leaving = true;
        since = now;
    } else if (leaving && now - since > OUT) {
        leaving = false;
        since = now;
        fact = (fact + 1) % facts.size();
        lines.clear();
    }
    if (lines.empty()) lines = font->lines(facts[fact].text[l], letter, room, Text::SERIF);
    const float s = float(now - since), a = clampv(leaving ? 1 - s / OUT : s / IN, 0.f, 1.f);
    const float first = top + 1.3f * small + (tall ? .4f : .55f) * letter;
    const auto base = [&](size_t i) { return first + (1.4f * (float(i) + .5f) + BELOW) * letter; };
    u.text(x, base(0), letter, facts[fact].when[l], fade(RED, a), 0, Text::SERIF_BOLD);
    for (size_t i = 0; i < lines.size(); i++) u.text(x, base(i + 1), letter, lines[i], fade(INK, a), 0, Text::SERIF);
}

}  // namespace vv
