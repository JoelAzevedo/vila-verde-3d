// The needlework of the first screens. Every stitch of it is in data/start.txt, designed by tools/make_start.py; here
// it is laid as a thread, for a window of any size. The page of the browser version does the same by itself
// (web/index.html).
#pragma once
#include "core.h"

namespace vv {

struct Picture {  // four bytes a dot
    int w = 0, h = 0;
    std::vector<uint8_t> px;
    void size(int W, int H) {
        w = W, h = H;
        px.assign(size_t(W) * size_t(H) * 4, 0);
    }
    uint8_t* at(int x, int y) { return &px[(size_t(y) * size_t(w) + size_t(x)) * 4]; }
    const uint8_t* at(int x, int y) const { return &px[(size_t(y) * size_t(w) + size_t(x)) * 4]; }
};
struct Patch {  // a part of a picture; x1 and y1 are the first ones outside
    int x0 = 1 << 30, y0 = 1 << 30, x1 = 0, y1 = 0;
    void add(int a, int b, int c, int d) {
        x0 = std::min(x0, a), y0 = std::min(y0, b), x1 = std::max(x1, c), y1 = std::max(y1, d);
    }
    bool any() const { return x0 < x1 && y0 < y1; }
};

struct Sewing {
    // The large handkerchief without its map; the map, in the order of sewing; one for each language; the sheet for the
    // facts, in a window that lies and in one that stands; the two halves of the name; what the sheet says at its top.
    enum Name { LARGE, TOWN, PORTUGUESE, ENGLISH, FACTS, TALL_FACTS, VILA_VERDE, RENDER, CARREGAR, LOADING, PIECES };
    struct Kind {
        float w = 1;             // width of the thread
        float c[3] = {0, 0, 0};  // its colour, as light
        int yarn = 0;            // 0 floss, 1 twisted, 2 crochet yarn
    };
    struct Piece {
        int w = 0, h = 0;
        std::vector<int16_t> x, y, u, v;  // where a stitch begins, from the middle, and its way, in sixths of a unit
        std::vector<uint8_t> kind;
        int count() const { return int(x.size()); }
    };
    struct Line {
        bool main = false;
        std::vector<vec2> p;
    };
    std::vector<Kind> kinds;
    std::vector<Piece> pieces;
    std::vector<Line> pencil;  // the streets before they are sewn
    std::vector<vec2> path;    // places of the needle on its way through the map

    bool read();
    // Stitches `from` to `to` of a piece, q dots to a unit, with its middle in the middle of the picture. Tells where.
    Patch lay(Picture& p, int piece, int from, int to, float q) const;
    void trace(Picture& p, float q) const;  // the streets in pencil
};

// Linen: threads over and under, `pitch` dots wide, each a little thicker here and thinner there
struct Linen {
    float c[3];   // 0 to 255
    float deep;   // how dark it is between the threads
    float swell;  // how far along a thread it changes, in dots
    bool folded;  // with the lines where it was
};
void weave(Picture& p, int x, int y, int w, int h, float pitch, const Linen& kind, uint64_t seed);

}  // namespace vv
