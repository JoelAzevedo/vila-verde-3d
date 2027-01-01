#include "hidden.h"
#include "facade.h"

namespace vv {

const float Hidden::RING[RINGS] = {8, 12, 17, 24, 33, 45, 60, 80, 105, 140, 185, 245};

// How high above its foot a building is closed on all sides, 0 where one can look through it.
static float closed(const World& w, const Building& b) {
    if (b.landmark) {
        switch (b.landmark) {
            case LM_LIBRARY:
            case LM_COURT:
            case LM_MANOR:
            case LM_ACADEMY: return 5;
            case LM_NEWCHURCH:
            case LM_OLDCHURCH:
            case LM_CHAPEL: return 4;
            case LM_FIRE_HALL:
            case LM_FIRE_NEW:
            case LM_AVENUE_WHITE:
            case LM_ARTISANS:
            case LM_BANK: return 5;
            default: return 0;
        }
    }
    switch (b.kind) {
        case BK::House:
        case BK::Row:
        case BK::Apartment:
        case BK::Market:
        case BK::Industrial:
        case BK::Public:
        case BK::School:
        case BK::Hall: break;
        default: return 0;
    }
    // a storey in the air, or a ground floor with an open corner: one looks through below
    if (b.notes.count("arcade") || b.notes.count("under") || b.notes.count("over") || openBelow(b)) return 0;
    const float h = b.eave() - b.base;
    return std::min(h * .72f, h - 1.f);
}

void Hidden::build(const World& w) {
    houses.clear();
    squares.assign(size_t(SIDE) * SIDE, {});
    for (auto& b : w.buildings) {
        const float h = closed(w, b);
        if (h < 1.9f || b.fp.size() < 3) continue;
        House o{b.fp, {}, b.c, 0, b.base + h};
        for (vec2 p : o.r) o.rad = std::max(o.rad, length(p - o.c));
        const int i = clampv(int((o.c.x + MODEL_RADIUS + SQUARE) / SQUARE), 0, SIDE - 1),
                  j = clampv(int((o.c.y + MODEL_RADIUS + SQUARE) / SQUARE), 0, SIDE - 1);
        squares[size_t(j) * SIDE + size_t(i)].push_back(int(houses.size()));
        houses.push_back(std::move(o));
    }
    parallel(int(houses.size()), [&](int n) {
        House& o = houses[size_t(n)];
        o.joined.assign(o.r.size(), 0);
        const int i0 = clampv(int((o.c.x + MODEL_RADIUS + SQUARE) / SQUARE), 0, SIDE - 1),
                  j0 = clampv(int((o.c.y + MODEL_RADIUS + SQUARE) / SQUARE), 0, SIDE - 1);
        for (int j = std::max(0, j0 - 2); j <= std::min(SIDE - 1, j0 + 2); j++)
            for (int i = std::max(0, i0 - 2); i <= std::min(SIDE - 1, i0 + 2); i++)
                for (int k : squares[size_t(j) * SIDE + size_t(i)]) {
                    const House& q = houses[size_t(k)];
                    if (k == n || length(q.c - o.c) > q.rad + o.rad + 1) continue;
                    for (size_t c = 0; c < o.r.size(); c++)
                        for (size_t e = 0; e < q.r.size() && !o.joined[c]; e++)
                            if (distToSegment(o.r[c], q.r[e], q.r[(e + 1) % q.r.size()]) < .3f) o.joined[c] = 1;
                }
    });
    dirs.resize(DIRS);
    for (int k = 0; k < DIRS; k++) {
        const float t = 2 * PI * float(k) / float(DIRS);
        dirs[size_t(k)] = {std::cos(t), std::sin(t)};
    }
    slope.assign(size_t(DIRS) * RINGS, -1e9f);
    at = {0, -1e9f, 0};
}

void Hidden::look(vec3 eye, float height) {
    if (houses.empty() || length(eye - at) < 1e-4f) return;
    at = eye;
    any = on && height < 60;
    if (!any) return;
    std::fill(slope.begin(), slope.end(), -1e9f);
    const vec2 me = toMap(eye);
    constexpr float STEP = 2 * PI / DIRS, DEEP = 1.5f;  // a door may lie so far behind the front
    const int i0 = int(std::floor((me.x + MODEL_RADIUS + SQUARE) / SQUARE)),
              j0 = int(std::floor((me.y + MODEL_RADIUS + SQUARE) / SQUARE)), n = int(REACH / SQUARE) + 1;
    std::vector<float> turn;
    for (int j = std::max(0, j0 - n); j <= std::min(SIDE - 1, j0 + n); j++)
        for (int i = std::max(0, i0 - n); i <= std::min(SIDE - 1, i0 + n); i++)
            for (int k : squares[size_t(j) * SIDE + size_t(i)]) {
                const House& o = houses[size_t(k)];
                const float away = length(o.c - me), up = o.top - eye.y;
                if (away - o.rad > REACH || (up < 0 && up / std::max(away - o.rad, .1f) < -.5f)) continue;
                if (away < o.rad + .5f && inside(o.r, me)) continue;
                // the corners as turns, each next to the one before
                const size_t m = o.r.size();
                turn.resize(m + 1);
                float lo = 1e9f, hi = -1e9f;
                size_t first = 0, last = 0;
                for (size_t c = 0; c <= m; c++) {
                    const vec2 d = o.r[c % m] - me;
                    float t = std::atan2(d.y, d.x);
                    if (c) t = turn[c - 1] + std::remainder(t - turn[c - 1], 2 * PI);
                    turn[c] = t;
                    if (c == m) break;
                    if (t < lo) lo = t, first = c;
                    if (t > hi) hi = t, last = c;
                }
                if (std::fabs(turn[m] - turn[0]) > 1 || hi - lo > PI) continue;  // all round: we stand in it
                // an end that no other house goes on from counts as a little shorter
                const float cutLo = o.joined[first] ? 0 : std::min(.5f, .8f / std::max(length(o.r[first] - me), .5f)),
                            cutHi = o.joined[last] ? 0 : std::min(.5f, .8f / std::max(length(o.r[last] - me), .5f));
                const int from = int(std::ceil((lo + cutLo) / STEP)), to = int(std::floor((hi - cutHi) / STEP));
                if (to < from) continue;
                for (int r = from; r <= to; r++) ahead[r & (DIRS - 1)] = 1e9f, behind[r & (DIRS - 1)] = -1;
                for (size_t c = 0; c < m; c++) {
                    const vec2 a = o.r[c] - me, e = o.r[(c + 1) % m] - o.r[c];
                    const float t0 = std::min(turn[c], turn[c + 1]), t1 = std::max(turn[c], turn[c + 1]),
                                area = cross(a, e);
                    const int r0 = std::max(from, int(std::ceil(t0 / STEP))),
                              r1 = std::min(to, int(std::floor(t1 / STEP)));
                    for (int r = r0; r <= r1; r++) {
                        const size_t q = size_t(r & (DIRS - 1));
                        const float x = cross(dirs[q], e);
                        if (std::fabs(x) < 1e-6f) continue;
                        const float d = area / x;
                        ahead[q] = std::min(ahead[q], d);
                        behind[q] = std::max(behind[q], d);
                    }
                }
                for (int r = from; r <= to; r++) {
                    const size_t q = size_t(r & (DIRS - 1));
                    if (behind[q] <= 0) continue;
                    const float d = up > 0 ? ahead[q] + DEEP : behind[q], s = up / std::max(d, .2f);
                    size_t g = 0;
                    while (g < RINGS && RING[g] < d) g++;
                    if (g == RINGS) continue;
                    float& v = slope[g * DIRS + q];
                    v = std::max(v, s);
                }
            }
    for (size_t g = 1; g < RINGS; g++)
        for (size_t q = 0; q < DIRS; q++)
            slope[g * DIRS + q] = std::max(slope[g * DIRS + q], slope[(g - 1) * DIRS + q]);
}

bool Hidden::covered(float turn, float half, float near, float rise) const {
    constexpr float STEP = 2 * PI / DIRS;
    int g = RINGS - 1;
    while (g >= 0 && RING[g] > near) g--;
    if (g < 0) return false;
    const float* s = &slope[size_t(g) * DIRS];
    const int from = int(std::floor((turn - half) / STEP)), to = int(std::ceil((turn + half) / STEP));
    for (int r = from; r <= to; r++)
        if (s[r & (DIRS - 1)] < rise) return false;
    return true;
}
bool Hidden::post(vec2 p, float r, float top) const {
    if (!any) return false;
    const vec2 d = p - toMap(at);
    const float l = length(d);
    if (l < r + RING[0]) return false;
    const float up = top - at.y;
    return covered(std::atan2(d.y, d.x), std::asin(r / l), l - r, up > 0 ? up / (l - r) : up / (l + r));
}
bool Hidden::box(vec2 lo, vec2 hi, float top) const {
    if (!any) return false;
    const vec2 me = toMap(at), c = (lo + hi) / 2, near(clampv(me.x, lo.x, hi.x), clampv(me.y, lo.y, hi.y));
    const float l = length(near - me);
    if (l < RING[0]) return false;
    const float mid = std::atan2(c.y - me.y, c.x - me.x);
    float half = 0, far = 0;
    for (vec2 q : {lo, hi, vec2(lo.x, hi.y), vec2(hi.x, lo.y)}) {
        half = std::max(half, std::fabs(std::remainder(std::atan2(q.y - me.y, q.x - me.x) - mid, 2 * PI)));
        far = std::max(far, length(q - me));
    }
    const float up = top - at.y;
    return covered(mid, half, l, up > 0 ? up / l : up / far);
}

}  // namespace vv
