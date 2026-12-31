// The screen between the seats of the car: the streets round it as they are, drawn like the map in the embroidery frame. The
// car stays where it is and the town turns and passes below it. Drawn only while one looks from the driver's seat.
#pragma once
#include <string>
#include <unordered_map>
#include <vector>

#include "look.h"
#include "stories.h"

namespace vv {

class Gps {
public:
    static constexpr int W = 704, H = 400;  // dots; as wide for its height as the screen in cabin.cpp
    // `street`: the name of the one that the car is in. `night`: 0 by day, 1 at night.
    void draw(Ui& u, const Text& f, const World& w, const Stories& s, vec2 at, float yaw, const std::string& street, float night);

private:
    std::unordered_map<size_t, std::vector<vec2>> houses;  // of the ones close by, cut into triangles
};

}  // namespace vv
