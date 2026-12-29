// A car of one's own. Gas, brake and wheel do what they do in a small car: it takes time to gather speed, turns in
// wider bends the faster it goes, leans on its springs, rolls back on a hill and stops at walls, cars and people.
#pragma once
#include "renderer.h"

namespace vv {

class Driving {
public:
    struct Wish {
        float gas = 0, wheel = 0;          // -1 to 1: brake or go back, and go; to the left and to the right
        bool hand = false, hurry = false;  // the handbrake; the pedal right down
    };
    using Others = std::function<vec2(vec2, float)>;  // moves a round body out of the way of cars and people

    // Puts it on a street close by, on the right-hand side, the way one looks. False where there is none.
    bool start(const World& w, vec2 near, float yaw, const Others& others);
    void step(const World& w, const Wish& k, float dt, const Others& others);
    float yaw() const { return std::atan2(d.x, d.y); }  // clockwise from north, as the camera has it
    vec3 place(vec3 q) const;                           // from the frame of the car: x ahead, y up, z to the right
    // Nobody is to be seen in it, or nobody is in it.
    Traffic::Guest guest(bool empty, bool left) const;  // for the others and for the picture
    float climb() const { return dot(lean, d); }        // of the street, metres up for each metre ahead

    bool on = false;  // there is one
    vec2 p, d{0, 1};  // the middle between its ends; where it points
    float v = 0;      // metres a second, below 0 in reverse
    float z = 0;      // height of the ground below it
    vec2 lean;        // how that ground climbs, to the east and to the north
    CarPose pose;
    CarType type = Traffic::OWN;
    float tint = 8.5f / 16, who = .4f;  // colour; who sits at the wheel

private:
    static constexpr float MOST = 27, HURRY = 38, BACK = 6,
                           FIELD = 8;              // metres a second: usual, at most, back, on grass
    static constexpr float R = .34f, KERB = .24f;  // of the discs along its outline; the highest step it takes
    float nodding = 0, swaying = 0;
    void tick(const World& w, const Wish& k, float h, const Others& others);
    void stand(const World& w, float share);
    bool fits(const World& w, vec2 at, vec2 dir, const Others& others) const;
    std::vector<vec2> discs() const;  // ahead and to the right of its middle
};

// Follows a car: from behind and above, where houses leave room, or from the seat of whoever drives.
class Chase {
public:
    bool inside = false;
    float reach = 1;                   // how far behind it, times the usual distance
    void begin(const Driving& c);      // at rest behind it
    void change();                     // from outside to inside and back
    void turn(float right, float up);  // the mouse looks around, by so many radians
    // `covered`: how high something that moves rises above the ground at a place.
    Camera step(const World& w, const Driving& c, float dt, const std::function<float(vec2)>& covered = {});

private:
    float yaw = 0, high = 0, back = 6, hill = 0;  // smoothed: heading, height, distance, slope
    float lift = 0;                               // it looks down from higher up where something stands behind the car
    float aside = 0, above = 0, idle = 9;         // what the mouse has added, and for how long it has been at rest
};

}  // namespace vv
