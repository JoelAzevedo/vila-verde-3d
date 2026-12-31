// Simpler shapes for what is only a few points wide in the picture.
#include "mesh.h"
namespace vv {
namespace {
// Numbers by a key, for a while: a list that is at most half full, looked through from the place that the key points
// to.
class Numbers {
public:
    explicit Numbers(size_t most) {
        size_t n = 16;
        while (n < most * 2) n *= 2;
        key.assign(n, NONE);
        value.resize(n);
    }
    // The number of this key; `next` for a new one, and then `fresh` is true.
    uint32_t at(uint64_t k, uint32_t next, bool& fresh) {
        size_t i = size_t(mix64(k)) & (key.size() - 1);
        while (key[i] != NONE && key[i] != k) i = (i + 1) & (key.size() - 1);
        fresh = key[i] == NONE;
        if (fresh) key[i] = k, value[i] = next;
        return value[i];
    }

private:
    static constexpr uint64_t NONE = ~0ull;
    std::vector<uint64_t> key;
    std::vector<uint32_t> value;
};
}  // namespace

void thickFirst(Mesh& m, std::vector<Slice>& in, size_t from, size_t to) {
    to = std::min(to, in.size());
    if (from >= to) return;
    const uint32_t start = in[from].first / 3;  // the slices lie one behind the other
    size_t n = 0;
    for (size_t k = from; k < to; k++) n += in[k].count / 3;
    if (!n) return;
    // corners at the same place, to the millimetre, whoever has made them
    constexpr uint32_t NONE = ~0u;
    std::vector<uint32_t> spot(m.v.size(), NONE);
    {
        Numbers number(std::min(n * 3, m.v.size()));
        uint32_t next = 0;
        auto part = [&](float x) { return uint64_t(int64_t(std::lround(double(x) * 512)) + (1 << 20)) & 0x1fffff; };
        for (size_t k = size_t(start) * 3; k < (start + n) * 3; k++) {
            uint32_t& s = spot[m.i[k]];
            if (s != NONE) continue;
            const vec3 p = m.v[m.i[k]].p;
            bool fresh;
            s = number.at(part(p.x) | part(p.y) << 21 | part(p.z) << 42, next, fresh);
            next += fresh;
        }
    }
    struct Face {
        vec3 n;
        float area, round, longest;  // twice the area; the way round it, without the sides it shares with others
        uint32_t of;                 // the surface: another face, or itself
    };
    std::vector<Face> face(n);
    auto surface = [&](uint32_t f) {
        while (face[f].of != f) f = face[f].of = face[face[f].of].of;
        return f;
    };
    Numbers sides(n * 3);
    for (uint32_t t = 0; t < n; t++) {
        const uint32_t* c = &m.i[size_t(start + t) * 3];
        const vec3 a = m.v[c[0]].p, b = m.v[c[1]].p, d = m.v[c[2]].p, up = cross(b - a, d - a);
        Face& f = face[t];
        f.of = t;
        f.area = length(up);
        f.n = up / std::max(f.area, 1e-12f);
        f.round = f.longest = 0;
        for (int k = 0; k < 3; k++) {
            const uint32_t p = spot[c[k]], q = spot[c[(k + 1) % 3]];
            const float l = length(m.v[c[k]].p - m.v[c[(k + 1) % 3]].p);
            f.longest = std::max(f.longest, l);
            f.round += l;
            if (p == q) continue;
            bool fresh;
            const uint32_t other = sides.at(uint64_t(std::min(p, q)) << 32 | std::max(p, q), t, fresh);
            if (fresh || std::fabs(dot(face[other].n, f.n)) < .95f) continue;
            f.round -= l, face[other].round -= l;
            face[surface(t)].of = surface(other);
        }
    }
    std::vector<vec2> sum(n);  // area and way round of each surface
    for (uint32_t t = 0; t < n; t++) sum[surface(t)] += vec2(face[t].area, face[t].round);
    std::vector<uint32_t> of[THICK];
    for (size_t s = from; s < to; s++) {
        Slice& p = in[s];
        for (auto& o : of) o.clear();
        for (uint32_t t = p.first / 3 - start; t < (p.first + p.count) / 3 - start; t++) {
            const vec2 all = sum[surface(t)];
            const float wide =
                std::max(face[t].area / std::max(face[t].longest, 1e-6f), all.x / std::max(all.y, 1e-3f));
            size_t k = 0;
            while (wide < THICKS[k]) k++;
            const uint32_t* c = &m.i[size_t(start + t) * 3];
            of[k].insert(of[k].end(), {c[0], c[1], c[2]});
        }
        uint32_t at = 0;
        for (size_t k = 0; k < THICK; k++) {
            std::copy(of[k].begin(), of[k].end(), m.i.begin() + p.first + at);
            p.upTo[k] = at += uint32_t(of[k].size());
        }
    }
}

Afar::Afar(const Mesh& mesh, float cell) : m(mesh), spot(mesh.v.size()) {
    Numbers number(m.v.size());
    std::vector<uint32_t> n;
    auto part = [&](float x) { return uint64_t(int64_t(std::floor(x / cell)) + (1 << 20)) & 0x1fffff; };
    for (size_t k = 0; k < m.v.size(); k++) {
        const vec3 p = m.v[k].p;
        bool fresh;
        const uint32_t s = spot[k] =
            number.at(part(p.x) | part(p.y) << 21 | part(p.z) << 42, uint32_t(middle.size()), fresh);
        if (fresh) middle.push_back({0, 0, 0}), n.push_back(0);
        middle[s] += p;
        n[s]++;
    }
    for (size_t s = 0; s < n.size(); s++) middle[s] = middle[s] / float(n[s]);
}
// Corners that are as good as the same from afar: in one place, of one material, and nearly the same otherwise.
static uint64_t likeness(const Vertex& v, uint32_t spot) {
    const auto bits = [](float x) { return uint64_t(uint16_t(int(std::floor(x * 2 + .5f)))); };
    const uint64_t a = uint64_t(spot) | uint64_t(v.mat) << 32 | uint64_t(uint8_t(v.nx + 128) >> 4) << 40 |
                       uint64_t(uint8_t(v.ny + 128) >> 4) << 44 | uint64_t(uint8_t(v.nz + 128) >> 4) << 48,
                   b = uint64_t(v.c.r >> 4) | uint64_t(v.c.g >> 4) << 4 | uint64_t(v.c.b >> 4) << 8 |
                       uint64_t(v.c.a) << 12 | bits(v.u) << 20 | bits(v.v) << 36;
    return mix64(a) ^ mix64(b + 0x9e3779b97f4a7c15ull) * 3;
}
uint32_t Afar::add(size_t first, size_t count, Mesh& out) {
    const uint32_t from = uint32_t(out.i.size()), start = uint32_t(out.v.size());
    corner.resize(m.v.size(), {0, 0});
    round++;
    Numbers laid(count / 3), same(count);  // triangles that lie on top of one another count once
    for (size_t k = first; k + 2 < first + count; k += 3) {
        uint32_t a[3] = {spot[m.i[k]], spot[m.i[k + 1]], spot[m.i[k + 2]]};
        if (a[0] == a[1] || a[1] == a[2] || a[0] == a[2]) continue;
        std::sort(a, a + 3);
        bool fresh;
        laid.at(uint64_t(a[0]) | uint64_t(a[1]) << 21 | uint64_t(a[2]) << 42, 0, fresh);
        if (!fresh) continue;
        for (size_t j = 0; j < 3; j++) {
            const uint32_t old = m.i[k + j];
            auto& [when, at] = corner[old];
            if (when != round) {
                when = round;
                const Vertex& v = m.v[old];
                // windows, doors, leaves and the like have their pattern laid out from corner to corner
                const bool own = v.mat > M_PLAIN && v.mat != M_STEEL && v.mat != M_TRIM;
                fresh = true;
                at = uint32_t(out.v.size()) - start;
                if (!own) at = same.at(likeness(v, spot[old]), at, fresh);
                if (fresh) out.v.push_back(v), out.v.back().p = middle[spot[old]];
            }
            out.i.push_back(start + at);
        }
    }
    return uint32_t(out.i.size()) - from;
}
}  // namespace vv
