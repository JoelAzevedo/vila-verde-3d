// Cars that drive through the town. They keep to the right, follow the streets of the map, take turns at random at the
// junctions and slow down for bends and for one another. Only the surroundings of the camera are populated.
#pragma once
#include <array>
#include <map>

#include "hands.h"
#include "world.h"

namespace vv {

struct CarPose {
    float roll = 0;                                     // how far the wheels have turned, 0 to 2 pi
    float wheel = 0;                                    // how far the front ones steer to the right
    float nod = 0, sway = 0;                            // on its springs: the nose goes down, the right side goes up
    bool driven = false, brakes = false, back = false;  // somebody is in it; the lamps for the other two
    bool exact = false;  // the shader gets the angles as they are, not in steps: whoever sits in it sees every one of them
};
// For the shader, which takes it apart again; `slope` is how the ground climbs to the east and to the north.
Inst carInst(vec3 p, float yaw, float tint, vec2 slope, const CarPose& o);

class Traffic {
public:
    void build(const World& w);
    struct OnFoot {  // somebody on the road, or waiting beside a crossing: `wide` metres to each side count as in the
                     // way
        vec2 p;
        float wide;
    };
    struct Body {
        vec2 p, d;
        float v, half, wide;  // speed, half its length and width
        CarType type;
        int number;        // its place in `cars`
        float who;         // stays the same for as long as the car drives
        bool empty;        // nobody is to be seen at the wheel
        float wheel = 0;   // how far the front ones steer to the right
        bool own = false;  // the visitor sits in it and looks out
    };
    // The car of whoever looks at the model, see driving.h. The others keep clear of it.
    static constexpr CarType OWN = CAR_COMPACT;
    struct Guest {
        bool on = false, empty = false, own = false;  // own: the visitor looks out of it
        CarType type = OWN;
        vec2 p, d;
        float v = 0, who = 0, wheel = 0;
        Inst look;
        CarPose pose;
        vec2 lean;          // how the ground climbs ahead of it, and to its right
        Grasp hold[2];      // the hands of whoever drives
        vec2 lever;         // how far the end of the gear lever is from the middle, ahead and to the right, metres
        float revs = 850;   // of the engine, a minute
    } guest;
    // `still`: places the cars for a picture without moving time on.
    void alone();  // nobody else drives
    void step(const World& w, vec3 eye, float height, float hours, float dt, bool still,
              const std::vector<OnFoot>& people);
    std::array<std::vector<Mover>, CAR_TYPES> cars;
    std::vector<Body> bodies;

private:
    struct Link {
        int to, road;
        float side, limit;       // metres right of the middle of the street, metres per second
        float from = 0, up = 0;  // so many metres after its start and before its end belong to a junction
    };
    struct Car {
        std::vector<int> way;   // corners of the street graph still ahead; the first one lies behind
        std::vector<Link> via;  // via[k] leads from way[k] to way[k + 1]
        vec2 p, d;
        float v = 0, tint = 0, wait = 0, who = 0, spin = 0;  // the last: how far it has turned lately
        CarPose pose;
        std::vector<Berth> path;  // the ground it needs next
        struct Gate {
            float line, leave;  // metres to where it waits before a junction, and to where it has left it
        };
        std::vector<Gate> gates;
        float stop = 1e6f, most = 1e6f;  // it gives way: metres to go, metres per second
        CarType type = CAR_SMALL;
        bool on = false, behind = false, queued = false;  // stands behind another one, now and a moment ago
        float still = 0, push = 0;        // seconds that it has stood; seconds for which it squeezes past the others
        float give = 0;                   // and how close it gets then: so many metres less than they would like
        std::vector<size_t> holds, held;  // the cars that it waits for, now and a moment ago
        Was was;
    };
    std::vector<std::vector<Link>> out;
    struct Patch {  // a square of 128 m
        std::vector<int> starts;
        int pieces = 0;  // stretches of street of about 8 m
    };
    std::vector<Patch> patches;
    std::vector<std::pair<int, const Patch*>> near;  // round the camera; the first: starts in this one and those before
    std::vector<float> span;                         // half the width of a junction, 0 where only one street goes on
    std::vector<Car> all;
    bool begun = false;
    float since = 0;  // seconds that the drivers have not looked up
    Was guestWas;
    struct Turn {
        size_t first;  // the car that goes first
        bool now;
    };
    std::map<std::pair<size_t, size_t>, Turn> turns;  // of two cars whose ways cross
    Rng g{2025};
    vec2 corner(const World& w, const Car& c, size_t k) const;
    bool extend(const World& w, Car& c);
    bool place(const World& w, Car& c, vec2 eye, float nearest, float farthest);
    void foresee(const World& w, Car& c) const;
    void settle(const World& w);
    void untie();
    void agree(const World& w, size_t a, size_t b);
    void drive(const World& w, Car& c, float dt, const std::vector<OnFoot>& people);
    static constexpr float STRIDE = 1.5f, GAP = 1.1f;  // metres; seconds that they keep behind one another
};

}  // namespace vv
