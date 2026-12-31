// What one hears in the town: a breeze and now and then a gust, leaves, birds, crickets on summer nights, running
// water, a main road not far away and the cars that pass. Nothing is a recording. Everything is made from noise and a
// few tones when somebody turns it on, and given back when it is turned off; until then it costs neither time nor
// memory.
#pragma once
#include <memory>
#include <vector>

#include "core.h"

namespace vv {

class World;
class Traffic;
struct Env;

class Sound {
public:
    Sound();
    ~Sound();
    bool on() const { return bool(player); }
    bool turn(bool on);  // false when there is nothing here to play it with
    // With every picture. `at` in metres of the map, `high` above the ground, `yaw` where one looks. `inside` a car one
    // hears neither wind nor birds, and the streets only through the glass.
    void listen(const World& w, const Traffic& cars, const Env& e, vec2 at, float high, float yaw, bool inside, float dt);
    void hush(bool quiet);  // the window is not to be seen

    // What it is made of, 32000 numbers a second from -1 to 1. A loop goes on from its end to its beginning.
    enum Loop { WIND, LEAVES, WATER, ROAD, PASSING, CRICKETS, LOOPS };
    enum Call { SPARROW, CHIRP, TIT, BLACKBIRD, ROBIN, DOVE, SWALLOW, OWL, CALLS };
    static constexpr int RATE = 32000;
    static std::vector<float> loop(Loop k);
    static std::vector<float> call(Call k, int which);  // the same bird sings more than one song

    struct Player;  // who plays it: the page, or Windows

private:
    struct Place {
        vec2 p;
        float strong;
    };
    std::unique_ptr<Player> player;
    std::vector<Place> water;    // fountains and bends of the brooks
    std::vector<uint8_t> green;  // how many trees stand in a square of 32 m
    float gust = 0, gustAt = 9, gustLong = 8, since = 0, bird = 2, told = 0;
    float loud[LOOPS][2] = {};
    uint32_t dice = 77;
    float roll();
    void survey(const World& w);
    float trees(vec2 p) const;  // 0 in the open, 1 in a wood
};

}  // namespace vv
