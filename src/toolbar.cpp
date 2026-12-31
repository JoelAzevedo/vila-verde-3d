#include "toolbar.h"

#include <algorithm>
#include <cmath>

#include "look.h"
#include "words.h"

namespace vv {

// Small signs made of threads, s dots high: a magnifying glass, the four corners of a screen, and for what was found a street
// sign, a shop, a house and a flag.
enum Sign { HOUSE = 1, STREET, SHOP, PLACE, GLASS, WHOLE, PART };
static void sign(Ui& u, int what, float x, float y, float s, Color c) {
    const float k = s / 24, w = 1.8f * k;
    auto P = [&](float a, float b) { return vec2(x + (a - 12) * k, y + (b - 12) * k); };
    auto thread = [&](std::initializer_list<vec2> p) {
        for (auto a = p.begin(), b = a + 1; b != p.end(); a = b++) u.strand(*a, *b, w, c);
    };
    if (what == GLASS) {
        u.ring(P(10.5f, 10.5f).x, P(10.5f, 10.5f).y, 7 * k, w, c);
        thread({P(15.2f, 15.2f), P(20, 20)});
    } else if (what == WHOLE || what == PART) {
        for (int i = 0; i < 4; i++) {
            const float a = i & 1 ? 1.f : -1.f, b = i & 2 ? 1.f : -1.f, out = what == WHOLE ? 7.5f : 2.8f, in = what == WHOLE ? 2.8f : 7.5f;
            thread({P(12 + a * in, 12 + b * out), P(12 + a * out, 12 + b * out), P(12 + a * out, 12 + b * in)});
        }
    } else if (what == STREET) {
        thread({P(12, 4), P(12, 20)});
        thread({P(5, 5.5f), P(16, 5.5f), P(19, 8.2f), P(16, 10.9f), P(5, 10.9f), P(5, 5.5f)});
    } else if (what == SHOP) {
        thread({P(4.5f, 9.5f), P(6, 5), P(18, 5), P(19.5f, 9.5f), P(4.5f, 9.5f)});
        thread({P(6, 10), P(6, 19), P(18, 19), P(18, 10)});
        thread({P(10, 19), P(10, 14), P(14, 14), P(14, 19)});
    } else if (what == HOUSE) {
        thread({P(4.5f, 11), P(12, 5), P(19.5f, 11)});
        thread({P(6.5f, 10), P(6.5f, 19.5f), P(17.5f, 19.5f), P(17.5f, 10)});
        thread({P(10, 19.5f), P(10, 14.5f), P(14, 14.5f), P(14, 19.5f)});
    } else if (what == PLACE) {
        thread({P(7, 4.5f), P(7, 20)});
        thread({P(7, 5), P(18, 8), P(7, 12)});
    } else u.heart(x, y, s * .38f, c, false);
}

void Toolbar::draw(Ui& u, const Text& f, const State& s, const Look& look, float W, float H, float S, float free) {
    struct Item {
        Tool what;
        const char* key;
        std::string word;
        float w = 0;
        bool on = false;
    };
    std::vector<Item> items = {
        {PLACES, "", tr("Search", "Procurar")},  {STORIES, "I", tr("Stories", "Histórias")},
        {FOOT, "", tr("On foot", "A pé")},       {DRONE, "F", tr("Drone", "Drone")},
        {CAR, "G", tr("Car", "Carro")},          {HOUR, "T", s.clock},
        {NAMES, "L", tr("Names", "Nomes")},      {SOURCE, "V", tr("What is real", "O que é real")},
        {MEASURE, "R", tr("Measure", "Medir")},  {SETTINGS, "", tr("Settings", "Definições")}};
    if (s.held) items.push_back({MOUSE, "Esc", tr("Use the mouse here", "Usar o rato aqui")});
    else items.push_back({FULL, "", s.full ? tr("Leave", "Sair") : tr("Full screen", "Ecrã inteiro")});
    if (s.held) open = NONE;
    for (auto& i : items) i.on = s.on[i.what] || (i.what == PLACES && open == PLACES);
    auto lists = [](Tool t) { return t == SETTINGS; };
    auto signed_ = [](Tool t) { return t == PLACES || t == FULL; };  // with a sign instead of a key
    auto parted = [](Tool t) { return t == FOOT || t == HOUR || t == NAMES || t == FULL; };  // a line stands before these

    // As large as the bar of the page; where the window is narrow first the scale goes, then everything gets smaller.
    float Z = S, total = 0;
    bool scale = !s.held;
    auto measure = [&] {
        total = 20 * Z + 3 * Z * float(items.size() - 1);
        for (auto& i : items) {
            const float key = *i.key ? std::max(20 * Z, f.width(i.key, 11.5f * Z) + 11 * Z) + 7 * Z : 0;
            const float word = i.what == HOUR ? f.width("00:00", 15.8f * Z, Text::SERIF)
                                              : f.width(i.word, 15.8f * Z, i.on ? Text::SERIF_BOLD : Text::SERIF);
            i.w = 24 * Z + key + word + (i.what == HOUR && scale ? 151 * Z : 0) + (lists(i.what) ? 16 * Z : 0) + (signed_(i.what) ? 29 * Z : 0) +
                  (parted(i.what) ? 11 * Z : 0);
            total += i.w;
        }
    };
    measure();
    const float room = W - 24 * S;
    if (total > room && scale) scale = false, measure();
    if (total > room) Z = S * std::max(.62f, room / total), measure();

    spots.clear();
    panels.clear();
    const float h = 42 * Z, y0 = H - 16 * S - h - 16 * Z, yc = y0 + 8 * Z + h / 2;
    float x = (W - total) / 2;
    if (x + total > W - free && total + free + 12 * S < W) x = W - free - total;
    left = x;
    right = x + total;
    top = y0;
    u.cloth(x, y0, total, h + 16 * Z, look.cloth, Z);
    panels.push_back({x, y0, x + total, H, NONE, -1});
    x += 10 * Z;
    float listX = x, listEnd = x;
    for (auto& i : items) {
        if (parted(i.what)) {
            u.line({x + 4 * Z, yc - 13 * Z}, {x + 4 * Z, yc + 13 * Z}, std::max(1.f, Z), look.line);
            x += 11 * Z;
            i.w -= 11 * Z;
        }
        const Spot b{x, yc - h / 2, x + i.w, yc + h / 2, i.what, -1};
        const bool listed = i.what == open, over = !s.held && b.has(s.mouse);
        if (listed) listX = x, listEnd = x + i.w;
        const Color on = i.on ? RED : look.cloth.withA(255), ink = i.on ? PALE : i.what == MOUSE ? look.soft : look.ink;
        if (i.on) redCloth(u, x, yc - h / 2, i.w, h, Z, over);
        else if (over || listed || i.what == MOUSE)
            u.box(x + 2 * Z, yc - h / 2 + 2 * Z, i.w - 4 * Z, h - 4 * Z, 6 * Z,
                  look.mark.withA(over || listed ? 34 : 16));
        float px = x + 12 * Z;
        if (*i.key) px += keyCap(u, f, px, yc, Z, i.key, on, ink) + 7 * Z;
        if (signed_(i.what)) sign(u, i.what == PLACES ? GLASS : s.full ? PART : WHOLE, px + 10 * Z, yc, 21 * Z, ink), px += 29 * Z;
        if (i.what == HOUR && scale) {  // a thread, and a button on it that can be moved
            const float w = 138 * Z, step = 7.7f * Z;
            for (float at = 0; at + step * .6f < w; at += step)
                u.line({px + at, yc}, {px + at + step * .62f, yc}, 1.8f * Z, look.soft.withA(210));
            scale0 = px;
            scale1 = px + w;
            u.button(px + w * s.hours / 24, yc, 11 * Z, Color(170, 52, 54));
            px += w + 13 * Z;
        }
        u.text(px, yc + 5.3f * Z, 15.8f * Z, i.word, ink, 0, i.on ? Text::SERIF_BOLD : Text::SERIF);
        if (lists(i.what)) {  // an arrow: there is a list
            const float ax = x + i.w - 16 * Z, ay = yc + (listed ? 2 : -2) * Z, d = (listed ? -4.f : 4.f) * Z;
            u.line({ax - 4 * Z, ay}, {ax, ay + d}, 1.7f * Z, look.soft);
            u.line({ax, ay + d}, {ax + 4 * Z, ay}, 1.7f * Z, look.soft);
        }
        if (!s.held) spots.push_back(b);
        x += i.w + 3 * Z;
    }
    if (open == NONE) return;
    if (open == PLACES) return finder(u, f, s, look, listX, y0 - 8 * Z, std::min(560 * Z, W - 24 * S), Z);
    struct Row {
        std::string key, word;
        Tool what;
        int place;
    };
    std::vector<Row> rows;
    for (auto& [what, word] : s.settings)
        rows.push_back({what == LEVEL ? "J" : what == SOUND ? "O" : what == LIMIT ? "X" : "+", word, what, 0});
    float w = 0;
    for (auto& r : rows) w = std::max(w, f.width(r.word, 16 * Z, Text::SERIF));
    const float row = 36 * Z, lh = row * float(rows.size()) + 20 * Z, lw = w + 72 * Z, ly = y0 - 8 * Z - lh,
                lx = std::min(listX, listEnd - lw);
    u.cloth(lx, ly, lw, lh, look.cloth, Z);
    panels.push_back({lx, ly, lx + lw, y0, NONE, -1});
    for (size_t k = 0; k < rows.size(); k++) {
        const Spot b{lx + 10 * Z,      ly + 10 * Z + row * float(k),
                     lx + lw - 10 * Z, ly + 10 * Z + row * float(k + 1),
                     rows[k].what,     rows[k].place};
        if (b.has(s.mouse)) u.box(b.x0, b.y0, b.x1 - b.x0, row, 6 * Z, look.mark.withA(34));
        const float c = keyCap(u, f, b.x0 + 9 * Z, (b.y0 + b.y1) / 2, Z, rows[k].key, look.cloth.withA(255), look.ink);
        u.text(b.x0 + 19 * Z + c, (b.y0 + b.y1) / 2 + 5.4f * Z, 16 * Z, rows[k].word, look.ink, 0, Text::SERIF);
        spots.push_back(b);
    }
}

// The search: what was found, the best one ready for Enter, and below it what has been typed. Without a letter: the places.
void Toolbar::finder(Ui& u, const Text& f, const State& s, const Look& look, float x, float bottom, float w, float Z) {
    const bool any = !s.asked.empty();
    const size_t n = any ? std::max<size_t>(1, s.found.size()) : s.places.size();
    const float row = (any ? 44 : 34) * Z, h = row * float(n) + 74 * Z, y = bottom - h, in = 14 * Z;
    u.cloth(x, y, w, h, look.cloth, Z);
    panels.push_back({x, y, x + w, bottom + 8 * Z, NONE, -1});
    for (size_t k = 0; k < n; k++) {
        const float at = y + in + row * float(k), yc = at + row / 2;
        if (any && s.found.empty()) {
            u.text(x + in + 14 * Z, yc + 6 * Z, 17 * Z, tr("Nothing here has that name", "Nada aqui tem esse nome"), look.soft, 0, Text::ITALIC);
            break;
        }
        const Spot b{x + in, at, x + w - in, at + row, PLACES, int(k)};
        const bool on = any && int(k) == s.hit, over = b.has(s.mouse);
        const Color ink = on ? PALE : look.ink, soft = on ? PALE : look.soft;
        if (on) redCloth(u, b.x0, b.y0, b.x1 - b.x0, row, Z, over);
        else if (over) u.box(b.x0, b.y0, b.x1 - b.x0, row, 6 * Z, look.mark.withA(34));
        if (any) {
            const State::Found& e = s.found[k];
            sign(u, e.sign, b.x0 + 25 * Z, yc, 22 * Z, e.sign ? ink : on ? PALE : RED);
            const float note = f.width(e.note, 14 * Z), left = b.x0 + 49 * Z, room = b.x1 - 14 * Z - note - 18 * Z - left,
                        size = std::min(18 * Z, room / std::max(.01f, f.width(e.name, 1, Text::SERIF)));
            u.text(left, yc + size * .33f, size, e.name, ink, 0, Text::SERIF);
            const float a = left + f.width(e.name.substr(0, size_t(e.from)), size, Text::SERIF),
                        c = left + f.width(e.name.substr(0, size_t(e.to)), size, Text::SERIF);
            if (e.to > e.from) u.line({a, yc + size * .33f + 4.6f * Z}, {c, yc + size * .33f + 4.6f * Z}, 2 * Z, on ? PALE : look.mark);
            u.text(b.x1 - 14 * Z - note, yc + 5 * Z, 14 * Z, e.note, soft);
        } else {
            const int number = k + 1 == n ? 0 : int(k) + 1;  // the key that goes there; there are ten of them
            if (number < 10) keyCap(u, f, b.x0 + 14 * Z, yc, Z, std::to_string(number), look.cloth.withA(255), look.ink);
            u.text(b.x0 + 48 * Z, yc + 5.6f * Z, 17 * Z, s.places[k], look.ink, 0, Text::SERIF);
        }
        spots.push_back(b);
    }
    const float ly = bottom - 58 * Z, yc = bottom - 30 * Z, step = 9 * Z;
    for (float a = x + in; a + step * .6f < x + w - in; a += step) u.line({a, ly}, {a + step * .6f, ly}, 1.3f * Z, look.mark.withA(150));
    sign(u, GLASS, x + in + 25 * Z, yc, 23 * Z, look.ink);
    const float left = x + in + 49 * Z;
    const std::string hint = tr("Enter: go    Esc: close", "Enter: ir    Esc: fechar");
    const float wide = f.width(s.asked, 19 * Z, Text::SERIF);
    if (any) u.text(left, yc + 6.4f * Z, 19 * Z, s.asked, look.ink, 0, Text::SERIF);
    else u.text(left + 6 * Z, yc + 6.4f * Z, 18 * Z, tr("Street, shop or place", "Rua, loja ou local"), look.soft, 0, Text::SERIF);
    if (s.caret) u.box(left + wide + (any ? 3 : 0) * Z, yc - 12 * Z, 2 * Z, 24 * Z, Z, look.mark);
    if (left + wide + 30 * Z < x + w - in - 14 * Z - f.width(hint, 13.5f * Z)) u.text(x + w - in - 14 * Z - f.width(hint, 13.5f * Z), yc + 5 * Z, 13.5f * Z, hint, look.soft);
}

const Toolbar::Spot* Toolbar::at(vec2 p) const {
    for (auto& b : spots)
        if (b.has(p)) return &b;
    return nullptr;
}
bool Toolbar::inPanel(vec2 p) const {
    for (auto& b : panels)
        if (b.has(p)) return true;
    return false;
}

Toolbar::Tool Toolbar::click(vec2 p, int& place) {
    place = -1;
    const Spot* b = at(p);
    if (!b) return open = NONE;
    const Tool t = b->what;
    place = b->place;
    if (t != LEVEL && t != SOUND && t != LIMIT && t != SPEED && t != FULL)  // these can be used again and again
        open = (t == PLACES || t == SETTINGS) && place < 0 && open != t ? t : NONE;
    return t;
}

bool Toolbar::grab(vec2 p) {
    const Spot* b = at(p);
    return b && b->what == HOUR && p.x > scale0 - 12 && p.x < scale1 + 12;
}
float Toolbar::hourAt(vec2 p) const { return clampv((p.x - scale0) / (scale1 - scale0), 0.f, 1.f) * 23.95f; }

}  // namespace vv
