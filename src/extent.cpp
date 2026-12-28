// Where the model ends, and how high the ground lies: measured by satellites, and by surveyors in the town.
#include <sstream>

#include "world.h"

namespace vv {

bool World::meets(const Ring& r) {
    for (size_t i = 0; i < r.size(); i++)
        if (distToSegment({0, 0}, r[i], r[(i + 1) % r.size()]) < MODEL_RADIUS) return true;
    return r.size() > 2 && inside(r, {0, 0});
}

float World::land(vec2 p) const { return length(p) < MODEL_RADIUS - 5 ? ter.at(p) : seenFromSpace(p); }
float World::seenFromSpace(vec2 p) const {
    double lat, lon;
    proj.toGeo(p, lat, lon);
    for (const Dem& d : relief)
        if (d.holds(lat, lon)) return d.sample(lat, lon) + shift;
    return relief.back().sample(lat, lon) + shift;
}
// Every second point is looked up, the others lie between: the satellites measured the ground much more coarsely.
void World::readRelief() {
    constexpr int N = Terrain::N;
    ter.h.assign(size_t(N) * N, 0);
    for (int j = 0; j < N; j += 2)
        for (int i = 0; i < N; i += 2) ter.H(i, j) = seenFromSpace(ter.pos(i, j));
    for (int j = 0; j < N; j++)
        for (int i = j & 1 ? 0 : 1; i < N; i += j & 1 ? 1 : 2) {
            const int u = i & 1, v = j & 1;  // along the lines and the diagonal of the wider grid, as in Terrain::widen
            ter.H(i, j) = (ter.H(i - u, j - v) + ter.H(i + u, j + v)) / 2;
        }
}

// The satellites saw the ground every 25 m, with what stands on it, and are some metres off, on a hill by up to twenty.
// The map of the council has a height about every eighty metres. How far the satellites are off at each of these is
// spread over the ground between them, so that a hill keeps the shape that they saw and gets its true height (kriging,
// with a covariance that falls to a tenth within 230 m). `more` is added to it.
template <class F>
static void spread(Terrain& ter, const std::vector<vec2>& at, const std::vector<float>& miss, size_t sure, F&& more) {
    const size_t n = at.size();
    constexpr float RANGE = 60, STEP = 12.5f, REACH = 480;
    auto alike = [](float d) { return (1 + d / RANGE) * std::exp(-d / RANGE); };
    // Cholesky; the small number on the diagonal allows for heights that are given to half a metre. The first `sure`
    // points are known better.
    std::vector<double> m(n * n), w(miss.begin(), miss.end());
    for (size_t j = 0; j < n; j++) {
        for (size_t i = 0; i <= j; i++) {
            double s = double(alike(length(at[i] - at[j]))) + (i != j ? 0 : i < sure ? .004 : .02);
            for (size_t k = 0; k < i; k++) s -= m[j * n + k] * m[i * n + k];
            m[j * n + i] = i == j ? std::sqrt(s) : s / m[i * n + i];
        }
        for (size_t k = 0; k < j; k++) w[j] -= m[j * n + k] * w[k];
        w[j] /= m[j * n + j];
    }
    for (size_t j = n; j--;) {
        w[j] /= m[j * n + j];
        for (size_t k = 0; k < j; k++) w[k] -= m[j * n + k] * w[j];
    }
    vec2 lo = at[0], hi = lo;
    for (vec2 p : at) lo = {std::min(lo.x, p.x), std::min(lo.y, p.y)}, hi = {std::max(hi.x, p.x), std::max(hi.y, p.y)};
    lo = lo - vec2(REACH, REACH), hi = hi + vec2(REACH, REACH);
    const int W = int((hi.x - lo.x) / STEP) + 2, H = int((hi.y - lo.y) / STEP) + 2;
    std::vector<float> field(size_t(W) * size_t(H));
    inBands(H, [&](int from, int to) {
        for (int j = from; j < to; j++)
            for (int i = 0; i < W; i++) {
                const vec2 p = lo + vec2(float(i), float(j)) * STEP;
                double s = 0;
                for (size_t k = 0; k < n; k++)
                    if (const vec2 o = at[k] - p; dot(o, o) < REACH * REACH) s += w[k] * double(alike(length(o)));
                field[size_t(j) * size_t(W) + size_t(i)] = float(s) + more(p);
            }
    });
    ter.eachAtOnce(lo, hi - vec2(STEP, STEP), [&](vec2 p, float& ground) {
        const float u = (p.x - lo.x) / STEP, v = (p.y - lo.y) / STEP;
        const int i = int(u), j = int(v);
        if (u < 0 || v < 0 || i + 1 >= W || j + 1 >= H) return;
        const float* f = &field[size_t(j) * size_t(W) + size_t(i)];
        ground += lerp(lerp(f[0], f[1], u - float(i)), lerp(f[W], f[W + 1], u - float(i)), v - float(j));
    });
}

// Surveyors measured points about 12 m apart in the middle of the town. Where such points are near, a small plane is
// laid through those round each spot of the grid.
void World::trustSurvey() {
    using Point = Height;
    std::vector<Point>& all = measured;
    all.clear();
    std::vector<Point> late,
        close,  // judged on street pictures; those of this list move only the metres round them
        wider,  // of the council's map, where nothing else has been measured, and along streets between its points
        last;   // like `close`, for places in the wider circle
    std::istringstream text(surveyed);
    for (std::string row; std::getline(text, row);) {
        double lon, lat, h;
        int scale;
        if (std::sscanf(row.c_str(), "%lf,%lf,%lf,%d", &lon, &lat, &h, &scale) == 4)
            (scale == 5001    ? late
             : scale == 5002  ? close
             : scale == 10003 ? last
             : scale > 10000  ? wider
                              : all)
                .push_back({proj.toMap(lat, lon), float(h), scale <= 1000, scale / 10 == 500, scale == 10002});
    }
    if (all.empty()) return;
    // how far the satellite is off on the whole, so that both meet without a step
    float off = 0;
    for (auto* some : {&all, &wider})
        for (auto& q : *some) off += (q.h - ter.at(q.p)) / float(all.size() + wider.size());
    for (float& h : ter.h) h += off;
    shift = off;
    constexpr float BOX = 40, FAR = 150;  // beyond FAR metres from every point the satellite is all there is
    auto box = [](float v) { return int(std::floor(v / BOX)); };
    vec2 from = all[0].p, to = from;
    for (auto& q : all) {
        from = {std::min(from.x, q.p.x), std::min(from.y, q.p.y)};
        to = {std::max(to.x, q.p.x), std::max(to.y, q.p.y)};
    }
    // the points sorted by the box they lie in, and where each box begins
    const int I = box(from.x), J = box(from.y), W = box(to.x) - I + 1, D = box(to.y) - J + 1;
    auto boxOf = [&](const Point& q) { return size_t(box(q.p.y) - J) * size_t(W) + size_t(box(q.p.x) - I); };
    std::vector<size_t> first(size_t(W) * size_t(D) + 1, 0);
    for (auto& q : all) first[boxOf(q) + 1]++;
    for (size_t k = 1; k < first.size(); k++) first[k] += first[k - 1];
    std::vector<Point> sorted(all.size());
    {
        std::vector<size_t> at = first;
        for (auto& q : all) sorted[at[boxOf(q)]++] = q;
    }
    // calls f for every point less than r away
    auto around = [&](vec2 p, float r, auto&& f) {
        const int i0 = std::max(box(p.x - r) - I, 0), i1 = std::min(box(p.x + r) - I, W - 1);
        for (int j = std::max(box(p.y - r) - J, 0); j <= std::min(box(p.y + r) - J, D - 1) && i0 <= i1; j++)
            for (size_t k = first[size_t(j) * size_t(W) + size_t(i0)];
                 k < first[size_t(j) * size_t(W) + size_t(i1) + 1]; k++)
                if (const float d = length(sorted[k].p - p); d < r) f(sorted[k], d);
    };
    auto toNearest = [&](vec2 p) {  // FAR if there is none
        float d = FAR;
        for (float r = BOX; d == FAR; r = std::min(FAR, r * 2)) {
            around(p, r, [&](const Point&, float o) { d = std::min(d, o); });
            if (r >= FAR) break;
        }
        return d;
    };
    ter.eachAtOnce(from - vec2(FAR, FAR), to + vec2(FAR, FAR), [&](vec2 p, float& ground) {
        const float nearest = toNearest(p);
        if (nearest >= FAR) return;
        // least squares for h = a + b x + c y: close points count most, and the plane is flatter the farther it is
        // from anything measured
        const float reach = 42 + 2 * nearest;
        double s = 0, sx = 0, sy = 0, sxx = 0, syy = 0, sxy = 0, sh = 0, sxh = 0, syh = 0;
        around(p, reach, [&](const Point& q, float d) {
            const vec2 o = q.p - p;
            const float t = d / reach;
            double w = std::pow(1 - t * t, 2) / (d * d + 9) * (q.fine ? 1. : .35);
            if (q.close) w += .9 * std::exp(-d * d / 7.);
            s += w, sx += w * o.x, sy += w * o.y, sxx += w * o.x * o.x, syy += w * o.y * o.y, sxy += w * o.x * o.y;
            sh += w * q.h, sxh += w * o.x * q.h, syh += w * o.y * q.h;
        });
        const double mx = sx / s, my = sy / s, mh = sh / s, hold = s * (30 + 2. * nearest * nearest),
                     cxx = sxx - s * mx * mx + hold, cyy = syy - s * my * my + hold, cxy = sxy - s * mx * my,
                     cxh = sxh - s * mx * mh, cyh = syh - s * my * mh, det = cxx * cyy - cxy * cxy;
        const double b = (cxh * cyy - cyh * cxy) / det, c = (cyh * cxx - cxh * cxy) / det;
        ground = lerp(ground, float(mh - b * mx - c * my), smoothst(FAR, 60, nearest));
    });
    // Pictures show some places higher or lower than all this makes them. Such a place is moved as a whole, and what
    // lies more than fifteen metres away stays as it is; or, where a pavement climbs to the doors beside a street that
    // does not, only what lies within four.
    auto move = [&](const std::vector<Point>& at, float wide, float hold, float reach) {
        if (at.empty()) return;
        std::vector<float> miss(at.size());
        vec2 lo = at[0].p, hi = lo;
        for (size_t k = 0; k < at.size(); k++) {
            const vec2 q = at[k].p;
            miss[k] = at[k].h - ter.at(q);
            lo = {std::min(lo.x, q.x), std::min(lo.y, q.y)}, hi = {std::max(hi.x, q.x), std::max(hi.y, q.y)};
        }
        ter.eachAtOnce(lo - vec2(reach, reach), hi + vec2(reach, reach), [&](vec2 p, float& ground) {
            float s = hold, sum = 0;
            for (size_t k = 0; k < at.size(); k++) {
                const vec2 o = at[k].p - p;
                const float d2 = dot(o, o), w = d2 < reach * reach ? std::exp(-d2 / wide) : 0.f;
                s += w, sum += w * miss[k];
            }
            ground += sum / s;
        });
    };
    move(late, 40, .08f, 20);
    for (int k = 0; k < 2; k++) move(close, 3.2f, .03f, 6);
    all.insert(all.end(), late.begin(), late.end());
    if (wider.empty()) return;
    // The rest of the circle. Away from everything measured so far, what the satellites saw loses the bumps that houses
    // and trees make in it; then the heights of the wider circle correct it, and what has been measured stays.
    Dem calm = relief[0];
    calm.soften(40);
    auto calmer = [&](vec2 p) {
        const float seen = smoothst(FAR, 60, toNearest(p));
        double lat, lon;
        proj.toGeo(p, lat, lon);
        return seen < 1 && calm.holds(lat, lon) ? (calm.sample(lat, lon) - relief[0].sample(lat, lon)) * (1 - seen) : 0;
    };
    std::vector<vec2> at;
    std::vector<float> miss;
    std::stable_partition(wider.begin(), wider.end(), [](const Point& q) { return q.sure; });
    const size_t sure = size_t(std::count_if(wider.begin(), wider.end(), [](const Point& q) { return q.sure; }));
    for (auto& q : wider) at.push_back(q.p), miss.push_back(q.h - ter.at(q.p) - calmer(q.p));
    for (float apart : {10.f, 35.f})
        for (auto& q : all) {
            if ((apart > 20) == (!q.fine && !q.close)) continue;
            bool alone = true;
            for (vec2 p : at) alone &= length(p - q.p) > apart;
            if (alone) at.push_back(q.p), miss.push_back(0);
        }
    spread(ter, at, miss, sure, calmer);
    for (int k = 0; k < 2; k++) move(last, 3.2f, .03f, 6);
    all.insert(all.end(), wider.begin(), wider.end());
    all.insert(all.end(), last.begin(), last.end());
}

}  // namespace vv
