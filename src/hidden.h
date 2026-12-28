// What stands behind houses. A house is upright and solid, so it covers everything beyond it up to the edge of its
// roof. Seen from one place that edge is a single slope for each direction, and the slopes of all houses that are
// nearer than a thing tell whether the thing can be seen. Nothing that shows may ever be left out, so the houses count
// as somewhat smaller than they are.
#pragma once
#include "world.h"

namespace vv {

class Hidden {
public:
    void build(const World& w);
    void look(vec3 eye, float height);  // from here, so high above the ground
    // An upright round thing: the middle of its foot, its radius, the height of its top.
    bool post(vec2 p, float r, float top) const;
    bool box(vec2 lo, vec2 hi, float top) const;  // a box that stands along the axes
    bool on = true;

private:
    struct House {
        std::vector<vec2> r;
        std::vector<uint8_t> joined;  // another house goes on at this corner
        vec2 c;
        float rad, top;
    };
    std::vector<House> houses;
    static constexpr float SQUARE = 64, REACH = 230;
    static constexpr int SIDE = int(2 * (MODEL_RADIUS + SQUARE) / SQUARE) + 1;
    std::vector<std::vector<int>> squares;
    static constexpr int DIRS = 4096, RINGS = 12;
    static const float RING[RINGS];
    std::vector<vec2> dirs;
    std::vector<float> slope;  // for each ring all directions: of the houses inside that ring
    bool any = false;          // something is hidden at all
    vec3 at{0, -1e9f, 0};
    float ahead[DIRS], behind[DIRS];
    bool covered(float turn, float half, float near, float rise) const;
};

}  // namespace vv
