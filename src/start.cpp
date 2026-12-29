#include "start.h"

#include "geojson.h"
#include "stb_image.h"
#include "words.h"

namespace vv {

namespace {
const Color INK(52, 42, 36), DIM(96, 78, 60), RED(176, 36, 46), SHADE(52, 36, 18);
const Linen TABLECLOTH{{238, 225, 197}, .15f, 40, false}, HANDKERCHIEF{{250, 248, 243}, .12f, 26, true};
const float RIM = 24;                            // round a piece, for its edge and the shadow of its threads, in units
const float OUT = .22f, IN = .4f, SLIDE = .55f;  // seconds in which a fact goes, one comes, the map makes room
const float LEAD = 1.36f;                        // from line to line, in letters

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
    bool ok;
    const std::string d = readFile(findData("arms.png"), &ok);
    int w = 0, h = 0, n;
    stbi_uc* px = ok ? stbi_load_from_memory((const stbi_uc*)d.data(), int(d.size()), &w, &h, &n, 4) : nullptr;
    if (!px) return;
    Picture p;
    p.size(w, h);
    std::copy(px, px + p.px.size(), p.px.begin());
    stbi_image_free(px);
    things[ARMS].tex = texture(p, true);
}
void StartScreen::drop(Part part) {
    if (things[part].tex) glDeleteTextures(1, &things[part].tex);
    things[part].tex = 0;
}
void StartScreen::close() {
    for (int p = 0; p < PARTS; p++) drop(Part(p));
    art = Sewing();
    streets = Picture();
}

// Where everything goes. The design is 2380 units wide and 1280 high, or 1206 and 2600 in a window that stands.
void StartScreen::place(float w, float h, float scale, double now) {
    if (w != W || h != H || scale != S) {
        W = w, H = h, S = scale;
        sizedAt = now;
        lines.clear();
        tall = W < 1.2f * H;
        k = tall ? std::min(W / 1206, H / 2600) : std::min(W / 2380, H / 1280);
        const float top = (H - (tall ? 2600 : 1280) * k) / 2;
        const auto put = [&](Part part, int piece, float x, float y, float s, float turn, float rim) {
            if (art.pieces.empty()) return;
            const Sewing::Piece& p = art.pieces[size_t(piece)];
            Thing& t = things[part];
            t.s = s * k;
            t.w = std::round((float(p.w) + 2 * rim) * t.s);
            t.h = std::round((float(p.h) + 2 * rim) * t.s);
            t.at = {std::round(W / 2 + x * k - t.w / 2) + t.w / 2, std::round(top + y * k - t.h / 2) + t.h / 2};
            t.turn = turn * PI / 180;
        };
        const float name = tall ? .77f : 1, map = tall ? .985f : .79f;
        put(FIRST, Sewing::VILA_VERDE, tall ? -256 : -510, tall ? 115 : 164, name, 0, 0);
        put(SECOND, Sewing::RENDER, tall ? 259 : 510, tall ? 115 : 164, name, 0, 0);
        for (Part p : {MAP, STREETS, PLAN}) put(p, Sewing::LARGE, 0, tall ? 1030 : 752, map, 0, RIM);
        put(PT, Sewing::PORTUGUESE, tall ? -294 : -850, tall ? 1918 : 756, tall ? .93f : 1, tall ? -1.7f : -2.5f, RIM);
        put(EN, Sewing::ENGLISH, tall ? 294 : 850, tall ? 1918 : 756, tall ? .93f : 1, tall ? 1.7f : 2.5f, RIM);
        put(SHEET, tall ? Sewing::TALL_FACTS : Sewing::FACTS, tall ? 0 : 505, tall ? 2045 : 752, tall ? .985f : 1, 0,
            RIM);
        Thing &arms = things[ARMS], &table = things[TABLE];
        arms.w = (tall ? 256 : 252) * k, arms.h = arms.w * 1.05f;
        arms.at = {W / 2, top + (tall ? 310 : 150) * k};
        table.w = W, table.h = H, table.at = {W / 2, H / 2};
    }
    // While someone drags the edge of the window, the pictures are only stretched.
    if (art.pieces.empty() || (made > 0 && (now - sizedAt < .2 || (made == k && things[TABLE].tex)))) return;
    made = k;
    fine = 1130 * things[MAP].s <= 960 ? 2 : 1;
    Picture p;
    p.size(int(W), int(H));
    const float thread = pitch(3.8f * k);
    weave(p, 0, 0, p.w, p.h, thread, woven(TABLECLOTH, k, thread), 5);
    inBands(p.h, [&](int from, int to) {  // a lamp above it
        for (int y = from; y < to; y++)
            for (int x = 0; x < p.w; x++) {
                const float a = (float(x) / W - .5f) * 1.05f, b = float(y) / H - .46f;
                const float v = std::min(1.f, 1.03f - .27f * std::pow(a * a + b * b, .85f));
                uint8_t* c = p.at(x, y);
                for (int i = 0; i < 3; i++) c[i] = uint8_t(float(c[i]) * v);
            }
    });
    drop(TABLE);
    things[TABLE].tex = texture(p, false);
    sew(FIRST, {Sewing::VILA_VERDE}, false);
    sew(SECOND, {Sewing::RENDER}, false);
    sew(MAP, {Sewing::LARGE}, true);
    if (choosing) {
        sew(PT, {Sewing::PORTUGUESE}, true);
        sew(EN, {Sewing::ENGLISH}, true);
        sew(STREETS, {Sewing::TOWN}, false);
    }
    const Thing& m = things[PLAN];
    p.size(int(m.w) * fine, int(m.h) * fine);
    art.trace(p, m.s * float(fine));
    drop(PLAN);
    things[PLAN].tex = texture(p, true);
    sew(SHEET, {tall ? Sewing::TALL_FACTS : Sewing::FACTS}, true);
    drop(WORD);
    if (done >= 0) {  // the streets begin again, up to where they were
        const int n = done;
        done = -1;
        grow(n);
    }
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
}
void StartScreen::grow(int to) {
    const Thing& t = things[STREETS];
    if (art.pieces.empty() || made <= 0) return;
    if (done < 0) {
        streets.size(int(t.w) * fine, int(t.h) * fine);
        drop(STREETS);
        Picture empty;
        empty.size(int(t.w), int(t.h));
        things[STREETS].tex = texture(empty, false);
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
int StartScreen::under(vec2 m) const {
    for (int l = 0; l < 2; l++) {
        const Thing& t = things[l ? PT : EN];
        const vec2 d = m - t.at;
        const float c = std::cos(t.turn), s = std::sin(t.turn);
        if (std::fabs(d.x * c + d.y * s) < t.w / 2 - 8 * t.s && std::fabs(d.y * c - d.x * s) < t.h / 2 - 8 * t.s)
            return l;
    }
    return -1;
}

void StartScreen::show(Ui& u, const Thing& t, float alpha, vec2 aside, float larger) const {
    if (t.tex && alpha > 0) u.picture(t.tex, t.at + aside, vec2(t.w, t.h) * (larger / 2), t.turn, alpha);
}
// Under a handkerchief: a narrow shadow at its edge and a wide one; `lift` raises it from the table.
void StartScreen::shadow(Ui& u, const Thing& t, float alpha, vec2 aside, float lift) const {
    const vec2 half = vec2(t.w, t.h) * (.5f * (1 + .025f * lift)) - vec2(1, 1) * (16 * t.s);
    const float em = 26 * t.s;
    u.shade(t.at + aside + vec2(0, (2 + lift) * S), half, t.turn, (4 + 3 * lift) * S, SHADE.withA(int(102 * alpha)));
    u.shade(t.at + aside + vec2(.3f + .25f * lift, .6f + .5f * lift) * em, half, t.turn, (1.5f + .9f * lift) * em,
            SHADE.withA(int((107 + 10 * lift) * alpha)));
}
void StartScreen::head(Ui& u) const {
    show(u, things[TABLE]);
    for (Part p : {FIRST, SECOND, ARMS}) show(u, things[p]);
}

void StartScreen::choice(Ui& u, float w, float h, float scale, double now) {
    place(w, h, scale, now);
    const float dt = seen < 0 ? 0 : float(std::min(.1, now - seen));
    seen = now;
    head(u);
    shadow(u, things[MAP], 1, {}, 0);
    for (Part p : {MAP, STREETS}) show(u, things[p]);
    for (int l = 0; l < 2; l++) {
        const Thing& t = things[l ? PT : EN];
        lift[l] = lerp(lift[l], l == marked ? 1.f : 0.f, 1 - std::exp(-12 * dt));
        const vec2 up(0, -.014f * t.h * lift[l]);
        shadow(u, t, 1, up, lift[l]);
        show(u, t, 1, up, 1 + .025f * lift[l]);
    }
    const std::string ask = "Escolha o idioma  ·  Choose a language";
    const float s = std::max((tall ? 44 : 24) * k, 13 * S), y = (H - (tall ? 2600 : 1280) * k) / 2;
    u.text((W - font->width(ask, s, 1)) / 2, y + (tall ? 2230 * k + s : 1243 * k + .3f * s), s, ask, INK, 0, 1);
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
    // The languages go and the thread of the map as well; what stays is the drawing under it. The map makes room for
    // the sheet with the facts, and its streets are sewn anew.
    const float t = float(std::min(now - leftAt, 100.)), gone = clampv(t / .4f, 0.f, 1.f);
    const vec2 aside(tall ? 0 : std::round(-345 * k * ease(t / SLIDE)), 0);
    const int l = lang == Lang::Portuguese;
    head(u);
    for (int i = 0; i < 2 && gone < 1; i++) {
        const Thing& c = things[i ? PT : EN];
        shadow(u, c, (1 - gone) * (1 - gone) * (1 - gone), {}, i == l ? 1 - gone : 0);
        show(u, c, 1 - gone);
    }
    shadow(u, things[MAP], 1, aside, 0);
    show(u, things[MAP], 1, aside);
    show(u, things[PLAN], std::min(1.f, 2 * gone), aside);
    if (t < SLIDE) {
        show(u, things[STREETS], 1 - gone, aside);
        return;
    }
    if (things[PT].tex) drop(PT), drop(EN);
    if (!art.pieces.empty()) {
        const int all = art.pieces[Sewing::TOWN].count();
        grow(int(std::max(.012f, bar) * float(all)));
        show(u, things[STREETS], 1, aside);
        const float at = float(done) / float(all) * float(art.path.size() - 1);
        const size_t i = std::min(size_t(at), art.path.size() - 2);
        needle(u, things[MAP].at + aside + mix(art.path[i], art.path[i + 1], at - float(i)) * things[MAP].s,
               7 * things[MAP].s, now, clampv((t - SLIDE) / .3f, 0.f, 1.f));
    }

    const float come = clampv((t - SLIDE) / .4f, 0.f, 1.f);
    const Thing& sheet = things[SHEET];
    shadow(u, sheet, come * come * come, {}, 0);  // or it would show through
    show(u, sheet, come);
    const auto fade = [&](Color c, float a) { return c.withA(int(255 * a * come)); };
    const float x = sheet.at.x - sheet.w / 2 + (RIM + (tall ? 96 : 84)) * sheet.s, room = 2 * (sheet.at.x - x);
    const float small = std::max((tall ? 36 : 22) * k, 12 * S),
                top = sheet.at.y - sheet.h / 2 + (RIM + (tall ? 208 : 178)) * sheet.s;
    Thing& word = things[WORD];  // embroidered, 20 units of cloth to the left of it
    if (!word.tex && !art.pieces.empty()) {
        const int piece = l ? Sewing::CARREGAR : Sewing::LOADING;
        const Sewing::Piece& p = art.pieces[size_t(piece)];
        word.s = k * (tall ? 1.4f : .88f);
        word.w = std::round(float(p.w) * word.s);
        word.h = std::round(float(p.h) * word.s);
        sew(WORD, {piece}, false);
    }
    word.at = {std::round(x - 20 * word.s) + word.w / 2,
               std::round(sheet.at.y - sheet.h / 2 + (RIM + (tall ? 118 : 108)) * sheet.s - word.h / 2) + word.h / 2};
    show(u, word, come);
    const std::string step = std::to_string(int(bar * 100 + .5f)) + (l ? " %" : "%") + " · " + stage;
    u.text(x, top + small, small, step, fade(DIM, 1), 0, 1);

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
    if (lines.empty()) {
        size = std::max((tall ? 46 : 29) * k, (tall ? 14.5f : 11.5f) * S);
        lines = font->lines(facts[fact].text[l], size, room, 1);
    }
    const float s = float(now - since), a = clampv(leaving ? 1 - s / OUT : s / IN, 0.f, 1.f);
    const float first = top + 1.3f * small + size * (tall ? 1.5f : 1.65f);
    u.text(x, first, size, facts[fact].when[l], fade(RED, a));
    for (size_t i = 0; i < lines.size(); i++)
        u.text(x, first + size * LEAD * float(i + 1), size, lines[i], fade(INK, a), 0, 1);
}

}  // namespace vv
