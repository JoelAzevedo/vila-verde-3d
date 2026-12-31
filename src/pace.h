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

// On phones: how many dots of the town are drawn, 1 is the usual number across. There are more where the graphics have
// time to spare, and fewer where they cannot keep up.
// How many pictures there are in a second would tell nothing about that. While somebody walks, what lies ahead is made
// ready and sent to the card, and the pictures that are late for this reason would be as late with half of the dots. So
// now and then the program waits for a picture, and `card` is how long the graphics worked on it.
class Dots {
public:
    enum Wish { EVEN, SHARP, QUICK };  // the best of both, rather sharp, rather many pictures a second
    float most = 1;                    // with so many every dot of the window is drawn
    float share = 1;
    float next(double card, double one);                          // in seconds; `one`: from one picture to the next
    double again() const { return hot ? .4 : n < 4 ? .7 : 2.5; }  // so long until the next picture that is waited for
    void want(Wish w);
    Wish wanted() const { return wish; }

private:
    Wish wish = EVEN;
    std::array<double, 4> seen{};  // the last times with this share
    int n = 0;
    bool hot = false;  // the last one took too long: is that so again?
};

}  // namespace vv
