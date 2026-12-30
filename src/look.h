// How the panels look: linen with a seam, as on the start page, and the red of its button. At night the linen is a dark
// one, so that it does not glare in a dark town. The page has the same colours in web/index.html.
#pragma once
#include "text.h"

namespace vv {

struct Look {
    Color cloth, ink, soft;  // the linen, what is written on it, and what is less important
    Color mark;              // years and other small headings
    Color line;              // round a key, and between two groups
    float night = 0;
    static Look at(float night) {  // 0 by day, 1 at night
        const float t = clampv(night, 0.f, 1.f);
        return {
            mix(Color(248, 243, 232), Color(43, 33, 27, 238), t),     mix(Color(46, 36, 30), Color(250, 246, 240), t),
            mix(Color(90, 78, 70), Color(216, 204, 185), t),          mix(Color(158, 42, 43), Color(240, 169, 160), t),
            mix(Color(90, 78, 70, 112), Color(250, 246, 240, 96), t), t};
    }
};
inline const Color RED(158, 42, 43), DEEP(130, 32, 33),
    PALE(250, 246, 240);  // of buttons, under the mouse, and of the words on them

// A button of red cloth, for what is in use and for the next step.
inline void redCloth(Ui& u, float x, float y, float w, float h, float S, bool over = false) {
    u.cloth(x, y, w, h, over ? DEEP : RED, S, true, false);
}
// One key, drawn as the cap of a key with its letter. `on` is the colour that it lies on. Returns how wide it is.
inline float keyCap(Ui& u, const Text& f, float x, float y, float S, const std::string& k, Color on, Color ink) {
    const float size = 11.5f * S, w = std::max(20 * S, f.width(k, size) + 11 * S), h = 20 * S, e = std::max(1.f, S);
    u.box(x, y - h / 2, w, h, 4 * S, mix(on, ink, .42f));
    u.box(x + e, y - h / 2 + e, w - 2 * e, h - 2 * e, 4 * S - e, on);
    u.text(x + (w - f.width(k, size)) / 2, y + size * .36f, size, k, mix(on, ink, .85f));
    return w;
}
// Words that stand on the picture itself: the town behind them is a little darker, and they throw a soft shadow.
inline void onPicture(Ui& u, float x, float y, float size, const std::string& s, int font = Text::SERIF,
                      float alpha = 1) {
    const float w = u.font->width(s, size, font);
    u.shade(vec2(x + w / 2, y - size * .3f), vec2(w / 2, size * .25f), 0, size * .75f,
            Color(20, 12, 6, int(46 * alpha)));
    u.text(x, y + size * .045f, size, s, Color(18, 12, 8, int(255 * alpha)), -.62f, font);
    u.text(x, y, size, s, Color(255, 255, 255, int(255 * alpha)), 0, font);
}

}  // namespace vv
