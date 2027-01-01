// What data/traced.geojson says about a thing with a model of its own, and two faces that many of these models need.
#pragma once
#include "carve.h"
#include "facade.h"
#include "front.h"

namespace vv {

struct Notes {  // what the data say about a thing, or what is usual
    const GeoFeature* f;
    float num(const char* key, float usual) const { return f ? f->num(key, usual) : usual; }
    bool on(const char* key, bool usual) const { return num(key, usual ? 1.f : 0.f) > .5f; }
    std::string str(const char* key, const char* usual) const {
        return f && !f->get(key).empty() ? f->get(key) : std::string(usual);
    }
    Color tint(const char* key, Color usual) const {
        if (f) isColour(f->get(key), usual);
        return usual;
    }
    std::vector<float> list(const char* key) const {
        std::vector<float> r;
        if (f)
            for (auto& w : words(f->get(key), ' ')) r.push_back(float(std::atof(w.c_str())));
        return r;
    }
    std::vector<vec2> places(const char* key) const {  // "x,y;x,y"
        std::vector<vec2> r;
        if (f)
            for (auto& w : words(f->get(key), ';'))
                if (const size_t c = w.find(','); c != std::string::npos)
                    r.push_back({float(std::atof(w.c_str())), float(std::atof(w.c_str() + c + 1))});
        return r;
    }
};

inline void facing(const Site& s, vec3 a, vec3 b, vec3 c, vec3 d, vec3 N, Mat mt, Color col,
                   vec2 size) {  // seen from where N points
    if (dot(cross(b - a, d - a), N) < 0) std::swap(b, d);
    s.m.quad(a, b, c, d, N, mt, col, {0, 0}, size);
}
inline void lid(const Site& s, const Ring& o, float z, bool up, Mat mat,
                Color c) {  // level, over an outline of any shape
    Ring v;
    std::vector<uint32_t> idx;
    triangulate(Poly{o, {}}, v, idx);
    const uint32_t k = uint32_t(s.m.v.size());
    const vec3 N(0, up ? 1.f : -1.f, 0);
    for (vec2 p : v) s.m.vert(s.P(p.x, p.y, z), N, mat, p.y, p.x, c);
    for (size_t j = 0; j + 2 < idx.size(); j += 3) {
        const vec2 a = v[idx[j]], b = v[idx[j + 1]], e = v[idx[j + 2]];
        const bool left = cross(b - a, e - a) > 0;  // seen from above against the clock
        s.m.tri(k + idx[j], k + idx[left == up ? j + 1 : j + 2], k + idx[left == up ? j + 2 : j + 1]);
    }
}

}  // namespace vv
