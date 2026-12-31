// How many pictures are drawn in a second. The screen decides when it can show one; this decides for which of them the
// town is drawn. Sixty a second look smooth and leave the computer cool and quiet, so there are never more unless
// somebody asks for them. All times come from outside, in seconds: tests/pace.cpp tries it with screens of many kinds.
#pragma once
#include <array>
#include <vector>

namespace vv {

class Pace {
public:
    static constexpr int USUAL = 60, MOST = 1000;
    int limit = USUAL;  // pictures a second, 0 for as many as there can be

    std::vector<int> choices() const;     // from 60 up, among them what this screen shows; 0 comes last
    int next(int way) const;              // the choice after the present one, or before it with -1
    int screen() const { return shows; }  // pictures that the screen shows in a second, 0 while nobody knows
    bool beyond() const { return shows && (!limit || limit > shows * 1.03); }  // the screen shows fewer than allowed

    // In a window. For a screen with so many pictures a second: how many of them one of ours stays (glfwSwapInterval).
    int interval(double rate);
    double wait(double now);  // seconds to rest before the next picture is begun

    // In a web page. The browser calls for every picture that the screen can show: true if the town should be drawn
    // for this one.
    bool wants(double now);
    double between() const { return beat; }  // from one call to the next, 0 while that is not known

private:
    static int named(double rate);  // 59.94 pictures a second go by the name of 60
    void learn(double now);

    int shows = 0;
    double due = 0;         // when the next picture should begin
    bool fits = false;      // the screen could keep the pace alone
    bool byScreen = false;  // and it does
    int run = 0;            // pictures in a row that could begin too soon, or below 0 those that could not
    double called = 0, beat = 0;
    std::array<double, 64> gaps{};
    size_t calls = 0;
};

// On phones: what share of the dots across is drawn, down to half of them when the graphics cannot keep up. Phones do
// not tell how long their graphics work on a picture, so all this has to go by is how many of them there are in a
// second.
class Dots {
public:
    static constexpr float LEAST = .5f;
    static constexpr int CALM = 6;
    float share = 1;
    // Asked every second or two. `v`: pictures a second since the last time. `same`: the view has hardly changed since
    // then. Whoever climbs has more to draw with every second, and two such numbers would tell nothing about the dots.
    float next(double v, double goal, bool same);

private:
    float most = 1, settled = 1;  // the share that worked, and the last one that it kept up with
    double had = 0;               // seconds for a picture with `hadShare` of the dots, in this same view; 0: not known
    float hadShare = 1;
    bool matter = true;  // fewer dots make it faster, as far as anybody could see
    int patience = 0, pause = 20, quick = 0;
    int calm = CALM;  // so many times it has to keep up before it dares to be sharper; more after each failure
};

}  // namespace vv
