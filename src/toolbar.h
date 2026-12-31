// The tools at the bottom of the window: a click uses one, and its key does the same. They stay while one walks, when
// the mouse only looks around and just the keys work. In a web page web/index.html shows the same tools.
#pragma once
#include <string>
#include <vector>

#include "text.h"

namespace vv {

class Toolbar {
public:
    enum Tool {
        NONE = -1,
        PLACES,
        STORIES,
        FOOT,
        DRONE,
        CAR,
        HOUR,
        NAMES,
        SOURCE,
        MEASURE,
        SETTINGS,
        FULL,
        LEVEL,
        SOUND,
        LIMIT,
        SPEED,
        MOUSE
    };
    struct State {
        bool on[MOUSE + 1] = {};  // which of them are in use
        float hours = 12;
        std::string clock;
        std::vector<std::string> places;                     // where one can go, the overview last
        struct Found {
            int sign;  // 0 heart, 1 house, 2 street, 3 shop, 4 place, as in search.h
            std::string name, note;
            int from, to;  // the letters of the name that were asked for
        };
        std::string asked;         // what somebody types to find a place
        std::vector<Found> found;  // and what there is of that name
        int hit = 0;               // the one that Enter takes
        bool caret = true;
        bool full = false;                                   // the program has the whole screen
        std::vector<std::pair<Tool, std::string>> settings;  // how each of them is set at present
        bool held = false;                                   // the mouse belongs to the view, so there is no pointer
        vec2 mouse;
    };

    // `free`: how much of the right-hand end the small map needs; the bar makes room for it if it can.
    void draw(Ui& u, const Text& f, const State& s, const struct Look& look, float W, float H, float S, float free);
    void hide() { spots.clear(), open = NONE, left = right = 0; }

    bool covers(vec2 p) const { return at(p) || inPanel(p); }
    bool links(vec2 p) const { return at(p) != nullptr; }
    // Uses the tool under the mouse; `place` receives the number of the one that was chosen from the list, or -1.
    Tool click(vec2 p, int& place);
    bool grab(vec2 p);           // the button went down on the scale of the hours
    float hourAt(vec2 p) const;  // where the mouse is on it
    Tool open = NONE;            // the list that is open: PLACES, which is the search, or SETTINGS

    float left = 0, right = 0, top = 0;  // where the bar is, for what stands beside it and above

private:
    struct Spot {
        float x0, y0, x1, y1;
        Tool what;
        int place;
        bool has(vec2 p) const { return p.x >= x0 && p.x <= x1 && p.y >= y0 && p.y <= y1; }
    };
    std::vector<Spot> spots, panels;  // what was drawn last
    float scale0 = 0, scale1 = 1;     // the two ends of the hours

    const Spot* at(vec2 p) const;
    bool inPanel(vec2 p) const;
    void finder(Ui& u, const Text& f, const State& s, const struct Look& look, float x, float bottom, float w, float Z);
};

}  // namespace vv
