#include "stories.h"
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

#include "geojson.h"
#include "gpu.h"
#include "look.h"
#include "stb_image.h"
#include "words.h"

namespace vv {

namespace {
const float NEAR = 130;                               // metres up to which a marker tells its name
const float WHEN = 16, BODY = 16, STEP = 23;          // letters of the card, and from line to line
const Color SEWN(176, 47, 51), LINEN(251, 247, 238);  // hearts: of a story that waits, and of one that has been read
int tongue() { return lang == Lang::Portuguese; }
void both(const Json& j, std::string out[2]) {
    out[0] = j.type == Json::String ? j.text : j["en"].text;
    out[1] = j.type == Json::String ? j.text : j["pt"].text;
}
std::string metres(float d) {
    char b[32];
    std::snprintf(b, sizeof b, "%d m", d < 100 ? int(std::lround(d)) : int(std::lround(d / 10)) * 10);
    return b;
}
}  // namespace

void Stories::load() {
    Json j;
    bool ok;
    if (!parseJson(readFile(findData("stories.json"), &ok), j) || !ok) return;
    for (auto& s : j.items) {
        Story o;
        o.id = s["id"].text;
        o.was = s["was"].text;
        both(s["name"], o.name);
        both(s["line"], o.line);
        auto n = [&](const char* key, size_t k) {
            return k < s[key].items.size() ? float(s[key].items[k].number) : 0.f;
        };
        o.at = {n("at", 0), n("at", 1)};
        o.up = float(s["up"].number);
        o.eye = {n("view", 0), n("view", 1)};
        o.h = n("view", 2);
        o.target = {n("view", 3), n("view", 4)};
        o.th = n("view", 5);
        for (auto& p : s["photos"].items) {
            Photo f;
            f.file = p["file"].text;
            f.by = p["by"].text;
            f.text[0] = p["en"].text;
            f.text[1] = p["pt"].text;
            o.photos.push_back(f);
        }
        std::vector<std::string> from;  // "Library|Biblioteca" where the name depends on the language
        for (auto& e : s["events"].items) {
            Event t;
            both(e["when"], t.when);
            t.text[0] = e["en"].text;
            t.text[1] = e["pt"].text;
            o.events.push_back(t);
            const std::string& list = e["source"].text;
            for (size_t a = 0; a < list.size();) {
                const size_t b = std::min(list.find("; ", a), list.size());
                const std::string one = list.substr(a, b - a);
                if (std::find(from.begin(), from.end(), one) == from.end()) from.push_back(one);
                a = b + 2;
            }
        }
        for (auto& f : from)
            for (int l = 0; l < 2; l++) {
                const size_t bar = f.find('|');
                o.source[l] += (o.source[l].empty() ? "" : "; ") + (bar == std::string::npos ? f
                                                                    : l                      ? f.substr(bar + 1)
                                                                                             : f.substr(0, bar));
            }
        if (World::in(o.at)) all.push_back(o);  // the light edition does not reach all of them
    }
}
void Stories::show(int what) {
    if (card >= 0 && card != what)
        for (Photo& p : all[size_t(card)].photos) {
            if (p.tex) dropTex(p.tex);
            p.asked = false;
        }
    photo = 0;
    card = what;
    page = 0;
    shown = 0;
    passing = -1;
    fresh = true;
}
std::string Stories::spoken() const {
    const int l = tongue();
    if (card == NONE) return "";
    if (card == LIST) return tr("Stories of Vila Verde", "Histórias de Vila Verde");
    const Story& s = all[size_t(card)];
    std::string t = s.name[l] + ". " + s.line[l] + ". ";
    for (auto& e : s.events) t += e.when[l] + ": " + e.text[l] + " ";
    return t;
}
void Stories::open(int k) {
    if (k < 0 || k >= int(all.size())) return;
    show(k);
    all[size_t(k)].read = all[size_t(k)].asked = true;
}
int Stories::find(const std::string& id) const {
    for (size_t k = 0; k < all.size(); k++)
        if (all[k].id == id || (!id.empty() && all[k].was == id)) return int(k);
    return -1;
}
int Stories::next() const {
    for (size_t k = 0; k < all.size(); k++)
        if (!all[k].read) return int(k);
    return -1;
}
int Stories::closest() const {
    int best = -1;
    for (size_t k = 0; k < all.size(); k++)
        if (!all[k].read && (best < 0 || length(all[k].at - here) < length(all[size_t(best)].at - here))) best = int(k);
    return best;
}
int Stories::beside() const {
    if (passing >= 0) return passing;
    int best = -1;
    float near = 40;
    for (size_t k = 0; k < all.size(); k++)
        if (const float d = length(all[k].at - here); d < near) near = d, best = int(k);
    return best;
}
int Stories::over(vec2 p) const {
    for (size_t k = spots.size(); k-- > 0;)
        if (spots[k].b.has(p)) return int(k);
    return -1;
}
bool Stories::links(vec2 p) const {
    const int k = over(p);
    return k >= 0 && spots[size_t(k)].what != CARD;
}
bool Stories::wheel(vec2 p, double turn) {
    if (card == NONE) return false;
    for (auto& s : spots)
        if (s.what == CARD && s.b.has(p)) {
            page = clampv(page + (turn < 0 ? 1 : -1), 0, pages - 1);
            return true;
        }
    return false;
}
bool Stories::click(vec2 p, int& go) {
    go = -1;
    const int k = over(p);
    if (k < 0) return false;
    const Spot s = spots[size_t(k)];
    switch (s.what) {
        case CARD: break;
        case CLOSE: close(); break;
        case ALL: show(LIST); break;
        case TURN: page = (page + s.which + pages) % pages; break;
        case PHOTO: photo = s.which; break;
        case MARKER:
            if (card == s.which) {
                close();
                break;
            }
            [[fallthrough]];
        case OPEN:
            open(s.which);
            if (s.go) go = s.which;
    }
    return true;
}
bool Stories::named(vec3 p) const {
    for (auto& s : spots)
        if (s.what == MARKER && length(toMap(p) - all[size_t(s.which)].at) < 42) return true;
    return false;
}

#ifdef __EMSCRIPTEN__
EM_JS(void, pagePhoto, (const char* file, int story, int photo), { Module.photo && Module.photo(UTF8ToString(file), story, photo); });
#endif
void Stories::fetch(Story& s) {
    for (size_t k = 0; k < s.photos.size(); k++) {
        Photo& p = s.photos[k];
        if (p.asked) continue;
        p.asked = true;
#ifdef __EMSCRIPTEN__
        pagePhoto(p.file.c_str(), int(&s - all.data()), int(k));
#else
        bool ok = false;
        const std::string d = readFile(findData("photos/" + p.file + ".jpg"), &ok);
        if (ok) picture(int(&s - all.data()), int(k), d.data(), d.size());
#endif
        return;
    }
}
void Stories::settle() {
    if (card < 0) return;
    Story& s = all[size_t(card)];
    for (size_t k = 0; k < s.photos.size(); k++) fetch(s);
    for (Photo& p : s.photos) p.since = -1;
}
void Stories::picture(int story, int which, const void* file, size_t n) {
    if (story != card || which < 0 || which >= int(all[size_t(story)].photos.size())) return;  // closed in the meantime
    Photo& p = all[size_t(story)].photos[size_t(which)];
    int w, h, c;
    stbi_uc* px = stbi_load_from_memory(static_cast<const stbi_uc*>(file), int(n), &w, &h, &c, 4);
    if (!px) return;
    if (p.tex) dropTex(p.tex);
    p.tex = tex2D({GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, true, true}, w, h, px);
    p.since = clockTime();
    stbi_image_free(px);
}
// The photos of the inside: one large, `high` tall, and below it all of them, `small` tall, to choose from.
void Stories::photos(Ui& u, const View& v, float x, float y, float w, float high, float small) {
    Story& s = all[size_t(card)];
    const float S = v.S, gap = 9 * S, one = small * 5 / 3;
    const Color empty = mix(v.look.cloth.withA(255), v.look.ink.withA(255), .12f);
    auto lay = [&](const Photo& p, float a, float b, float wide, float tall) {
        u.box(a, b, wide, tall, 3 * S, empty);
        if (p.tex) u.picture(p.tex, {a + wide / 2, b + tall / 2}, {wide / 2, tall / 2}, 0, clampv(float(clockTime() - p.since) * 4, 0.f, 1.f));
    };
    const int n = int(s.photos.size());
    lay(s.photos[size_t(photo)], x, y, w, high);
    spots.push_back({{x, y, x + w, y + high}, PHOTO, (photo + 1) % n, false});
    if (small > 0)
        for (int k = 0; k < n; k++) {
            const float a = x + (one + gap) * float(k), b = y + high + gap;
            if (k == photo) u.box(a - 2.5f * S, b - 2.5f * S, one + 5 * S, small + 5 * S, 4 * S, v.look.mark);
            lay(s.photos[size_t(k)], a, b, one, small);
            const float more = gap * .5f;  // a small photo is easier to hit with a finger than it looks
            spots.push_back({{a - more, b - more, a + one + more, b + small + 2 * more}, PHOTO, k, false});
        }
    u.noPicture();
}

void Stories::heart(Ui& u, const Text& f, float x, float y, float r, int k, float alpha) const {
    const bool read = all[size_t(k)].read;
    const std::string n = std::to_string(k + 1);
    const float size = r * (n.size() > 1 ? .8f : .92f);
    u.heart(x, y, r, (read ? LINEN : SEWN).withA(int(255 * alpha)));
    u.text(x - f.width(n, size, Text::SERIF_BOLD) / 2, y + size * .3f, size, n,
           (read ? RED : PALE).withA(int(255 * alpha)), 0, Text::SERIF_BOLD);
}

void Stories::markers(Ui& u, const View& v, std::vector<Box>& used) {
    const float S = v.S;
    struct Mark {
        int k;
        float d, x, y, foot;
        bool hidden;
    };
    std::vector<Mark> list;
    const double now = clockTime();
    for (size_t k = 0; k < all.size(); k++) {
        Story& s = all[k];
        const vec3 base = toWorld(s.at, v.world.floorAt(s.at));
        const float d = length(base - v.eye);
        if (d > 1500) continue;
        // seen from afar a marker stands higher, above the roofs
        const vec3 p = base + vec3(0, s.up + clampv((d - 60) * .06f, 0.f, 22.f), 0);
        const vec4 c = v.seen.mul(p), g = v.seen.mul(base + vec3(0, s.up * .55f, 0));
        if (c.w < 1) continue;
        const float x = (c.x / c.w * .5f + .5f) * v.W, y = (.5f - c.y / c.w * .5f) * v.H,
                    foot = g.w > 1 ? (.5f - g.y / g.w * .5f) * v.H : y;
        if (x < 0 || x > v.W || y < 16 * S || y > v.H) continue;
        // On a house in front of it, a marker would seem to speak of that house. Only the one that is read stays.
        const bool hidden = !v.world.sees(v.eye, p);
        s.clear =
            now - s.drawn > .3 ? float(!hidden) : clampv(s.clear + float(now - s.drawn) * (hidden ? -5 : 5), 0.f, 1.f);
        s.drawn = now;
        if (s.clear > 0 || int(k) == card) list.push_back({int(k), d, x, y, foot, hidden});
    }
    std::sort(list.begin(), list.end(), [](const Mark& a, const Mark& b) { return a.d < b.d; });
    std::vector<std::pair<Mark, Box>> kept;
    const int l = tongue();
    for (auto& m : list) {
        const Story& s = all[size_t(m.k)];
        const float w = v.font.width(s.name[l], 15.5f * S, Text::SERIF_BOLD), half = (w + 56 * S) / 2;
        Box small{m.x - 14 * S, m.y - 13 * S, m.x + 14 * S, m.y + 13 * S},
            full{m.x - half, m.y - 18 * S, m.x + half, m.y + 18 * S};
        auto free = [&](const Box& b) {
            for (auto& q : used)
                if (b.x0 < q.x1 && b.x1 > q.x0 && b.y0 < q.y1 && b.y1 > q.y0) return false;
            return true;
        };
        Box b = (m.d < NEAR && !m.hidden) || m.k == card || small.has(v.mouse) ? full : small;
        if (!free(b)) b = small;
        if (!free(b)) continue;
        used.push_back(b);
        kept.push_back({m, b});
    }
    for (size_t i = kept.size(); i-- > 0;) {  // the near ones on top
        auto& [m, b] = kept[i];
        const bool full = b.x1 - b.x0 > 30 * S, hot = b.has(v.mouse);
        const float alpha = m.k == card ? 1.f : all[size_t(m.k)].clear;
        if (m.foot > b.y1 + 3 * S)
            u.line({m.x, b.y1 - 3 * S}, {m.x, std::min(m.foot, b.y1 + 54 * S)}, 1.6f * S, PALE.withA(int(200 * alpha)));
        if (full) {
            u.cloth(b.x0 + 18 * S, m.y - 15.5f * S, b.x1 - b.x0 - 18 * S, 31 * S,
                    v.look.cloth.withA(int(v.look.cloth.a * alpha)), S, hot);
            u.text(b.x0 + 41 * S, m.y + 5.2f * S, 15.5f * S, all[size_t(m.k)].name[l],
                   v.look.ink.withA(int(255 * alpha)), 0, Text::SERIF_BOLD);
            heart(u, v.font, b.x0 + 19 * S, m.y, (hot ? 21 : 19) * S, m.k, alpha);
        } else heart(u, v.font, m.x, m.y, (hot ? 16 : 14) * S, m.k, alpha);
        spots.push_back({b, MARKER, m.k, m.d > 70 || m.hidden});
    }
}

void Stories::onMap(Ui& u, vec2 centre, float metres, float heading, float cx, float cy, float r, float S) const {
    const float s = std::sin(heading), c = std::cos(heading);
    for (auto& t : all) {
        const vec2 o = t.at - centre, q((o.x * c - o.y * s) / metres * r, -(o.x * s + o.y * c) / metres * r);
        if (length(q) > r - 7 * S) continue;
        u.heart(cx + q.x, cy + q.y, 6.6f * S, t.read ? SEWN : LINEN, false);
        u.heart(cx + q.x, cy + q.y + .2f * S, 5.1f * S, t.read ? LINEN : SEWN, false);
    }
}

bool Stories::button(Ui& u, const View& v, Box b, What what, int which, bool go) {
    const bool hot = b.has(v.mouse);
    if (hot) u.box(b.x0, b.y0, b.x1 - b.x0, b.y1 - b.y0, 6 * v.S, v.look.mark.withA(30));
    spots.push_back({b, what, which, go});
    return hot;
}
// The upper line of a card: what it is, the way back to the list, and the cross that closes it.
void Stories::head(Ui& u, const View& v, float x, float y, float w, const std::string& small, bool back) {
    const float S = v.S;
    u.text(x + 22 * S, y + 32 * S, 14 * S, small, v.look.soft, 0, Text::SERIF);
    const Box shut{x + w - 44 * S, y + 12 * S, x + w - 14 * S, y + 42 * S};
    const Color ink = button(u, v, shut, CLOSE, 0) ? v.look.mark : v.look.soft;
    const vec2 c((shut.x0 + shut.x1) / 2, (shut.y0 + shut.y1) / 2);
    const float a = 4.6f * S;
    u.line(c + vec2(-a, -a), c + vec2(a, a), 1.8f * S, ink);
    u.line(c + vec2(-a, a), c + vec2(a, -a), 1.8f * S, ink);
    if (!back) return;
    const std::string t = tr("All stories", "Todas as histórias");
    const float tw = v.font.width(t, 14 * S, Text::SERIF);
    const Box b{shut.x0 - tw - 18 * S, y + 12 * S, shut.x0 - 2 * S, y + 42 * S};
    const bool hot = button(u, v, b, ALL, 0);
    u.text(b.x0 + 8 * S, y + 32 * S, 14 * S, t, hot ? v.look.mark : v.look.soft, 0, Text::SERIF);
}
// A place to go to, over the whole width.
void Stories::place(Ui& u, const View& v, float x, float y, float w, const char* what, int k) {
    const float S = v.S;
    const bool hot = button(u, v, {x, y, x + w, y + 42 * S}, OPEN, k, true);
    heart(u, v.font, x + 23 * S, y + 21 * S, 13.5f * S, k, 1);
    const std::string d = metres(length(all[size_t(k)].at - here));
    const float dw = v.font.width(d, 13.5f * S, Text::SERIF);
    u.text(x + w - 14 * S - dw, y + 26 * S, 13.5f * S, d, v.look.soft, 0, Text::SERIF);
    float a = x + 46 * S;
    if (what) {
        u.text(a, y + 26 * S, 14 * S, what, v.look.soft, 0, Text::ITALIC);
        a += v.font.width(what, 14 * S, Text::ITALIC) + 7 * S;
    }
    u.text(a, y + 26.2f * S, 15.5f * S, all[size_t(k)].name[tongue()], hot ? v.look.mark : v.look.ink, 0,
           Text::SERIF_BOLD);
}
// From page to page of a card: where one is, back, and on.
void Stories::turner(Ui& u, const View& v, float x, float y, float w) {
    const float S = v.S;
    const std::string n = std::to_string(page + 1) + tr(" of ", " de ") + std::to_string(pages);
    u.text(x + 12 * S, y + 24 * S, 14 * S, n, v.look.soft, 0, Text::SERIF);
    float left = x + w - 4 * S;
    if (page + 1 < pages) {
        const std::string t = card == LIST ? tr("More", "Mais") : tr("Read on", "Continuar a ler");
        const float tw = v.font.width(t, 15.5f * S, Text::SERIF_BOLD);
        const Box b{left - tw - 34 * S, y, left, y + 38 * S};
        redCloth(u, b.x0, b.y0, b.x1 - b.x0, b.y1 - b.y0, S, b.has(v.mouse));
        u.text(b.x0 + 17 * S, y + 24.2f * S, 15.5f * S, t, PALE, 0, Text::SERIF_BOLD);
        spots.push_back({b, TURN, 1, false});
        left = b.x0 - 6 * S;
    }
    if (page > 0) {
        const std::string t = tr("Back", "Voltar");
        const float tw = v.font.width(t, 15 * S, Text::SERIF);
        const Box b{left - tw - 24 * S, y, left, y + 38 * S};
        const bool hot = button(u, v, b, TURN, -1);
        u.text(b.x0 + 12 * S, y + 24 * S, 15 * S, t, hot ? v.look.mark : v.look.ink, 0, Text::SERIF);
    }
}

void Stories::panel(Ui& u, const View& v, std::vector<Box>& used) {
    spots.clear();
    here = toMap(v.eye);
    if (all.empty()) return;
    const float S = v.S, W = v.W;
    const int l = tongue();
    const bool narrow = W / S < 620;
    shown += v.dt;
    int seen = 0;
    for (auto& s : all) seen += s.read;

    if (card == NONE) {  // a word on what one passes
        for (size_t k = 0; k < all.size(); k++) {
            const float d = length(all[k].at - here);
            if (d > 70) all[k].asked = all[k].read;
            else if (v.low && d < 27 && !all[k].asked && passing < 0) {
                passing = int(k);
                passed = 0;
                all[k].asked = true;
            }
        }
        if (passing < 0) return;
        passed += v.dt;
        if (passed > 9 || length(all[size_t(passing)].at - here) > 60) {
            passing = -1;
            return;
        }
        if (v.fingers) return;
        const std::string n = all[size_t(passing)].name[l], t = v.held ? tr("E: read its story", "E: ler a história")
                                                                       : tr("Read its story", "Ler a história");
        const float a = v.font.width(n, 16 * S, Text::SERIF_BOLD), b = v.font.width(t, 15 * S, Text::SERIF),
                    w = a + b + 78 * S, x = (W - w) / 2, y = v.word;
        const Box box{x, y, x + w, y + 42 * S};
        u.cloth(x, y, w, 42 * S, v.look.cloth, S);
        heart(u, v.font, x + 24 * S, y + 21 * S, (box.has(v.mouse) ? 14.5f : 13) * S, passing, 1);
        u.text(x + 45 * S, y + 26.4f * S, 16 * S, n, v.look.ink, 0, Text::SERIF_BOLD);
        u.text(x + 56 * S + a, y + 26.2f * S, 15 * S, t, v.look.mark, 0, Text::SERIF);
        spots.push_back({box, OPEN, passing, false});
        used.push_back(box);
        return;
    }

    // on a phone the card leaves the upper part of the picture to the town
    const float w = std::min(narrow ? W - 28 * S : 404 * S, W - 28 * S), x = 14 * S, in = x + 22 * S, iw = w - 44 * S,
                room = std::min(v.bottom - v.top, narrow && card >= 0 ? v.H * .56f : 1e9f);
    auto frame = [&](float h) {
        const float y = narrow ? v.bottom - h : v.top;
        u.cloth(x, y, w, h, v.look.cloth, S);
        spots.push_back({{x, y, x + w, y + h}, CARD, 0, false});
        used.push_back({x, y, x + w, y + h});
        return y;
    };
    if (card == LIST) {
        const float row = 42, gap = 4, top = 92;
        const int n = int(all.size()), fit = std::max(1, int((room / S - top - 12) / (row + gap))),
                  each = n <= fit ? n : std::max(1, int((room / S - top - 54) / (row + gap)));
        pages = (n + each - 1) / each;
        page = std::min(page, pages - 1);
        const int from = page * each, to = std::min(n, from + each);
        const float y = frame((top + float(to - from) * (row + gap) + (pages > 1 ? 48 : 6)) * S);
        head(u, v, x, y, w, "", false);
        u.text(in, y + 42 * S, 24 * S, tr("Stories of Vila Verde", "Histórias de Vila Verde"), v.look.ink, 0,
               Text::SERIF_BOLD);
        const std::string count =
            std::to_string(seen) + tr(" of ", " de ") + std::to_string(n) +
            tr(" read. The most important places come first.", " lidas. Os locais mais importantes vêm primeiro.");
        u.text(in, y + 68 * S, std::min(14 * S, iw / v.font.width(count, 1, Text::ITALIC)), count, v.look.soft, 0,
               Text::ITALIC);
        for (int k = from; k < to; k++)
            place(u, v, x + 10 * S, y + (top + float(k - from) * (row + gap)) * S, w - 20 * S, nullptr, k);
        if (pages > 1) turner(u, v, x + 10 * S, y + (top + float(to - from) * (row + gap) + 2) * S, w - 20 * S);
        return;
    }

    const Story& s = all[size_t(card)];
    std::vector<std::vector<std::string>> text;
    std::vector<float> tall;
    for (auto& e : s.events) {
        text.push_back(v.font.lines(e.text[l], BODY * S, iw, Text::SERIF));
        tall.push_back(24 + STEP * float(text.back().size()) + 10);
    }
    const std::vector<std::string> from =
        v.font.lines(std::string(tr("Sources: ", "Fontes: ")) + s.source[l], 12.5f * S, iw, Text::SERIF);
    const int go[2] = {next(), closest()}, ways = (go[0] >= 0) + (go[1] >= 0 && go[1] != go[0]);
    // the photos stand above the text, on the first page: as wide as the card, 5 to 3, and lower where there is little room
    const bool seen_ = !s.photos.empty();
    const std::string by = !seen_ ? "" : s.photos[size_t(photo)].text[l] + tr(". Photo: ", ". Fotografia: ") + s.photos[size_t(photo)].by;
    const float tallest = narrow ? room / S * .34f : room / S * .3f, large = seen_ ? std::min(iw / S * .6f, std::max(120.f, tallest)) : 0,
                small = s.photos.size() > 1 ? (narrow ? 34.f : 50.f) : 0, shown_ = seen_ ? large + (small > 0 ? small + 9 : 0) + 30 : 0;
    if (seen_) fetch(all[size_t(card)]);
    const float top = 104 + (page == 0 ? shown_ : 0), sources = 17 * float(from.size()) + 10,
                rest = sources + (ways ? 10 + 44 * float(ways) : 34);  // what comes after the last piece
    tall.push_back(rest);
    float sum = 0;
    for (float t : tall) sum += t;
    std::vector<size_t> starts = {0};
    if (104 + shown_ + sum > room / S) {  // as much as fits on one page, the rest behind "More"
        const float free = room / S - 104 - 54;
        float used = shown_;
        for (size_t k = 0; k < tall.size(); k++) {
            if (used > 0 && used + tall[k] > free) {
                starts.push_back(k);
                used = 0;
            }
            used += tall[k];
        }
    }
    pages = int(starts.size());
    page = std::min(page, pages - 1);
    const size_t a = starts[size_t(page)], b = page + 1 < pages ? starts[size_t(page) + 1] : tall.size();
    float h = top + (pages > 1 ? 56 : 8);
    for (size_t k = a; k < b; k++) h += tall[k];
    float y = frame(h * S);
    head(u, v, x, y, w,
         tr("Story ", "História ") + std::to_string(card + 1) + tr(" of ", " de ") + std::to_string(all.size()), true);
    const float title = std::min(26.f, iw / v.font.width(s.name[l], 1, Text::SERIF_BOLD) / S);
    u.text(in, y + 66 * S, title * S, s.name[l], v.look.ink, 0, Text::SERIF_BOLD);
    u.text(in, y + 88 * S, std::min(15.5f * S, iw / v.font.width(s.line[l], 1, Text::ITALIC)), s.line[l], v.look.soft,
           0, Text::ITALIC);
    if (seen_ && page == 0) {
        photos(u, v, in, y + 102 * S, iw, large * S, small * S);
        u.text(in, y + (102 + shown_ - 12) * S, std::min(12.5f * S, iw / v.font.width(by, 1, Text::SERIF)), by, v.look.soft, 0, Text::SERIF);
    }
    y += top * S;
    for (size_t k = a; k < std::min(b, text.size()); k++) {
        u.text(in, y + 13 * S, WHEN * S, s.events[k].when[l], v.look.mark, 0, Text::SERIF_BOLD);
        for (size_t i = 0; i < text[k].size(); i++)
            u.text(in, y + (36 + STEP * float(i)) * S, BODY * S, text[k][i], v.look.ink, 0, Text::SERIF);
        y += tall[k] * S;
    }
    if (b == tall.size()) {
        for (size_t i = 0; i < from.size(); i++)
            u.text(in, y + (9 + 17 * float(i)) * S, 12.5f * S, from[i], v.look.soft, 0, Text::SERIF);
        y += sources * S;
        if (!ways)
            u.text(in, y + 14 * S, 15 * S, tr("You have read them all.", "Já leu todas as histórias."), v.look.mark, 0,
                   Text::SERIF_BOLD);
        else {
            for (float at = in; at + 4 * S < in + iw; at += 7.7f * S)
                u.line({at, y + 2 * S}, {at + 4.7f * S, y + 2 * S}, 1.3f * S, v.look.mark.withA(120));
            for (int k = 0; k < ways; k++)
                place(u, v, x + 10 * S, y + (8 + 44 * float(k)) * S, w - 20 * S,
                      k ? tr("Closest", "Mais perto") : tr("Next", "A seguir"), go[k]);
        }
        y += (rest - sources) * S;
    }
    if (pages > 1) turner(u, v, x + 10 * S, y + 4 * S, w - 20 * S);
}

}  // namespace vv
