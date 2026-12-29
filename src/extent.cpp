// Where the model ends, and how high the ground lies: a laser survey from the air, and satellites beyond it.
#include <sstream>
#include <unordered_map>

#include "world.h"

namespace vv {

bool World::meets(const Ring& r) {
    for (size_t i = 0; i < r.size(); i++)
        if (distToSegment({0, 0}, r[i], r[(i + 1) % r.size()]) < MODEL_RADIUS) return true;
    return r.size() > 2 && inside(r, {0, 0});
}

// data/ground.bin; tools/make_ground.py makes it and says how it is laid out.
static constexpr float NOTHING = -1e9f;
bool World::readScans(const std::string& data) {
    const size_t head = data.find("\n\n");
    if (head == std::string::npos || data.compare(0, 9, "ground 1 ") != 0) return false;
    std::istringstream list(data.substr(0, head));
    std::string row;
    std::getline(list, row);
    size_t at = head + 2;
    while (std::getline(list, row)) {
        Scan s;
        float reach = 0, hole = 0, unit = 0;
        if (std::sscanf(row.c_str(), "%f %f %f %f", &s.cell, &reach, &hole, &unit) != 4 || s.cell <= 0) return false;
        s.half = int(reach / s.cell);
        const int n = 2 * s.half + 1;
        s.z.assign(size_t(n) * size_t(n), NOTHING);
        std::vector<int> z(s.z.size(), INT32_MIN);
        std::vector<size_t> known;
        for (int j = -s.half; j <= s.half; j++)
            for (int i = -s.half; i <= s.half; i++)
                if (const double d = std::hypot(double(i) * double(s.cell), double(j) * double(s.cell));
                    d <= double(reach) && d >= double(hole))
                    known.push_back(size_t(j + s.half) * size_t(n) + size_t(i + s.half));
        if (at + 2 * known.size() > data.size()) return false;
        for (size_t k = 0; k < known.size(); k++) {
            const size_t q = known[k];
            const int d = uint8_t(data[at + k]) | uint8_t(data[at + known.size() + k]) << 8,
                      left = q % size_t(n) ? z[q - 1] : INT32_MIN,
                      below = q >= size_t(n) ? z[q - size_t(n)] : INT32_MIN,
                      corner = q >= size_t(n) && q % size_t(n) ? z[q - size_t(n) - 1] : INT32_MIN;
            const bool l = left != INT32_MIN, b = below != INT32_MIN;
            z[q] = (l && b && corner != INT32_MIN ? left + below - corner
                    : l                           ? left
                    : b                           ? below
                                                  : 0) +
                   (d & 1 ? -(d + 1) / 2 : d / 2);
            s.z[q] = float(z[q]) * unit / 100;
        }
        at += 2 * known.size();
        scans.push_back(std::move(s));
    }
    return !scans.empty();
}
// A smooth curve through the points round a place (Catmull-Rom), or NOTHING where one of them is not known.
float World::Scan::at(vec2 p) const {
    const float x = p.x / cell + float(half), y = p.y / cell + float(half);
    const int i = int(std::floor(x)), j = int(std::floor(y)), n = 2 * half + 1;
    if (i < 1 || j < 1 || i + 2 >= n || j + 2 >= n) return NOTHING;
    auto weights = [](float t, float* w) {
        w[0] = t * (t * (2 - t) - 1) / 2, w[1] = (t * t * (3 * t - 5) + 2) / 2;
        w[2] = t * (t * (4 - 3 * t) + 1) / 2, w[3] = t * t * (t - 1) / 2;
    };
    float wx[4], wy[4], s = 0;
    weights(x - float(i), wx), weights(y - float(j), wy);
    for (int b = 0; b < 4; b++)
        for (int a = 0; a < 4; a++) {
            const float v = z[size_t(j + b - 1) * size_t(n) + size_t(i + a - 1)];
            if (v == NOTHING) return NOTHING;
            s += wx[a] * wy[b] * v;
        }
    return s;
}

float World::land(vec2 p) const { return length(p) < MODEL_RADIUS - 5 ? ter.at(p) : bare(p); }
// Heights from the laser survey as far as it goes. What the satellites saw behind it, with trees and roofs, is some
// metres off; all round the edge it is brought to the height of the survey, and less and less so farther out.
float World::bare(vec2 p) const {
    for (const Scan& s : scans)
        if (const float z = s.at(p); z != NOTHING) return z;
    const float r = length(p);
    if (rim.empty() || r < 1) return seenFromSpace(p);
    const float a = (std::atan2(p.y, p.x) / (2 * PI) + 1) * float(rim.size()), f = std::floor(a);
    const size_t i = size_t(f) % rim.size();
    const float miss = lerp(rim[i], rim[(i + 1) % rim.size()], a - f), out = (r - edge) / 700;
    return seenFromSpace(p) + miss * std::exp(-out * out);
}
float World::seenFromSpace(vec2 p) const {
    double lat, lon;
    proj.toGeo(p, lat, lon);
    for (const Dem& d : relief)
        if (d.holds(lat, lon)) return d.sample(lat, lon);
    return relief.back().sample(lat, lon);
}
void World::readRelief() {
    const Scan& last = scans.back();
    edge = last.cell * float(last.half - 3);
    std::vector<float> miss(720);
    for (size_t k = 0; k < miss.size(); k++) {
        const float a = 2 * PI * float(k) / float(miss.size());
        const vec2 p = vec2(std::cos(a), std::sin(a)) * edge;
        miss[k] = last.at(p) - seenFromSpace(p);
    }
    for (int k = 0; k < 4; k++) {  // over a few houses and trees
        const std::vector<float> was = miss;
        for (size_t i = 0, n = was.size(); i < n; i++)
            miss[i] = (was[(i + n - 1) % n] + 2 * was[i] + was[(i + 1) % n]) / 4;
    }
    rim = miss;
    constexpr int N = Terrain::N;
    ter.h.assign(size_t(N) * N, 0);
    parallel(N, [&](int j) {
        for (int i = 0; i < N; i++) ter.H(i, j) = bare(ter.pos(i, j));
    });
}

// Points that surveyors measured for the map of the council, about twelve metres apart in the middle of the town. They
// check the ground (--check) and are shown when one asks what is real.
void World::readSurvey() {
    measured.clear();
    std::istringstream text(surveyed);
    for (std::string row; std::getline(text, row);) {
        double lon, lat, h;
        int scale;
        if (std::sscanf(row.c_str(), "%lf,%lf,%lf,%d", &lon, &lat, &h, &scale) == 4)
            measured.push_back({proj.toMap(lat, lon), float(h)});
    }
}

}  // namespace vv
