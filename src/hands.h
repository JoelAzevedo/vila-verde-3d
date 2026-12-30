// The hands of whoever drives the visitor's car. They hold the steering wheel on both sides and go with it. When it turns
// further than an arm likes to follow, one after the other lets go and takes hold again, while the other one keeps it;
// on a straight street they come back to where they were, and the right one changes gear.
#pragma once
#include "people.h"

namespace vv {

struct Grasp {       // what one hand does
    float at = 0;    // where on the rim, clockwise from the top, radians
    float off = 0;   // how far it has let go, 0 to 1
    float knob = 0;  // how far it is on its way to the gear lever, 0 to 1
};

class Hands {
public:
    Grasp hold[2];  // left and right
    void begin();
    void step(float turned, float dt);  // `turned`: the steering wheel to the right, radians
    bool change();                      // of gear: false while the right hand is needed at the wheel
    bool busy() const { return shift >= 0; }
    float lever() const;  // how far the lever has moved, 0 to 1

private:
    static constexpr float HOME = 1.63f, HIGH = .3f, LOW = 2.85f;  // from the top; and where arms end
    static constexpr float GO = .3f, WAIT = .07f, PUSH = .17f, BACK = .34f;
    struct {
        float grip = 0;                 // where on the wheel it holds, seen from the top of that
        float t = -1, takes = .3f;      // on its way to another place: how much of it is done
        float from = 0, to = 0;
    } hand[2];
    float was = 0, spin = 0, calm = 0;  // of the wheel: before, radians a second, for how long it has been still
    float shift = -1;                   // seconds since the right hand has left for the lever
    void move(int s, float to);
};

// Both arms, finer than those of the people in the streets: data/driver.bin, made by tools/make_driver.py. Everything is
// told for the left one; the right one is its mirror.
struct Arms {
    enum { UPPER, FORE, HAND = FORE + 3, EACH = HAND + 16, ALL = 2 * EACH };  // the forearm twists in three parts
    std::vector<SkinVertex> v;
    std::vector<uint16_t> i;
    static constexpr int WHO = 4;          // whose arms they are, see Figure::who
    static constexpr float MIDDLE = 1.2f;  // height round which they are stored
    bool load(std::string& err);

    struct Seat {  // as seen from the hips of whoever sits there: x to the left, y up, z ahead
        vec3 wheel;
        float rim = .185f, column = .437f;  // radius, and how far the wheel leans, radians
        vec3 knob;                          // the end of the gear lever
        vec3 shoulder[2];
    };
    // Turns shoulders, elbows, wrists and fingers so that the hands are where they belong and no joint is bent more than
    // it has to be. For each bone a 3 x 4 matrix, row by row.
    void pose(const Seat& s, const Grasp (&g)[2], float dt, float* to);

private:
    vec3 rim;         // the middle of it as the hand that holds it sees it
    float slant = 0;  // how far it crosses the palm at a slant, radians
    vec3 pivot[EACH], along[EACH];
    quat rest[EACH], bend[3][EACH];  // the last: of the fingers, round the rim, open, on the lever
    struct {
        float roll = .3f, swing = .6f;  // of the hand round the rim, and of the elbow outwards
    } last[2];
    bool begun = false;
};

}  // namespace vv
