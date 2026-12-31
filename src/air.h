// Daylight from physics: sunlight scattered by air (Rayleigh), haze (Mie) and filtered by ozone, with light that is
// scattered more than once. Lengths in kilometres. Constants after Hillaire, "A Scalable and Production Ready Sky and
// Atmosphere Rendering Technique" (2020).
#pragma once
#include "sun.h"

namespace vv {

class Air {
public:
    static constexpr int W = 96, H = 80;  // sky table: angle from the sun's bearing, height over the horizon
    std::vector<float> sky;               // W x H x RGBA, radiance
    vec3 sun;                             // sunlight at ground level, divided by pi
    vec3 skyE;                            // light of the open sky on level ground, divided by pi
    vec3 sh[9];    // the same for any orientation, as spherical harmonics (see skyLight in shaders.h)
    vec3 mean;     // average colour of the sky
    vec3 horizon;  // colour of the sky low over the horizon
    float exposure = 1;

    void init();  // tables that do not depend on the sun
    // Everything above for a sun direction. `clouds` 0..1 mixes in the light of a partly covered sky.
    void update(vec3 sunDir, float clouds, float night);
    // The same for a sun that has gone on a little, some rows of the table with each picture. All of the above stays as
    // it is until the last of them is done: then this is true.
    bool step(vec3 sunDir, float clouds, float night, int rows);
    bool busy() const { return made > 0; }
    vec3 from;  // the sun and the clouds that the table is for
    float under = -1;
    vec3 look(vec3 dir, vec3 sunDir) const;  // sky colour in a direction, from the table

private:
    static constexpr int TW = 128, TH = 32, MW = 32;
    std::vector<vec3> through, many;  // transmittance towards the sun; light scattered more than once
    vec3 transmittance(float h, float mu) const;
    vec3 multiple(float h, float mu) const;
    vec3 march(float h, vec3 dir, vec3 sunDir, int steps, bool single, vec3* fms) const;
    void rows(std::vector<float>& to, vec3 sunDir, float night, int begin, int end) const;
    void gather(vec3 sunDir, float clouds, float night);  // the light, from the finished table
    std::vector<float> next;  // the table that is being made, and how many of its rows there are
    int made = 0;
    vec3 nextSun;
    float nextClouds = 0, nextNight = 0;
};

}  // namespace vv
