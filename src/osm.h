// Reader for plain OpenStreetMap XML (.osm), the format openstreetmap.org exports.
#pragma once
#include "core.h"

namespace vv {

struct Tags {
    std::vector<std::pair<std::string, std::string>> kv;
    const std::string& get(const char* k) const {
        static const std::string none;
        for (auto& t : kv)
            if (t.first == k) return t.second;
        return none;
    }
    bool has(const char* k) const {
        for (auto& t : kv)
            if (t.first == k) return true;
        return false;
    }
    bool is(const char* k, const char* v) const { return get(k) == v; }
    float num(const char* k, float def) const;  // leading number of a value such as "7.5 m"
};
struct OsmNode {
    double lat = 0, lon = 0;
    vec2 p;
    Tags tags;
};
struct OsmWay {
    int64_t id = 0;
    std::vector<int64_t> refs;
    Tags tags;
    bool closed() const { return refs.size() > 3 && refs.front() == refs.back(); }
};
struct OsmMember {
    bool way = false;
    int64_t ref = 0;
    std::string role;
};
struct OsmRelation {
    int64_t id = 0;
    std::vector<OsmMember> members;
    Tags tags;
};

struct OsmData {
    struct Place {  // that has a name in data/names.txt and none on the map
        vec2 p;
        std::string name, trade;  // what kind of shop it is, see trades.h; empty for other places
        std::string also;         // words by which the search finds it as well
    };
    std::unordered_map<int64_t, OsmNode> nodes;
    std::vector<OsmWay> ways;
    std::vector<OsmRelation> relations;
    std::vector<Place> places;
    struct Door {  // where somebody who looks for a place arrives, and what he then looks at
        std::string name;
        vec2 p, look;
    };
    std::vector<Door> doors;
    std::unordered_map<int64_t, size_t> wayIndex;
    bool parse(const std::string& xml);
    void rename(const std::string& list);  // data/names.txt: names that the map has wrong, old or not at all
    // data/photo.txt: where the aerial photo shows corners of streets and houses, how wide a street is, what a roof is like
    void correct(const std::string& list);
    std::unordered_set<int64_t> measured;  // the streets of that list
    std::unordered_set<int64_t> bare;      // points of the map where no crossing is painted
    float surveyed = 0;                    // so far from the library every crossing and every line is as the photo shows it
    struct Line {
        float width;
        std::vector<vec2> p;
    };
    std::vector<Line> lines;                      // white lines of the streets, dash by dash
    std::vector<std::pair<vec2, vec2>> unseen;    // rectangles that the photo does not reach
    bool seen(vec2 p) const {                     // whether the ground there was compared with the photo
        for (auto& [lo, hi] : unseen)
            if (p.x > lo.x && p.x < hi.x && p.y > lo.y && p.y < hi.y) return false;
        return std::max(std::fabs(p.x), std::fabs(p.y)) < surveyed;
    }
};

// Local tangent-plane projection on the WGS84 ellipsoid. At the edge of the model, 2.75 km from the library, it is
// within 20 cm of the true distance on the ground.
struct Projection {
    double lat0 = 41.64925280, lon0 = -8.43605065;  // library footprint centroid (OSM way 347382497)
    double kx = 1, ky = 1;                          // metres per degree of longitude and latitude
    Projection();
    vec2 toMap(double lat, double lon) const { return {float((lon - lon0) * kx), float((lat - lat0) * ky)}; }
    void toGeo(vec2 p, double& lat, double& lon) const {
        lat = lat0 + p.y / ky;
        lon = lon0 + p.x / kx;
    }
};
double geodesicMetres(double lat1, double lon1, double lat2, double lon2);  // Vincenty inverse, for the scale check

}  // namespace vv
