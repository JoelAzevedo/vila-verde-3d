// What one sees through the window of a shop: the room behind the glass and what stands in it. Everything is told in
// the frame of the front: along it from its left end, up, and towards the street, so that the room has negative depths.
#pragma once
#include "mesh.h"

namespace vv {

struct Room {
    Mesh& m;
    vec3 o, d, n;                          // where all three are 0; the way along the front; the way to the street
    float u0 = 0, u1 = 3, z0 = 0, z1 = 3;  // its sides, floor and ceiling
    float glass = -.1f, back = -4;         // where its window is, and its rear wall
    uint32_t seed = 0;
    Color wall{212, 207, 196}, floor{150, 132, 108}, ceiling{230, 227, 220};
    float light = 1;  // of its lamps: 1 as in most shops by day, 4 where a window is lit like a stage
    // At the corner of a house two fronts look into one room: each leaves out the wall between them, one also the
    // floor.
    bool left = true, right = true, level = true;

    vec3 P(float u, float z, float out) const { return o + d * u + vec3(0, z, 0) + n * out; }
    // A colour, and with it how much of the daylight gets there.
    Color lit(Color c, float out, float share = 1) const;
    float dice(int a, int b = 0) const;  // the same number for the same shop, always
};
void bare(const Room& r);  // floor, ceiling and three walls
// Everything that belongs to a trade: "clothes", "bridal", "children", "restaurant", "cafe", "bank", "optician",
// "pharmacy", "butcher", "hair", "office", "books", "photo", "goods", "furniture", "jewels", "flowers", "appliances".
// Others leave the room empty.
void furnish(const Room& r, const std::string& trade);
float usualLight(const std::string& trade);  // how many lamps such a shop burns by day
Color usualWall(const std::string& trade);

// Single things; u and out tell where they stand, z what they stand on.
void gown(const Room& r, float u, float out, float z, float h, Color c, float train = 0);
void suit(const Room& r, float u, float out, float z, float h, Color cloth, Color shirt, float turn = 0);
void frock(const Room& r, float u, float out, float z, float h, Color top,
           Color skirt);  // a dress for every day, or a child's
void table(const Room& r, float u, float out, float z, Color top, bool round, bool laid);
void chair(const Room& r, float u, float out, float z, float turn, Color c);
void pendant(const Room& r, float u, float out, float z, Color c, float big = .17f);
void shelves(const Room& r, float u0, float u1, float z0, float z1, float out, const std::string& what, Color c);
void counter(const Room& r, float u0, float u1, float out0, float out1, float h, Color c, Color top);
void picture(const Room& r, float u0, float u1, float z0, float z1, float out, Color frame, int what);
void drape(const Room& r, float u0, float u1, float z0, float z1, float out, Color c, float tied = 0);
void greenery(const Room& r, float u, float out, float z, float h, Color pot);
void cask(const Room& r, float u, float out, float z, float big,
          Color c);  // a barrel on its side, its end to the street
// A poster of nobody's: a ground, a shape, and rows of dashes where the words would be; `tag` is the colour of a price
// on it.
void bill(const Room& r, float u0, float u1, float z0, float z1, float out, Color ground, Color ink, Color tag,
          int look);
void balls(const Room& r, float u0, float u1, float out, float z, float big, int rows, Color c);  // a heap of them

}  // namespace vv
