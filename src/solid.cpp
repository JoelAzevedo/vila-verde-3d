#include "solid.h"

#include "models.h"

#include <utility>

namespace vv {

// Whatever rises less than the first over the floor can be stepped on, under the second one ducks through.
constexpr float LOW = .4f, HIGH = 1.78f, STEP = .37f;
constexpr float BED = .12f;     // but nobody walks over plants
constexpr float LOWISH = 1.1f;  // of benches and the like: what one may stand on

int Solid::cell(float v) { return int(std::floor((v - CH0) / CELL)); }
vec2 Solid::middle(int i, int j) { return vec2(float(i) + .5f, float(j) + .5f) * CELL + vec2(CH0, CH0); }

const Solid::Ward* Solid::ward(int i, int j) const {
    const size_t k = size_t(j / N) * NCH + size_t(i / N);
    if (!wards[k]) prepare(middle(i, j), 0);
    return wards[k].get();
}
bool Solid::at(vec2 p) const {
    const int i = cell(p.x), j = cell(p.y);
    if (i < 0 || j < 0 || i >= SIDE || j >= SIDE) return true;
    const size_t k = size_t(j % N) * N + size_t(i % N);
    return ward(i, j)->bits[k / 64] >> (k % 64) & 1;
}
float Solid::roof(vec2 p) const {
    const int i = cell(p.x), j = cell(p.y);
    if (wards.empty() || i < 0 || j < 0 || i >= SIDE || j >= SIDE) return -1e9f;
    const auto& w = wards[size_t(j / N) * NCH + size_t(i / N)];
    if (w) return w->tops.empty() ? -1e9f : w->tops[size_t(j % N / 5) * ROOF + size_t(i % N / 5)];
    // nobody has been near yet, and whoever flies over is in a hurry: the plain shape of a roof does
    const Building* b = world->buildingAt(p, 0);
    return b ? b->eave() + (b->roof == RK::Flat ? 1.2f : std::min(7.f, b->rad * b->pitch)) : -1e9f;
}
float Solid::stair(vec2 p) const {
    const int i = cell(p.x), j = cell(p.y);
    if (wards.empty() || i < 0 || j < 0 || i >= SIDE || j >= SIDE) return -1e9f;
    const auto& w = wards[size_t(j / N) * NCH + size_t(i / N)];
    if (!w || w->stairs.empty() || !w->blocks[size_t(j % N / 20) * (N / 20) + size_t(i % N / 20)]) return -1e9f;
    const uint32_t k = uint32_t(j) * uint32_t(SIDE) + uint32_t(i);
    const auto t =
        std::lower_bound(w->stairs.begin(), w->stairs.end(), k, [](const Tread& a, uint32_t b) { return a.k < b; });
    return t != w->stairs.end() && t->k == k ? t->y : -1e9f;
}
const Outline& Solid::lines(vec2 p) const {
    return ward(clampv(cell(p.x), 0, SIDE - 1), clampv(cell(p.y), 0, SIDE - 1))->lines;
}

// Works out one square, a small part of the work after the other: on a web page nobody else is there to do it, and the
// next picture must not wait. What stands a little outside of the square counts as well: it may reach in, or belong to
// a stair. All that stands there is gone through one thing at a time, for all of it at once is much for a phone.
struct Solid::Maker {
    Maker(const Solid& s, int ward)
        : w(*s.world),
          kinds(s.kinds),
          i0(ward % NCH * N),
          j0(ward / NCH * N),
          from(CH0 + float(ward % NCH) * CH, CH0 + float(ward / NCH) * CH),
          to(from + vec2(CH, CH)),
          any(length((from + to) / 2) < MODEL_RADIUS + 100) {}
    std::unique_ptr<Ward> o = std::make_unique<Ward>();
    bool part();  // tells whether there is more of it

private:
    static constexpr int SHARE = 40000;                    // of a part, in some 10 ns each
    static constexpr int RIM = int(8 / CELL);              // how far outside of the square a stair may begin
    static constexpr float TILE = 2;                       // of the grid with the highest floors
    static constexpr int TILES = int((CH + 16) / TILE);    // along that, which reaches 8 m farther
    const World& w;
    const std::vector<Kind>& kinds;
    const int i0, j0;     // its first cell
    const vec2 from, to;  // its corners
    const bool any;       // it lies in the model
    int left = 0;         // what may still be done of this part
    int stage = 0;        // the kind of work it is at,
    size_t at = 0;        // and how far that has got

    std::vector<World::Thing> here;
    const Mesh* shape = nullptr;  // of the thing it is at
    Mesh own;
    size_t corner = 0;  // the first of the next triangle
    int line = 0;       // and how many lines of that one are done
    struct Row {        // cells from west to east
        std::vector<Tread> all;       // the level faces over them: number in the row and height, sorted by both
        std::vector<uint32_t> first;  // where those of a cell begin
        std::vector<float> best;      // the highest that one gets to, a step at a time
        std::vector<float> ground;
    };
    std::vector<Row> rows;                           // from RIM cells south of the square to as many north of it
    std::vector<std::pair<uint32_t, uint32_t>> open;  // cells to go on from: row, and place in it
    std::vector<Tread> stairs;
    std::vector<uint32_t> stairRow;  // where those of each row begin
    std::vector<float> ceiling;      // no floor in a square of the grid lies higher
    std::vector<const Ring*> full;   // houses, and water that nobody walks on
    Paths walls;
    struct Span {
        int type;
        uint32_t first, count;
    };
    std::vector<Span> spans;  // of w.inst: what is repeated all over the model

