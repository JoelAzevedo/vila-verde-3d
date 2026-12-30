// The people in the streets: their shapes and how they move, read from data/people.bin. tools/make_people.py makes that
// file and their pictures out of the Microsoft Rocketbox Avatar Library (see LICENSE-DATA.md).
#pragma once
#include "core.h"

namespace vv {

constexpr int FIGURES = LIGHT ? 12 : 24;  // tools/light_data.py picks those of the light editions
enum Bone {                               // each is carried by one before it
    B_PELVIS,
    B_SPINE,
    B_SPINE1,
    B_SPINE2,
    B_NECK,
    B_HEAD,
    B_COLLAR_L,
    B_ARM_L,
    B_FORE_L,
    B_HAND_L,
    B_COLLAR_R,
    B_ARM_R,
    B_FORE_R,
    B_HAND_R,
    B_THIGH_L,
    B_CALF_L,
    B_FOOT_L,
    B_TOE_L,
    B_THIGH_R,
    B_CALF_R,
    B_FOOT_R,
    B_TOE_R,
    RECORDED,  // the recordings know these; the rest hangs on the head
    B_JAW = RECORDED,
    B_LIDS,
    B_EYE_L,
    B_EYE_R,
    BONES
};
enum Move { WALKING, STANDING, TALKING, LISTENING, SITTING, PHONING, MOVES };
// What a corner of a figure belongs to; tools/make_people.py says what their second picture means on each.
enum Part { PART_PLAIN, PART_TOP, PART_BOTTOM, PART_HEAD, PART_STRANDS, PART_EYE, PART_GLASS, PART_MOUTH };

struct quat {
    float x = 0, y = 0, z = 0, w = 1;
    quat operator*(const quat& o) const {
        return {w * o.x + x * o.w + y * o.z - z * o.y, w * o.y - x * o.z + y * o.w + z * o.x,
                w * o.z + x * o.y - y * o.x + z * o.w, w * o.w - x * o.x - y * o.y - z * o.z};
    }
    quat back() const { return {-x, -y, -z, w}; }
    vec3 operator*(vec3 v) const {
        const vec3 u(x, y, z), t = cross(u, v) * 2.f;
        return v + t * w + cross(u, t);
    }
};
quat turnAbout(vec3 axis, float angle);  // the axis has length 1
quat turnFrom(vec3 a, vec3 b);           // the shortest turn that takes one direction to the other
quat turnTo(vec3 x, vec3 y);             // the one that takes the first two axes to these directions

struct SkinVertex {  // 24 bytes
    int16_t p[3];    // 32767 stands for 2 m
    uint8_t part, none;
    int8_t n[3], none2;
    uint16_t uv[2];
    uint8_t bone[4], weight[4];
};
struct Figure {
    int who = 0;  // its number among all of them, see tools/make_people.py
    bool woman = false, child = false;
    float height = 1.8f, leg = .8f, ground = 0;  // metres; the last: from the ground of the recordings to its soles
    float mean[3] = {};                          // how bright top, bottom and hair are; 0: they keep their colour
    vec3 pivot[BONES];
    quat rest[RECORDED];
    vec3 along[RECORDED];          // from the bone that carries this one, as that one sees it
    std::vector<SkinVertex> v[3];  // from close by, from some distance, from far away
    std::vector<uint16_t> i[3];
    uint32_t solid[3] = {};  // corners of the triangles without gaps, which come first
};
struct Clip {  // somebody's movement, recorded
    bool woman = false;
    int move = 0, pictures = 0;
    float seconds = 1, way = 0, leg = .8f;  // of one round; metres that it leads to; and how long the legs were
    std::vector<int16_t> hips, turns;       // 3 and 4 x RECORDED for every picture
};

// What a body does. The recordings go round: 0 to 1 is once through.
struct Pose {
    struct Layer {
        int clip = 0;
        float at = 0;
    };
    Layer now, next, arms;       // what the whole body does, what it goes over to, and what all above the hips does
    float over = 0, busy = 0;    // how far it has gone over; how much of the third there is
    float look = 0, nod = 0;     // the head to its left and down, radians
    float stoop = 0;             // an old back, radians
    float ahead = 0, side = 0;   // how steeply the ground rises ahead and to the left
    float seat = 0;              // height of the seat above the ground, 0 on foot
    float speech = 0, lids = 0;  // how far the mouth is open and the eyes are closed
    bool drives = false;         // hands at a steering wheel
    bool own = false;            // the visitor, whose arms come from hands.h
    vec3 wheel;                  // its middle, seen from the hips
    float rim = .185f;           // its radius
    float steers = 0;            // how far it is turned to the left, radians
};

struct People {
    std::vector<Figure> figures;
    std::vector<Clip> clips;
    bool load(std::string& err);
    const std::vector<int>& of(bool woman, Move m) const { return kinds[woman][m]; }  // recordings of that kind
    // For every bone a 3 x 4 matrix, row by row, that moves the skin of the resting figure.
    void pose(const Figure& f, const Pose& p, float* to) const;

private:
    std::vector<int> kinds[2][MOVES];
};

// What makes one person differ from another with the same figure, all from one number.
struct Looks {
    float size = 1, wide = 1;
    uint8_t dye[4][4] =
        {};  // top, bottom, hair: square roots of a colour and how much of it; skin: a factor of up to 2
};
Looks looksOf(const Figure& f, float seed);
float ageOf(const Figure& f, float seed);  // 0 for most, up to 1 for the oldest

struct Shown {                // somebody in the streets
    vec3 p;                   // the feet, or below the seat
    float yaw = 0, seed = 0;  // 0 looks south, turning to the east
    Was was;
    Pose pose;
    bool eyes = false;  // the visitor looks out of these: the head is left out
};

}  // namespace vv
