#include "toolbar.h"

#include <algorithm>
#include <cmath>

#include "look.h"
#include "words.h"

namespace vv {

void Toolbar::draw(Ui& u, const Text& f, const State& s, const Look& look, float W, float H, float S, float free) {
    struct Item {
        Tool what;
        const char* key;
        std::string word;
        float w = 0;
        bool on = false;
    };
    std::vector<Item> items = {
        {PLACES, "1-9", tr("Go to", "Ir para")}, {STORIES, "I", tr("Stories", "Histórias")},
        {FOOT, "", tr("On foot", "A pé")},       {DRONE, "F", tr("Drone", "Drone")},
        {CAR, "G", tr("Car", "Carro")},          {HOUR, "T", s.clock},
        {NAMES, "L", tr("Names", "Nomes")},      {SOURCE, "V", tr("What is real", "O que é real")},
        {MEASURE, "R", tr("Measure", "Medir")},  {SETTINGS, "", tr("Settings", "Definições")}};
    if (s.held) items.push_back({MOUSE, "Esc", tr("Use the mouse here", "Usar o rato aqui")});
    if (s.held) open = NONE;
    for (auto& i : items) i.on = s.on[i.what];
    auto lists = [](Tool t) { return t == PLACES || t == SETTINGS; };
    auto parted = [](Tool t) { return t == FOOT || t == HOUR || t == NAMES; };  // a line stands before these

    // As large as the bar of the page; where the window is narrow first the scale goes, then everything gets smaller.
    float Z = S, total = 0;
    bool scale = !s.held;
    auto measure = [&] {
        total = 20 * Z + 3 * Z * float(items.size() - 1);
        for (auto& i : items) {
            const float key = *i.key ? std::max(20 * Z, f.width(i.key, 11.5f * Z) + 11 * Z) + 7 * Z : 0;
            const float word = i.what == HOUR ? f.width("00:00", 15.8f * Z, Text::SERIF)
                                              : f.width(i.word, 15.8f * Z, i.on ? Text::SERIF_BOLD : Text::SERIF);
            i.w = 24 * Z + key + word + (i.what == HOUR && scale ? 151 * Z : 0) + (lists(i.what) ? 16 * Z : 0) +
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
    struct Row {
        std::string key, word;
        Tool what;
        int place;
    };
    std::vector<Row> rows;
    if (open == PLACES)
        for (size_t k = 0; k < s.places.size(); k++) {
            const int number = k + 1 == s.places.size() ? 0 : int(k) + 1;
            rows.push_back({std::to_string(number), s.places[k], PLACES, number});
        }
    else
        for (auto& [what, word] : s.settings)
            rows.push_back({what == LEVEL ? "J" : what == SOUND ? "O" : what == LIMIT ? "X" : "+", word, what, 0});
    float w = 0;
    for (auto& r : rows) w = std::max(w, f.width(r.word, 16 * Z, Text::SERIF));
    const float row = 36 * Z, lh = row * float(rows.size()) + 20 * Z, lw = w + 72 * Z, ly = y0 - 8 * Z - lh,
                lx = open == PLACES ? listX : std::min(listX, listEnd - lw);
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
    if (t != LEVEL && t != SOUND && t != LIMIT && t != SPEED)  // these can be used again and again
        open = (t == PLACES || t == SETTINGS) && place < 0 && open != t ? t : NONE;
    return t;
}

bool Toolbar::grab(vec2 p) {
    const Spot* b = at(p);
    return b && b->what == HOUR && p.x > scale0 - 12 && p.x < scale1 + 12;
}
float Toolbar::hourAt(vec2 p) const { return clampv((p.x - scale0) / (scale1 - scale0), 0.f, 1.f) * 23.95f; }

}  // namespace vv
