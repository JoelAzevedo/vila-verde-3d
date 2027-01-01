// The ground under what was laid and built: pavements, yards, houses. The survey blurs every wall and every bank over
// some two metres, but paving lies even up to its edge, and nobody sees the ground under a house.
#include "front.h"
#include "world.h"

namespace vv {
static constexpr int N = Terrain::N;
static constexpr float KERB = .13f;

namespace {
struct Plane {  // through points round a place, as well as they allow; x and y in cells from it
    double m[3][4] = {};
    void add(double x, double y, double z, double w) {
        const double f[4] = {1, x, y, z};
        for (int r = 0; r < 3; r++)
            for (int c = 0; c < 4; c++) m[r][c] += w * f[r] * f[c];
    }
    float z = 0;
    vec2 slope;
    void solve(double stiff) {  // the stiffer, the flatter
        m[1][1] += stiff, m[2][2] += stiff;
        for (int r = 0; r < 3; r++)
            for (int o = r + 1; o < 3; o++) {
                const double k = m[o][r] / m[r][r];
                for (int c = r; c < 4; c++) m[o][c] -= k * m[r][c];
            }
        const double b = m[2][3] / m[2][2], a = (m[1][3] - m[1][2] * b) / m[1][1];
        z = float((m[0][3] - m[0][1] * a - m[0][2] * b) / m[0][0]), slope = {float(a), float(b)};
    }
};
// Points of the grid under paving: 1 where one drives, 2 where one walks, and SURE where there is paving all round.
enum { KIND = 3, SURE = 4 };
}  // namespace

std::vector<uint8_t> World::underHouses(float beside) const {
    std::vector<uint8_t> in(size_t(N) * N, 0);
    for (auto& b : buildings) {
        if (b.kind == BK::Canopy || b.fp.size() < 3) continue;
        vec2 lo, hi;
        bounds(b.fp, lo, hi);
        const Terrain::Box box = Terrain::box(lo - vec2(beside, beside), hi + vec2(beside, beside));
        for (int j = box.j0; j <= box.j1; j++)
            for (int i = box.i0; i <= box.i1; i++) {
                const vec2 p = ter.pos(i, j);
                if (inside(b.fp, p) || (beside > 0 && distToRing(b.fp, p) < beside)) in[size_t(j) * N + size_t(i)] = 1;
            }
    }
    return in;
}
// What is paved, for the functions below. `streets`: 1 under a carriageway, 2 under the pavement beside it.
std::vector<uint8_t> World::pavedPoints(const std::vector<uint8_t>& streets) const {
    std::vector<uint8_t> k(size_t(N) * N, 0);
    auto lay = [&](const Ring& r, uint8_t kind) {
        if (r.size() < 3) return;
        vec2 lo, hi;
        bounds(r, lo, hi);
        const Terrain::Box box = Terrain::box(lo, hi);
        for (int j = box.j0; j <= box.j1; j++)
            for (int i = box.i0; i <= box.i1; i++)
                if (inside(r, ter.pos(i, j))) k[size_t(j) * N + size_t(i)] = kind;
    };
    for (auto& a : areas)
        if (a.kind == AK::Parking || a.kind == AK::Square || a.kind == AK::Forecourt)
            lay(a.p.outer, a.kind == AK::Square ? 2 : 1);
    for (auto& d : drawn)
        if (d.kind == "pavement" || d.kind == "paved" || d.kind == "lane" || d.kind == "court")
            lay(d.r, d.kind == "lane" ? 1 : 2);
    const std::vector<uint8_t> built = underHouses();
    for (size_t q = 0; q < k.size(); q++)
        if (built[q]) k[q] = 0;
        else if (streets[q]) k[q] = streets[q];
    for (int j = 1; j + 1 < N; j++)
        for (int i = 1; i + 1 < N; i++) {
            const size_t q = size_t(j) * N + size_t(i);
            bool all = k[q] != 0;
            for (int o = 0; all && o < 9; o++) all = k[q + size_t((o / 3 - 1) * N + o % 3 - 1)] != 0;
            if (all) k[q] |= SURE;
        }
    return k;
}
// What goes up and down by a few centimetres on paving, from one point of the survey to the next, are cars, roots and
// the grain of the survey: each point moves to the plane that lies best through those round it, `much` of the way.
void World::evenOut(const std::vector<float>& top, const std::vector<uint8_t>& paved,
                    const std::function<float(size_t)>& much, std::vector<float>& to) const {
    constexpr int R = 3;
    inBands(N, [&](int from, int end) {
        for (int j = std::max(R, from); j < std::min(N - R, end); j++)
            for (int i = R; i < N - R; i++) {
                const size_t q = size_t(j) * N + size_t(i);
                const float share = paved[q] ? much(q) : 0;
                if (share < .001f) continue;
                int own = 0, n = 0;  // a kerb parts carriageway and pavement
                for (int y = -R; y <= R; y++)
                    for (int x = -R; x <= R; x++) own += (paved[q + size_t(y * N + x)] & KIND) == (paved[q] & KIND);
                Plane k;
                for (int y = -R; y <= R; y++)
                    for (int x = -R; x <= R; x++) {
                        const size_t o = q + size_t(y * N + x);
                        if (own < 8 ? !paved[o] : (paved[o] & KIND) != (paved[q] & KIND)) continue;
                        k.add(x, y, double(top[o] - top[q]),
                              std::exp(-double(x * x + y * y) / 5) * (paved[o] & SURE ? 1 : .25));
                        n++;
                    }
                if (n < 6) continue;
                k.solve(.05);
                // what is farther off is a wall, a ramp or a step, and stays
                to[q] += k.z * (1 - smoothst(.09f, .2f, std::fabs(k.z))) * share;
            }
    });
}
// The plane through the paving round a point of the grid, away from its edges: false where there is too little of it.
static bool planeOf(const std::vector<float>& seen, const std::vector<uint8_t>& paved, size_t q, int kind, Plane& k) {
    constexpr int R = 4;
    struct Point {
        double x, y, z, w;
    };
    Point round[(2 * R + 1) * (2 * R + 1)];
    int n = 0;
    const int i0 = int(q % N), j0 = int(q / N);
    for (int y = -R; y <= R; y++)
        for (int x = -R; x <= R; x++) {
            if (i0 + x < 0 || j0 + y < 0 || i0 + x >= N || j0 + y >= N) continue;
            const size_t o = size_t(j0 + y) * N + size_t(i0 + x);
            if ((paved[o] & KIND) == kind && paved[o] & SURE)
                round[n++] = {double(x), double(y), double(seen[o]), std::exp(-double(x * x + y * y) / 8)};
        }
    if (n < 5) return false;
    for (int turn = 0; turn < 5; turn++) {  // what stands there, a bench or a bed, counts less each time
        const Plane was = k;
        k = Plane();
        for (int o = 0; o < n; o++) {
            const Point& p = round[o];
            const double off = turn ? (p.z - was.z - was.slope.x * p.x - was.slope.y * p.y) / .06 : 0;
            k.add(p.x, p.y, p.z, p.w / (1 + off * off));
        }
        k.solve(.1);
    }
    return true;
}
// Pavements drawn by hand begin a kerb above the carriageway, and so do beds, whose plants may stand so close that the
// survey took them for ground. Broad ones go on as they were surveyed, narrow ones as the carriageway goes.
// `seen`: the survey; `under`: how much lower than the pavement on it each point of the grid has been made.
void World::layPavements(const std::vector<float>& seen, const std::vector<uint8_t>& paved,
                         const std::vector<uint8_t>& streets, std::vector<float>& under) {
    constexpr float REACH = 9, BEHIND = 2.6f;
    const std::vector<uint8_t> built = underHouses();
    // Yards and carriageways drawn by hand are even up to their edges, where no street of the map gives their profile.
    for (auto& d : drawn) {
        const int kind = d.kind == "lane" ? 1 : d.kind == "paved" ? 2 : 0;
        if (!kind || d.r.size() < 3) continue;
        const vec2 rim(BEHIND, BEHIND);
        vec2 lo, hi;
        bounds(d.r, lo, hi);
        ter.each(lo - rim, hi + rim, [&](vec2 p, float& h) {
            const size_t q = size_t(&h - ter.h.data());
            const bool in = inside(d.r, p);
            if (built[q] || streets[q] || (!in && paved[q])) return;
            const float out = in ? 0 : distToRing(d.r, p);
            Plane k;
            if (out > BEHIND || !planeOf(seen, paved, q, kind, k)) return;
            if (in && paved[q] & SURE && std::fabs(seen[q] - k.z) > .3f) return;
            h = in ? k.z : lerp(k.z, h, smoothst(1, BEHIND, out));
        });
    }
    const std::vector<float> now = ter.h;
    std::vector<uint8_t> mine(now.size(), 0);
    std::vector<const Drawn*> lanes;
    for (auto& d : drawn)
        if (d.kind == "lane" && d.r.size() > 2) lanes.push_back(&d);
    for (const bool plants : {true, false})
        for (auto& d : drawn) {
            if (d.r.size() < 3 ||
                (plants ? d.kind != "lilies" : d.kind != "pavement" && d.kind != "bed" && !d.f->is("raised", "1")))
                continue;
            const vec2 rim(BEHIND, BEHIND);
            vec2 lo, hi;
            bounds(d.r, lo, hi);
            std::vector<const Drawn*> near;
            for (const Drawn* l : lanes) {
                vec2 a, b;
                bounds(l->r, a, b);
                if (a.x < hi.x + REACH && b.x > lo.x - REACH && a.y < hi.y + REACH && b.y > lo.y - REACH)
                    near.push_back(l);
            }
            std::vector<const Road*> ways;  // streets of the map that run past
            for (auto& r : roads)
                if (drivable(r.cls) && !r.bridge && r.lo.x < hi.x + REACH + 6 && r.hi.x > lo.x - REACH - 6 &&
                    r.lo.y < hi.y + REACH + 6 && r.hi.y > lo.y - REACH - 6)
                    ways.push_back(&r);
            ter.each(lo - rim, hi + rim, [&](vec2 p, float& h) {
                const size_t q = size_t(&h - ter.h.data());
                const bool in = inside(d.r, p);
                if (built[q] || (plants && (under[q] > 0 || !in))) return;
                const float out = in ? 0 : distToRing(d.r, p);
                if (!in && (out > BEHIND || paved[q] || mine[q])) return;
                float best = REACH;  // the nearest kerb
                vec2 foot, lane;
                for (const Drawn* l : near)
                    for (size_t i = 0; i < l->r.size(); i++) {
                        const vec2 a = l->r[i], b = l->r[(i + 1) % l->r.size()];
                        float t;
                        const float away = distToSegment(p, a, b, &t);
                        if (away >= best || length(b - a) < .02f) continue;
                        const vec2 at = mix(a, b, t), n = perpL(normalize(b - a)) * (signedArea(l->r) > 0 ? .9f : -.9f);
                        if (inside(l->r, at + n)) best = away, foot = at, lane = at + n;
                    }
                for (const Road* r : ways)
                    for (size_t i = 0; i + 1 < r->v.size(); i++) {
                        float t;
                        const vec2 a = rv[size_t(r->v[i])].p, b = rv[size_t(r->v[i + 1])].p;
                        const float away = distToSegment(p, a, b, &t) - r->hw;
                        if (away >= best || away < -.5f || length(b - a) < .02f) continue;
                        const vec2 mid = mix(a, b, t), n = normalize(p - mid);
                        best = std::max(away, 0.f), foot = mid + n * r->hw, lane = mid + n * std::max(0.f, r->hw - .9f);
                    }
                float kerb = 0;  // its height, from the points of the carriageway
                if (best < REACH) {
                    const float x = clampv((lane.x + Terrain::HALF) / Terrain::CELL, 0.f, N - 1.001f),
                                y = clampv((lane.y + Terrain::HALF) / Terrain::CELL, 0.f, N - 1.001f);
                    const size_t c = size_t(y) * N + size_t(x);
                    const float u = x - std::floor(x), v = y - std::floor(y);
                    float all = 0;
                    for (int k = 0; k < 4; k++) {
                        const size_t o = c + size_t(k & 1) + size_t(k >> 1) * N;
                        const float g = ((k & 1 ? u : 1 - u) * (k >> 1 ? v : 1 - v) + 1e-3f) *
                                        ((paved[o] & KIND) == 1 ? 1.f : 1e-3f);
                        kerb += g * now[o], all += g;
                    }
                    kerb = kerb / all + KERB;
                }
                if (plants) {
                    if (best < REACH) h = std::min(h, kerb + .02f * best);
                    return;
                }
                float z;
                Plane k;
                if (planeOf(seen, paved, q, 2, k)) {
                    z = k.z;
                    if (in && paved[q] & SURE && std::fabs(seen[q] - z) > .3f) z = seen[q];  // a ramp or a step
                    else if (best < REACH) {
                        // The kerb of the model has one height, that of the survey differs by some centimetres: the
                        // pavement comes to what was surveyed within a few steps.
                        const vec2 to = (foot - p) / Terrain::CELL;
                        const float more = clampv(kerb - k.z - dot(k.slope, to), -.15f, .15f);
                        z += more * (1 - smoothst(1.5f, REACH, best));
                    }
                } else if (best < 6) z = kerb + .012f * best;
                else if (in) z = h + under[q];
                else return;
                if (in) {
                    h = z - KERB, under[q] = KERB, mine[q] = 1;
                } else {  // what begins behind the paving begins at its height
                    const float low = KERB * (1 - smoothst(.5f, 1.8f, out));
                    h = lerp(z - low, h, smoothst(1, BEHIND, out));
                }
            });
        }
    std::vector<float> top(now.size());
    for (size_t q = 0; q < top.size(); q++) top[q] = ter.h[q] + under[q];
    evenOut(top, paved, [&](size_t q) { return mine[q] ? .7f : 0.f; }, ter.h);
}
// Low buildings between two blocks are ground to the survey, and so are terraces inside a house. Under a house nobody
// sees the ground, but its slope would come out from below the walls: it goes on there as it lies before them. What was
// surveyed within a step of a wall is half the wall.
void World::clearHouses() {
    std::vector<uint8_t> in = underHouses(.9f);
    std::vector<size_t> open;
    for (size_t q = 0; q < in.size(); q++)
        if (in[q]) open.push_back(q);
    for (int ring = 0; ring < 80 && !open.empty(); ring++) {
        std::vector<std::pair<size_t, float>> now;
        std::vector<size_t> later;
        for (const size_t q : open) {
            const int i0 = int(q % N), j0 = int(q / N);
            Plane k;
            bool beside = false;
            for (int y = -2; y <= 2; y++)
                for (int x = -2; x <= 2; x++) {
                    if (i0 + x < 0 || j0 + y < 0 || i0 + x >= N || j0 + y >= N) continue;
                    const size_t o = size_t(j0 + y) * N + size_t(i0 + x);
                    if (in[o]) continue;
                    beside |= std::abs(x) < 2 && std::abs(y) < 2;
                    k.add(x, y, double(ter.h[o]), std::exp(-double(x * x + y * y) * .8));
                }
            if (!beside) {
                later.push_back(q);
                continue;
            }
            k.solve(ring ? 9 : .6);
            now.push_back({q, k.z});
        }
        for (auto& [q, z] : now) ter.h[q] = z, in[q] = 0;
        open.swap(later);
    }
    // Lorries, sheds and hedges that the survey took for earth: a point never stands out of all that lies round it.
    for (auto& [p, z] : highPoints(.8f)) {
        const int i = int((p.x + Terrain::HALF) / Terrain::CELL + .5f),
                  j = int((p.y + Terrain::HALF) / Terrain::CELL + .5f);
        ter.h[size_t(j) * N + size_t(i)] = z + .2f;
    }
}
std::vector<std::pair<vec2, float>> World::highPoints(float much) const {
    const std::vector<uint8_t> in = underHouses();
    std::vector<std::pair<vec2, float>> out;
    for (int j = 1; j + 1 < N; j++)
        for (int i = 1; i + 1 < N; i++) {
            const size_t q = size_t(j) * N + size_t(i);
            if (in[q] || length(ter.pos(i, j)) > 900) continue;
            std::vector<float> z;
            for (int y = -1; y <= 1; y++)
                for (int x = -1; x <= 1; x++)
                    if (const size_t o = size_t(j + y) * N + size_t(i + x); (x || y) && !in[o]) z.push_back(ter.h[o]);
            if (z.size() < 3) continue;
            std::sort(z.begin(), z.end(), std::greater<float>());
            if (ter.h[q] > z[1] + much) out.push_back({ter.pos(i, j), z[1]});
        }
    return out;
}
// The usual height inside an outline, more than `rim` metres from its edge: walls and beds there do not count.
float World::levelOf(const Ring& r, float rim, const std::function<bool(vec2)>& counts) const {
    vec2 lo, hi;
    bounds(r, lo, hi);
    std::vector<float> z;
    for (float y = lo.y; y <= hi.y; y += 1.25f)
        for (float x = lo.x; x <= hi.x; x += 1.25f)
            if (const vec2 p(x, y); inside(r, p) && distToRing(r, p) > rim && (!counts || counts(p)))
                z.push_back(bare(p));
    if (z.empty()) return bare(centroid(r));
    std::nth_element(z.begin(), z.begin() + long(z.size() / 2), z.end());
    return z[z.size() / 2];
}
// At the foot of the walls that hold a terrace the survey blurs above and below. There the ground is as low as some
// steps away from the wall; and so it is just behind the wall, below the paving of the terrace.
void World::standFree(const Ring& r, float wide) {
    vec2 lo, hi;
    bounds(r, lo, hi);
    std::vector<std::pair<size_t, float>> lower;
    ter.each(lo - vec2(wide, wide), hi + vec2(wide, wide), [&](vec2 p, float& h) {
        const bool in = inside(r, p);
        float best = in ? 1.5f * Terrain::CELL : wide;
        vec2 out;
        for (size_t i = 0; i < r.size(); i++) {
            float t;
            const vec2 a = r[i], b = r[(i + 1) % r.size()];
            const float d = distToSegment(p, a, b, &t);
            if (d >= best || length(b - a) < .1f) continue;
            const vec2 foot = mix(a, b, t);
            best = d, out = foot + (in || d < .1f ? perpR(normalize(b - a)) : (p - foot) * (1 / d)) * wide;
        }
        if (out.x == 0 && out.y == 0) return;
        if (const float z = ter.at(out); z < h) lower.push_back({size_t(&h - ter.h.data()), z});
    });
    for (auto& [q, z] : lower) ter.h[q] = z;
}
// Where a bank, a wall and a house stand close together, the survey runs from one to the other. "ground" tells the
// height at each corner of such a yard; between them it goes on evenly. `street`: points that lie under a carriageway.
void World::layGround(const std::vector<uint8_t>& street) {
    for (auto& d : drawn) {
        if (d.kind != "ground" || d.r.size() < 3) continue;
        std::vector<float> z;
        for (auto& w : words(d.f->get("heights"), ' ')) z.push_back(std::strtof(w.c_str(), nullptr));
        if (z.size() != d.r.size()) continue;
        const float reach = d.f->num("reach", 2.6f);
        vec2 lo, hi;
        bounds(d.r, lo, hi);
        const vec2 far(2 * reach, 2 * reach);
        ter.each(lo - far, hi + far, [&](vec2 p, float& h) {
            const size_t N = d.r.size();
            const bool in = inside(d.r, p);
            if (!in && street[size_t(&h - ter.h.data())]) return;
            float away = 0;
            if (!in) {  // the nearest place inside
                away = 1e9f;
                vec2 foot;
                for (size_t i = 0; i < N; i++) {
                    float t;
                    const vec2 a = d.r[i], b = d.r[(i + 1) % N];
                    if (const float q = distToSegment(p, a, b, &t); q < away) away = q, foot = mix(a, b, t);
                }
                if (away > 2 * reach) return;
                p = foot;
            }
            double sum = 0, all = 0;  // mean value coordinates
            for (size_t i = 0; i < N; i++) {
                const vec2 a = d.r[(i + N - 1) % N] - p, b = d.r[i] - p, c = d.r[(i + 1) % N] - p;
                const double l = length(b);
                if (l < .02) {
                    sum = z[i], all = 1;
                    break;
                }
                const auto half = [](vec2 q, vec2 w) {
                    return std::tan(std::atan2(double(cross(q, w)), double(dot(q, w))) / 2);
                };
                const double w = (half(a, b) + half(b, c)) / l;
                sum += w * double(z[i]), all += w;
            }
            const float now = float(sum / all);
            if (std::isfinite(now)) h = lerp(now, h, smoothst(reach, 2 * reach, away));
        });
    }
}

}  // namespace vv