    bool holds(vec2 p, float more) const {
        return p.x > from.x - more && p.x < to.x + more && p.y > from.y - more && p.y < to.y + more;
    }
    void set(vec2 p) {
        const int i = cell(p.x) - i0, j = cell(p.y) - j0;
        if (i < 0 || j < 0 || i >= N || j >= N) return;
        const size_t k = size_t(j) * N + size_t(i);
        o->bits[k / 64] |= uint64_t(1) << (k % 64);
    }
    float stair(vec2 p) const {
        if (stairs.empty()) return -1e9f;
        const int i = cell(p.x), j = cell(p.y), r = j - j0 + RIM;
        if (r < 0 || r + 1 >= int(stairRow.size())) return -1e9f;
        const uint32_t k = uint32_t(j) * uint32_t(SIDE) + uint32_t(i);
        const auto a = stairs.begin() + stairRow[size_t(r)], z = stairs.begin() + stairRow[size_t(r) + 1],
                   t = std::lower_bound(a, z, k, [](const Tread& q, uint32_t v) { return q.k < v; });
        return t != z && t->k == k ? t->y : -1e9f;
    }
    float floor(vec2 p) const { return std::max(w.floorAt(p), stair(p)); }

    // Each of these goes on with one kind of work until it is done, which it tells, or `left` is used up.
    bool begin();
    bool outlines();
    bool gather();
    bool sortRows();
    bool climb();
    bool keepStairs();
    bool lay();
    bool things();
    bool finish();
    // Calls f for all triangles of what stands there; f tells whether it is through with one, else it gets it again.
    template <class F>
    bool triangles(F f);
    void roofOf(const vec3* v, const vec2* q, float a2, float wide, float lo, float hi);
    bool tread(const vec3* v, int mat);
    bool obstacle(const vec3* v, int mat);
};

// A triangle whose sides lie farther out, by this share of its heights.
static void widened(const vec2* q, float more, vec2* to) {
    for (int k = 0; k < 3; k++) to[k] = q[k] * (1 + 2 * more) - (q[(k + 1) % 3] + q[(k + 2) % 3]) * more;
}

template <class F>
bool Solid::Maker::triangles(F f) {
    for (; at < here.size(); at++, shape = nullptr) {
        if (!shape) {
            if (left <= 0) return false;
            shape = &w.plain(here[at], own);
            corner = 0;
            if (shape == &own) left -= 100 + int(own.i.size()) * 3;
        }
        for (; corner + 2 < shape->i.size(); corner += 3, line = 0) {
            if (left <= 0) return false;
            const auto& m = *shape;
            const vec3 v[3] = {m.v[m.i[corner]].p, m.v[m.i[corner + 1]].p, m.v[m.i[corner + 2]].p};
            if (!f(v, int(m.v[m.i[corner]].mat))) return false;
        }
    }
    own = Mesh();
    return true;
}

bool Solid::Maker::begin() {
    float level = 1e9f;  // no ground lies lower
    for (float y = from.y; y <= to.y; y += 8)
        for (float x = from.x; x <= to.x; x += 8) level = std::min(level, w.ter.at({x, y}));
    o->lines.open(from - vec2(3, 3), to + vec2(3, 3), level - 8);
    left -= 5000;
    if (!any) return true;
    here = w.thingsIn(from - vec2(8, 8), to + vec2(8, 8));
    rows.resize(size_t(N + 2 * RIM));
    for (auto& k : w.chunks) {
        if (k.lo.x > to.x + 12 || k.hi.x < from.x - 12 || k.lo.y > to.y + 12 || k.hi.y < from.y - 12) continue;
        for (int t = 0; t < I_COUNT; t++)
            if (!kinds[size_t(t)].spots.empty() && k.inst[size_t(t)].count)
                spans.push_back({t, k.inst[size_t(t)].first, k.inst[size_t(t)].count});
    }
    left -= 10000;
    return true;
}

// The highest thing over every metre: from a face of it that does not stand upright.
void Solid::Maker::roofOf(const vec3* v, const vec2* q, float a2, float wide, float lo, float hi) {
    const vec2 a(std::min({q[0].x, q[1].x, q[2].x}), std::min({q[0].y, q[1].y, q[2].y})),
        b(std::max({q[0].x, q[1].x, q[2].x}), std::max({q[0].y, q[1].y, q[2].y}));
    const int x0 = std::max(0, int(std::floor(a.x - from.x))), x1 = std::min(ROOF - 1, int(std::floor(b.x - from.x)));
    for (int j = std::max(0, int(std::floor(a.y - from.y))); j <= std::min(ROOF - 1, int(std::floor(b.y - from.y)));
         j++) {
        for (int i = x0; i <= x1; i++) {
            const vec2 p = from + vec2(float(i) + .5f, float(j) + .5f);
            const float b1 = cross(p - q[0], q[2] - q[0]) / a2, b2 = cross(q[1] - q[0], p - q[0]) / a2;
            if (std::min({b1, b2, 1 - b1 - b2}) < -.6f / std::max(wide, .6f)) continue;
            if (o->tops.empty()) o->tops.assign(size_t(ROOF) * ROOF, -1e9f);
            float& c = o->tops[size_t(j) * ROOF + size_t(i)];
            c = std::max(c, clampv(v[0].y + (v[1].y - v[0].y) * b1 + (v[2].y - v[0].y) * b2, lo, hi));
        }
        left -= std::max(0, x1 - x0 + 1);
    }
}

// Stairs: of all level faces outside the houses, those one can get to from the ground, never more than a step at a
// time. This notes which cells such a face covers.
bool Solid::Maker::tread(const vec3* v, int mat) {
    const vec3 n = cross(v[1] - v[0], v[2] - v[0]);
    const float size = length(n);
    if (size < .004f || std::fabs(n.y) < size * .85f || mat == M_HEDGE || mat == M_LEAF) return true;
    const vec2 q[3] = {toMap(v[0]), toMap(v[1]), toMap(v[2])}, mid = (q[0] + q[1] + q[2]) / 3;
    const float lo = std::min({v[0].y, v[1].y, v[2].y}), hi = std::max({v[0].y, v[1].y, v[2].y}),
                g = std::min(w.ter.at(mid), w.floorAt(mid));
    left -= 20;
    if (lo > g + 9 || hi < g - 2 || !w.in(mid, -5)) return true;
    const float a2 = cross(q[1] - q[0], q[2] - q[0]);
    const int a0 = std::max(cell(std::min({q[0].x, q[1].x, q[2].x})), std::max(0, i0 - RIM)),
              a1 = std::min(cell(std::max({q[0].x, q[1].x, q[2].x})), std::min(SIDE, i0 + N + RIM) - 1),
              b0 = std::max(cell(std::min({q[0].y, q[1].y, q[2].y})), std::max(0, j0 - RIM)),
              b1 = std::min(cell(std::max({q[0].y, q[1].y, q[2].y})), std::min(SIDE, j0 + N + RIM) - 1);
    vec2 big[3];
    widened(q, .02f, big);
    for (int j = b0 + line; j <= b1; j++, line++) {
        if (left <= 0) return false;
        const float y = middle(0, j).y;
        float x0 = 1e9f, x1 = -1e9f;
        for (int k = 0; k < 3; k++) {
            const vec2 p = big[k], r = big[(k + 1) % 3];
            if ((p.y > y) == (r.y > y)) continue;
            const float x = p.x + (r.x - p.x) * ((y - p.y) / (r.y - p.y));
            x0 = std::min(x0, x), x1 = std::max(x1, x);
        }
        left -= 4;
        if (x1 < x0) continue;
        const int i_ = std::max(a0, cell(x0) - 1), _i = std::min(a1, cell(x1) + 1);
        left -= std::max(0, _i - i_);
        for (int i = i_; i <= _i; i++) {
            const vec2 p = middle(i, j);
            const float b1 = cross(p - q[0], q[2] - q[0]) / a2, b2 = cross(q[1] - q[0], p - q[0]) / a2;
            if (std::min({b1, b2, 1 - b1 - b2}) < -.02f || (w.occ.get(p) & OC_BUILD)) continue;
            rows[size_t(j - j0 + RIM)].all.push_back(
                {uint32_t(i), v[0].y + (v[1].y - v[0].y) * b1 + (v[2].y - v[0].y) * b2});
        }
    }
    return true;
}
bool Solid::Maker::gather() {
    return triangles([&](const vec3* v, int mat) {
        left -= 5;
        if (!line && mat != M_LEAF) {
            const vec2 q[3] = {toMap(v[0]), toMap(v[1]), toMap(v[2])}, mid = (q[0] + q[1] + q[2]) / 3;
            const float wide = std::max({length(q[0] - q[1]), length(q[1] - q[2]), length(q[2] - q[0])});
            const vec3 n = cross(v[1] - v[0], v[2] - v[0]);
            const float size = length(n);
            if (size > 1e-9f && std::fabs(n.y) / size > .2f && holds(mid, wide + 3))
                roofOf(v, q, cross(q[1] - q[0], q[2] - q[0]), wide, std::min({v[0].y, v[1].y, v[2].y}),
                       std::max({v[0].y, v[1].y, v[2].y}));
        }
        return tread(v, mat);
    });
}
bool Solid::Maker::sortRows() {
    for (; at < rows.size(); at++) {
        if (left <= 0) return false;
        Row& r = rows[at];
        std::sort(r.all.begin(), r.all.end(),
                  [](const Tread& a, const Tread& b) { return a.k != b.k ? a.k < b.k : a.y < b.y; });
        for (size_t k = 0; k < r.all.size(); k++)
            if (!k || r.all[k].k != r.all[k - 1].k) r.first.push_back(uint32_t(k));
        r.ground.reserve(r.first.size());
        for (uint32_t k : r.first) r.ground.push_back(w.floorAt(middle(int(r.all[k].k), int(at) + j0 - RIM)));
        r.best.assign(r.first.size(), -1e9f);
        left -= 10 + int(r.all.size()) * 6 + int(r.first.size()) * 20;
        r.first.push_back(uint32_t(r.all.size()));
    }
    return true;
}
bool Solid::Maker::climb() {
    auto rise = [&](size_t row, size_t c, float from_) {  // the highest face of a cell within a step of this height
        Row& r = rows[row];
        float y = r.best[c];
        for (uint32_t k = r.first[c]; k < r.first[c + 1] && r.all[k].y <= from_ + STEP; k++) y = std::max(y, r.all[k].y);
        if (y <= r.best[c] + .005f) return;
        r.best[c] = y;
        open.push_back({uint32_t(row), uint32_t(c)});
    };
    for (; at < rows.size(); at++) {
        if (left <= 0) return false;
        for (size_t c = 0; c + 1 < rows[at].first.size(); c++) rise(at, c, rows[at].ground[c]);
        left -= int(rows[at].first.size()) * 2;
    }
    while (!open.empty()) {
        if (left <= 0) return false;
        const auto [row, c] = open.back();
        open.pop_back();
        const Row& r = rows[row];
        const uint32_t k = r.all[r.first[c]].k;
        const float y = r.best[c];
        for (const auto& [dj, di] : {std::pair(0, 1), std::pair(0, -1), std::pair(1, 0), std::pair(-1, 0)}) {
            const int j = int(row) + dj;
            if (j < 0 || j >= int(rows.size())) continue;
            const Row& q = rows[size_t(j)];
            const uint32_t want = k + uint32_t(di);
            const auto z = q.first.empty() ? q.first.end() : q.first.end() - 1,
                       t = std::lower_bound(q.first.begin(), z, want,
                                            [&](uint32_t a, uint32_t v) { return q.all[a].k < v; });
            if (t != z && q.all[*t].k == want) rise(size_t(j), size_t(t - q.first.begin()), y);
        }
        left -= 12;
    }
    return true;
}
bool Solid::Maker::keepStairs() {
    for (; at < rows.size(); at++) {
        if (left <= 0) return false;
        const Row& r = rows[at];
        const int j = int(at) - RIM;
        stairRow.push_back(uint32_t(stairs.size()));
        for (size_t c = 0; c + 1 < r.first.size(); c++) {
            if (r.best[c] < r.ground[c] + .03f) continue;
            const int i = int(r.all[r.first[c]].k) - i0;
            stairs.push_back({uint32_t(j + j0) * uint32_t(SIDE) + uint32_t(i + i0), r.best[c]});
            if (i < 0 || j < 0 || i >= N || j >= N) continue;
            if (o->blocks.empty()) o->blocks.assign(size_t(N / 20) * (N / 20), 0);
            o->stairs.push_back(stairs.back());
            o->blocks[size_t(j / 20) * (N / 20) + size_t(i / 20)] = 1;
        }
        left -= 2 + int(r.first.size()) * 2;
    }
    stairRow.push_back(uint32_t(stairs.size()));
    o->stairs.shrink_to_fit();
    std::vector<Row>().swap(rows);
    ceiling = w.ceilings(from - vec2(8, 8), TILE, TILES);
    for (const Tread& t : stairs) {
        const vec2 p = middle(int(t.k % uint32_t(SIDE)), int(t.k / uint32_t(SIDE))) - from + vec2(8, 8);
        for (float y : {p.y - .4f, p.y + .4f})
            for (float x : {p.x - .4f, p.x + .4f}) {
                const int i = int(std::floor(x / TILE)), j = int(std::floor(y / TILE));
                if (i < 0 || j < 0 || i >= TILES || j >= TILES) continue;
                float& c = ceiling[size_t(j) * TILES + size_t(i)];
                c = std::max(c, t.y);
            }
    }
    left -= 40000;
    return true;
}

// Marks the places where a triangle comes into the way.
bool Solid::Maker::obstacle(const vec3* v, int mat) {
    left -= 6;
    const vec2 q[3] = {toMap(v[0]), toMap(v[1]), toMap(v[2])}, mid = (q[0] + q[1] + q[2]) / 3;
    const float lo = std::min({v[0].y, v[1].y, v[2].y}), hi = std::max({v[0].y, v[1].y, v[2].y}),
                wide = std::max({length(q[0] - q[1]), length(q[1] - q[2]), length(q[2] - q[0])}), slack = wide * .25f;
    if (mat == M_LEAF || !holds(mid, wide + 3)) return true;
    {  // most of what stands there is far above everybody's head
        const vec2 t = (mid - from + vec2(8, 8)) / TILE;
        if (t.x >= 0 && t.y >= 0 && t.x < float(TILES) && t.y < float(TILES) &&
            lo > ceiling[size_t(t.y) * TILES + size_t(t.x)] + HIGH + slack + .02f)
            return true;
    }
    const vec3 n = cross(v[1] - v[0], v[2] - v[0]);
    const float size = length(n), flat = size > 1e-9f ? std::fabs(n.y) / size : 0,
                a2 = cross(q[1] - q[0], q[2] - q[0]), low = mat == M_HEDGE ? BED : LOW;
    left -= 60;
    const float g = floor(mid);
    const bool upright = flat < .35f || std::fabs(a2) < 1e-4f;
    // beside a wall the ground may lie higher on one side than on the other
    const vec2 over = upright ? normalize(vec2(n.x, -n.z)) * .18f : vec2(0, 0);
    float under = g, upper = g;
    if (upright && std::fabs(lo - g) < 12)
        for (const float f : {floor(mid + over), floor(mid - over)}) {
            under = std::min(under, f);
            upper = std::max(upper, f);
        }
    const bool coarse = lo <= g + HIGH + slack && hi >= g + low - slack;
    if (!coarse && (lo > upper + HIGH + slack || hi < under + low - slack)) return true;
    if (upright) {  // a wall: walk along it
        vec2 d = q[1] - q[0];
        for (vec2 e : {q[2] - q[1], q[0] - q[2]})
            if (length(e) > length(d)) d = e;
        const bool plant = mat == M_HEDGE;
        if (length(d) < 1e-4f) {
            if (lo < g + HIGH && hi > g + low) set(q[0]);
            if (lo < upper + HIGH && hi > under + low) o->lines.mark(q[0], hi, plant ? Outline::WALL : hi - under);
            return true;
        }
        d = normalize(d);
        float s[3], begins = 1e9f, ends = -1e9f;
        for (int k = 0; k < 3; k++) {
            s[k] = dot(q[k] - q[0], d);
            begins = std::min(begins, s[k]);
            ends = std::max(ends, s[k]);
        }
        const int steps = std::max(1, int(std::ceil((ends - begins) / .13f)));
        left -= steps * 25;
        const bool stands = g > w.floorAt(mid) + .03f;  // on a stair
        float ground = g;
        vec2 wasA, wasB;
        bool on = false;  // the step before was in the way too
        for (int k = 0; k <= steps; k++) {
            const bool before = std::exchange(on, false);
            const float x = lerp(begins, ends, float(k) / float(steps));
            vec3 c[2];
            int found = 0;
            for (int e = 0; e < 3 && found < 2; e++) {  // where the upright line through x cuts the triangle
                const int f = (e + 1) % 3;
                if ((s[e] - x) * (s[f] - x) > 0 || std::fabs(s[f] - s[e]) < 1e-6f) continue;
                const vec3 p = mix(v[e], v[f], clampv((x - s[e]) / (s[f] - s[e]), 0.f, 1.f));
                if (found && std::fabs(p.y - c[0].y) < 1e-4f && steps > 1) continue;
                c[found++] = p;
            }
            if (!found) continue;
            if (found < 2) c[1] = c[0];
            if (k % 8 == 0 || upper - under > .03f || stands) {
                const vec2 p = toMap(mix(c[0], c[1], .5f));
                const float f = floor(p + over), e = floor(p - over);
                ground = floor(p);
                under = std::min({ground, f, e});
                upper = std::max({ground, f, e});
            }
            if (c[0].y > c[1].y) std::swap(c[0], c[1]);
            const float h = std::max(c[1].y - c[0].y, 1e-4f);
            auto level = [&](float y) { return toMap(mix(c[0], c[1], clampv((y - c[0].y) / h, 0.f, 1.f))); };
            if (coarse && c[0].y <= ground + HIGH && c[1].y >= ground + low) {
                const vec2 a = level(ground + low), b = level(ground + HIGH);
                const int r = std::max(1, int(length(b - a) / .13f) + 1);
                for (int z = 0; z <= r; z++) set(mix(a, b, float(z) / float(r)));
            }
            if (c[0].y > upper + HIGH || c[1].y < under + low) continue;
            const vec2 a = level(under + low), b = level(upper + HIGH);
            const float top = c[1].y, up = plant ? Outline::WALL : top - under;
            const bool leans = length(b - a) > .04f;
            if (leans) o->lines.mark(a, b, top, up);
            if (before) o->lines.mark(wasA, a, top, up);
            else if (!leans) o->lines.mark(a, top, up);
            if (before && (leans || length(wasB - wasA) > .04f)) o->lines.mark(wasB, b, top, up);
            wasA = a, wasB = b, on = true;
        }
        return true;
    }
    // a table, the top of a wall: everything under it
    const float x0 = std::min({q[0].x, q[1].x, q[2].x}), x1 = std::max({q[0].x, q[1].x, q[2].x}),
                y0 = std::min({q[0].y, q[1].y, q[2].y}), y1 = std::max({q[0].y, q[1].y, q[2].y});
    if (!line) {
        bool some = false;  // most faces are pavements and roofs: a look at a few places tells
        const int few = clampv(int(wide / 1.2f) + 1, 1, 60);
        for (int i = 0; i <= few && !some; i++)
            for (int j = 0; j <= few - i && !some; j++) {
                const vec3 p = v[0] + (v[1] - v[0]) * (float(i) / float(few)) + (v[2] - v[0]) * (float(j) / float(few));
                const float h = p.y - floor(toMap(p));
                some = h > low - .3f && h < HIGH + .3f;
                left -= 15;
            }
        if (!some) return true;
    }
    vec2 big[3];
    widened(q, .001f, big);
    float y = y0;
    for (int k = 0; k < line; k++) y += .13f;
    for (; y <= y1 + .13f; y += .13f, line++) {
        if (left <= 0) return false;
        // where the triangle lies between the lowest and the highest place that is looked at on this line
        constexpr float ASIDE = .0325f;
        const float ya = std::min(y - ASIDE, y1) - .002f, yb = std::min(y + ASIDE, y1) + .002f;
        float xa = 1e9f, xb = -1e9f;
        for (int k = 0; k < 3; k++) {
            vec2 a = big[k], b = big[(k + 1) % 3];
            if (a.y > b.y) std::swap(a, b);
            if (a.y > yb || b.y < ya) continue;
            const float d = std::max(b.y - a.y, 1e-6f), ta = clampv((ya - a.y) / d, 0.f, 1.f),
                        tb = clampv((yb - a.y) / d, 0.f, 1.f), ua = a.x + (b.x - a.x) * ta, ub = a.x + (b.x - a.x) * tb;
            xa = std::min({xa, ua, ub}), xb = std::max({xb, ua, ub});
        }
        xa -= ASIDE + .01f, xb += ASIDE + .01f;
        if (xb >= x1) xb = x1 + .13f;  // whatever lies beyond counts at the edge
        left -= 6;
        for (float x = x0; x <= x1 + .13f && x <= xb; x += .13f) {
            if (x < xa) continue;
            float ground = 1e9f;
            left -= 5;
            for (int k = 0; k < 5; k++) {  // the place, and for the outline four round it
                const float u = k ? (k & 1 ? ASIDE : -ASIDE) : 0, z = k ? (k & 2 ? ASIDE : -ASIDE) : 0;
                const vec2 p(std::min(x + u, x1), std::min(y + z, y1));
                const float b1 = cross(p - q[0], q[2] - q[0]) / a2, b2 = cross(q[1] - q[0], p - q[0]) / a2;
                if (std::min({b1, b2, 1 - b1 - b2}) < -.001f) continue;
                if (ground > 1e8f) ground = floor(p), left -= 15;
                const float h = v[0].y + (v[1].y - v[0].y) * b1 + (v[2].y - v[0].y) * b2 - ground;
                if (h <= low || h >= HIGH) continue;
                if (!k) set(p);
                o->lines.mark(p, ground + h, mat == M_HEDGE ? Outline::WALL : h);
            }
        }
    }
    return true;
}
bool Solid::Maker::lay() {
    return triangles([&](const vec3* v, int mat) { return obstacle(v, mat); });
}

// The houses as a whole: along the fronts one glides past sills and door frames, and nobody is to be inside. Pools and
// ponds end at their edge in the same way.
bool Solid::Maker::outlines() {
    if (!at) {
        for (auto& b : w.buildings)
            if (b.kind != BK::Canopy && b.kind != BK::Ruin && holds(b.c, b.rad + 4)) {
                full.push_back(&b.fp);
                walls.push_back(toPath(b.fp));
            }
        walls = unite(walls);
        for (auto& a : w.areas) {
            if (!World::still(a)) continue;
            vec2 lo, hi;
            bounds(a.p.outer, lo, hi);
            if (lo.x > to.x + 4 || hi.x < from.x - 4 || lo.y > to.y + 4 || hi.y < from.y - 4) continue;
            full.push_back(&a.p.outer);
            o->lines.ring(a.p.outer);
        }
        left -= 5000 + int(full.size()) * 1000;
        at++;
    }
    if (at == 1) {
        if (left <= 0) return false;
        for (auto& p : toPolys(inflate(walls, .2f, true))) o->lines.cover(p);
        left -= 2000 + int(full.size()) * 1500;
        at++;
    }
    if (at == 2) {
        if (left <= 0) return false;
        for (auto& p : toPolys(inflate(walls, .13f, true))) {
            o->lines.ring(p.outer);
            for (auto& h : p.holes) o->lines.ring(h);
        }
        Paths().swap(walls);
        left -= 2000 + int(full.size()) * 1000;
        at++;
    }
    std::vector<float> x;
    for (; at - 3 < full.size(); at++) {
        if (left <= 0) return false;
        const Ring& r = *full[at - 3];
        vec2 lo, hi;
        bounds(r, lo, hi);
        for (float y = lo.y; y < hi.y; y += CELL) {
            x.clear();
            for (size_t i = 0, j = r.size() - 1; i < r.size(); j = i++)
                if ((r[i].y > y) != (r[j].y > y))
                    x.push_back(r[i].x + (r[j].x - r[i].x) * (y - r[i].y) / (r[j].y - r[i].y));
            std::sort(x.begin(), x.end());
            for (size_t k = 0; k + 1 < x.size(); k += 2) {
                for (float u = x[k]; u <= x[k + 1]; u += CELL) set({u, y});
                left -= int((x[k + 1] - x[k]) / CELL);
            }
            left -= int(r.size()) + 4;
        }
    }
    return true;
}

bool Solid::Maker::things() {
    for (; at < spans.size(); at++, corner = 0) {
        const Span& s = spans[at];
        const Kind& f = kinds[size_t(s.type)];
        for (; corner < s.count; corner++) {
            if (left <= 0) return false;
            left--;
            const Inst& q = w.inst[s.first + corner];
            if (!holds(toMap(q.p), 12)) continue;
            const float big = isCar(IT(s.type)) ? 1 : q.s, c = std::cos(q.yaw), n = std::sin(q.yaw);
            auto put = [&](vec2 p) {
                return toMap({q.p.x + (c * p.x + n * p.y) * big, 0, q.p.z + (c * p.y - n * p.x) * big});
            };
            for (vec2 p : f.spots) set(put(p));
            for (auto& [p, y] : f.surface) o->lines.mark(put(p), q.p.y + y * big, y > LOWISH ? Outline::WALL : y * big);
            for (Ring r : f.shape) {
                for (vec2& p : r) p = put(p);
                o->lines.ring(r);
            }
            left -= int(f.spots.size() + f.surface.size() * 2) + 10;
        }
    }
    return true;
}
bool Solid::Maker::finish() {
    if (!at++ && length((from + to) / 2) > MODEL_RADIUS - 100)  // the end of the model is a wall as well
        for (auto& p : toPolys(circlePath(MODEL_RADIUS - .6, 720))) o->lines.ring(p.outer);
    return o->lines.close(left);
}

bool Solid::Maker::part() {
    using Work = bool (Maker::*)();
    static constexpr Work ALL[] = {&Maker::begin,      &Maker::outlines, &Maker::gather, &Maker::sortRows, &Maker::climb,
                                   &Maker::keepStairs, &Maker::lay,      &Maker::things, &Maker::finish};
    constexpr int LAST = int(std::size(ALL)) - 1;
    for (left = SHARE; left > 0; at = 0, corner = 0, stage = any ? stage + 1 : LAST) {
        if (!(this->*ALL[stage])()) return true;
        if (stage == LAST) return false;
    }
    return true;
}

void Solid::open(const World& w) {
    static_assert(NCH_ == NCH && ROOF * 5 == N);
    world = &w;
    wards.clear();
    wards.resize(size_t(NCH) * NCH);
    asked.assign(wards.size(), 0);
    // what is repeated all over the model: the places its shape covers, once for every kind
    kinds.assign(I_COUNT, {});
    for (int t = 0; t < I_COUNT; t++) {
        auto& [spots, shape, surface] = kinds[size_t(t)];
        if (isCar(IT(t))) {
            const CarFacts& f = carFacts(CarType(t - I_CARS));
            const float a = f.length / 2 - .08f, b = f.width / 2 - .04f;
            for (float x = -a; x < a + .1f; x += .17f)
                for (float z = -b; z < b + .1f; z += .17f) {
                    const float u = std::max(0.f, std::fabs(x) - a + .35f), v = std::max(0.f, std::fabs(z) - b + .35f);
                    if (u * u + v * v < .13f) spots.push_back({std::min(x, a), std::min(z, b)});
                }
            Ring r;
            for (int k = 0; k < 16; k++) {  // a box with round corners
                const float at = (float(k) + .5f) * PI / 8, R = .4f;
                r.push_back({std::copysign(f.length / 2 - R, std::cos(at)) + R * std::cos(at),
                             std::copysign(f.width / 2 - R, std::sin(at)) + R * std::sin(at)});
            }
            shape.push_back(r);
        } else if (t == I_SHRUB) {
            Ring r;
            for (int k = 0; k < 6; k++) spots.push_back({.22f * std::cos(k * 1.047f), .22f * std::sin(k * 1.047f)});
            for (int k = 0; k < 12; k++) r.push_back({.25f * std::cos(k * .5236f), .25f * std::sin(k * .5236f)});
            spots.push_back({0, 0});
            shape.push_back(r);
        } else {
            Mesh m = propMesh(IT(t), 1);
            if (t < I_TREES) {  // of a tree only the wood
                std::vector<uint32_t> k;
                for (size_t i = 0; i + 2 < m.i.size(); i += 3)
                    if (m.v[m.i[i]].mat == M_BARK) k.insert(k.end(), {m.i[i], m.i[i + 1], m.i[i + 2]});
                m.i = k;
            }
            std::map<std::pair<int, int>, bool> had;
            std::map<std::pair<int, int>, float> fine;  // cells of 4 cm and the top of what is there
            const float F = .04f;
            bool low = false;
            for (size_t i = 0; i + 2 < m.i.size(); i += 3) {
                const vec3 a = m.v[m.i[i]].p, b = m.v[m.i[i + 1]].p, c = m.v[m.i[i + 2]].p;
                if (std::min({a.y, b.y, c.y}) > HIGH || std::max({a.y, b.y, c.y}) < LOW) continue;
                const int n = 1 + int(std::max({length(a - b), length(b - c), length(c - a)}) / F);
                for (int u = 0; u <= n; u++)
                    for (int v = 0; v <= n - u; v++) {
                        const vec3 p = a + (b - a) * (float(u) / float(n)) + (c - a) * (float(v) / float(n));
                        if (p.y < LOW || p.y > HIGH) continue;
                        float& top = fine[{int(std::floor(p.x / F)), int(std::floor(p.z / F))}];
                        top = std::max(top, p.y);
                        if (had.emplace(std::make_pair(int(std::floor(p.x / .12f)), int(std::floor(p.z / .12f))), true)
                                .second)
                            spots.push_back({p.x, p.z});
                    }
            }
            std::vector<vec2> all;
            for (auto& [k, y] : fine) {
                const vec2 p((float(k.first) + .5f) * F, (float(k.second) + .5f) * F);
                all.push_back(p);
                surface.push_back({p, y});
                low |= y < LOWISH;
            }
            if (t < I_TREES || !low) {
                surface.clear();
                shape = Outline::round(all, F);
            }
        }
    }
}

std::vector<int> Solid::missing(vec2 p, float reach) const {
    std::vector<std::pair<float, int>> due;
    const int i0 = std::max(0, cell(p.x - reach) / N), i1 = std::min(NCH - 1, cell(p.x + reach) / N),
              j0 = std::max(0, cell(p.y - reach) / N), j1 = std::min(NCH - 1, cell(p.y + reach) / N);
    for (int j = j0; j <= j1; j++)
        for (int i = i0; i <= i1; i++) {
            if (wards[size_t(j) * NCH + size_t(i)]) continue;
            const vec2 lo(CH0 + float(i) * CH, CH0 + float(j) * CH),
                d(std::max({0.f, lo.x - p.x, p.x - lo.x - CH}), std::max({0.f, lo.y - p.y, p.y - lo.y - CH}));
            if (length(d) <= reach) due.push_back({length(d), j * NCH + i});
        }
    std::sort(due.begin(), due.end());
    std::vector<int> out;
    for (auto& d : due) out.push_back(d.second);
    return out;
}
void Solid::prepare(vec2 p, float reach) const {
    const std::vector<int> due = missing(p, reach);
    parallel(int(due.size()), [&](int k) {
        Maker m(*this, due[size_t(k)]);
        while (m.part()) {}
        wards[size_t(due[size_t(k)])] = std::move(m.o);
    });
}
Chore Solid::next(vec2 p, float reach) const {
    for (int k : missing(p, reach)) {
        if (asked[size_t(k)]) continue;
        asked[size_t(k)] = 1;
        return [this, k, m = std::make_shared<Maker>(*this, k)] {
            if (m->part()) return true;
            tray.put({k, std::move(m->o)});
            return false;
        };
    }
    return nullptr;
}
bool Solid::collect() const {
    std::pair<int, std::unique_ptr<Ward>> t;
    bool some = false;
    while (tray.take(t)) {
        auto& w = wards[size_t(t.first)];
        if (!w) w = std::move(t.second);  // else somebody could not wait for it
        some = true;
    }
    return some;
}
bool Solid::ready(vec2 p, float reach) const { return missing(p, reach).empty(); }

// A row of cells as bits, the first one lowest.
uint32_t Solid::row(int i, int j, int n) const {
    if (i < 0 || j < 0 || i + n > SIDE || j >= SIDE) return ~0u;
    uint32_t out = 0;
    for (int got = 0; got < n;) {
        const int x = (i + got) % N, take = std::min({n - got, N - x, 64 - x % 64});
        const uint64_t v = ward(i + got, j)->bits[(size_t(j % N) * N + size_t(x)) / 64] >> (x % 64);
        out |= uint32_t(v & ((uint64_t(1) << take) - 1)) << got;
        got += take;
    }
    return out;
}

bool Solid::room(vec2 p, float r) const {
    const int k = int(std::ceil(r / CELL)), ci = cell(p.x), cj = cell(p.y);
    for (int j = cj - k; j <= cj + k; j++) {
        uint32_t m = row(ci - k, j, 2 * k + 1);
        for (int i = ci - k; m; i++, m >>= 1) {
            if (!(m & 1)) continue;
            const vec2 lo(float(i) * CELL + CH0, float(j) * CELL + CH0);
            const vec2 q(clampv(p.x, lo.x, lo.x + CELL), clampv(p.y, lo.y, lo.y + CELL));
            if (length(q - p) < r) return false;
        }
    }
    return true;
}

// Pushes a round body out of whatever it touches; false when it is wedged in.
bool Solid::clear(vec2& q, float r) const {
    const int k = int(std::ceil(r / CELL));
    for (int turn = 0; turn < 5; turn++) {
        float deep = 0;
        vec2 out(0, 0);
        const int ci = cell(q.x), cj = cell(q.y);
        for (int j = cj - k; j <= cj + k; j++) {
            uint32_t m = row(ci - k, j, 2 * k + 1);
            for (int i = ci - k; m; i++, m >>= 1) {
                if (!(m & 1)) continue;
                const vec2 lo(float(i) * CELL + CH0, float(j) * CELL + CH0);
                const vec2 c(clampv(q.x, lo.x, lo.x + CELL), clampv(q.y, lo.y, lo.y + CELL)), d = q - c;
                const float l = length(d);
                if (l >= r || r - l <= deep) continue;
                deep = r - l;
                out = l > 1e-4f ? d / l : normalize(q - lo - vec2(CELL / 2, CELL / 2));
            }
        }
        if (deep < .002f) return true;
        q += out * (deep + .001f);
    }
    return room(q, r - .02f);
}

vec2 Solid::slide(vec2 a, vec2 b, float r) const {
    const float all = length(b - a);
    if (all < 1e-6f) {  // somebody may have been pushed into a wall
        clear(a, r);
        return a;
    }
    const int n = std::max(1, int(std::ceil(all / .1f)));
    const vec2 step = (b - a) / float(n);
    vec2 p = a;
    float z = world->footAt(p);
    for (int s = 0; s < n; s++) {
        bool done = false;
        for (float turn : {0.f, .5f, -.5f, 1.f, -1.f, 1.45f, -1.45f}) {  // along a ledge that is too high or too deep
            const float c = std::cos(turn), t = std::sin(turn);
            vec2 q = p + vec2(step.x * c - step.y * t, step.x * t + step.y * c) * (turn == 0 ? 1.f : c);
            if (!clear(q, r)) continue;
            const float h = world->footAt(q);
            if (std::fabs(h - z) > LEDGE) continue;
            p = q;
            z = h;
            done = true;
            break;
        }
        if (!done) break;
    }
    return p;
}

vec2 Solid::nearest(vec2 p, float r, float within) const {
    if (room(p, r)) return p;
    for (float d = .25f; d < within; d += .25f)
        for (int k = 0, n = std::max(8, int(d * 12)); k < n; k++) {
            const float a = 2 * PI * float(k) / float(n);
            const vec2 q = p + vec2(std::cos(a), std::sin(a)) * d;
            if (room(q, r)) return q;
        }
    return p;
}

}  // namespace vv
