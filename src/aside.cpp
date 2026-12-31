// Streets are to stay free. Trees, lamps, signs and parked cars come from the map, from the aerial photo and from
// street pictures, and each of these may be a step off the others: whatever would stand on a carriageway goes to the
// nearest place beside it, and is left out where there is none.
#include "cars.h"
#include "world.h"

namespace vv {

// How much room a thing takes at its foot, metres round its middle; 0 for what never stands beside a street.
static float girth(IT t, float s) {
    if (t == I_AVENUE) return .42f * s;
    if (t == I_SHRUB) return std::min(.5f, .4f * s);
    if (t < I_TREES) return clampv(.24f * s, .14f, .4f);
    switch (t) {
        case I_LAMP:
        case I_LAMP2:
        case I_LAMP3:
        case I_GLOBE:
        case I_ZEBRA:
        case I_ZEBRALAMP:
        case I_YIELD: return .12f;
        case I_POLE:
        case I_POST:
        case I_POSTLAMP: return .2f;
        case I_LITTER: return .25f;
        case I_BENCH: return .5f;
        case I_BUSSTOP:
        case I_TERRACE: return .8f;
        case I_BINS:
        case I_MAST:
        case I_TOWER: return 1;
        default: return 0;
    }
}

// The stretch of a street that runs closest to a place; whoever is beyond its end is not beside it.
bool World::streetBy(vec2 p, float reach, const Road& r, Beside& o) const {
    if (r.cls > RC::Living || p.x < r.lo.x - reach || p.x > r.hi.x + reach || p.y < r.lo.y - reach ||
        p.y > r.hi.y + reach)
        return false;
    o.off = reach;
    bool some = false;
    for (size_t i = 0; i + 1 < r.v.size(); i++) {
        const vec2 a = rv[size_t(r.v[i])].p, b = rv[size_t(r.v[i + 1])].p;
        float t = 0;
        const float d = distToSegment(p, a, b, &t);
        if (d >= o.off || length(b - a) < .01f) continue;
        const vec2 u = normalize(b - a);
        const bool beyond = (t <= 0 && !i && dot(p - a, u) < -.3f) ||
                            (t >= 1 && i + 2 == r.v.size() && dot(p - b, u) > .3f);
        o.off = d, o.u = u, o.half = lerp(r.w[i], r.w[i + 1], t), some = !beyond;
        o.out = d > .3f ? (p - mix(a, b, t)) / d : vec2();
    }
    return some;
}

// Moves a thing off the streets, as little as that takes. False where it stands in the way of those who drive and there
// is no place beside the street. What stands between the bays of a row of cars is not in the way.
bool World::aside(IT t, float s, vec2& p) const {
    const float r = girth(t, s);
    if (r <= 0 || lanes.empty()) return true;
    auto clear = [&](vec2 q) {
        if (lanes.at(q)) return false;
        for (int k = 0; k < 12; k++)
            if (lanes.at(q + vec2(std::cos(float(k) * PI / 6), std::sin(float(k) * PI / 6)) * r)) return false;
        return true;
    };
    if (clear(p)) return true;
    bool inWay = false;
    for (auto& q : roads)
        if (Beside o; streetBy(p, 9, q, o)) inWay |= o.off < o.half + r - .1f;
    const float most = inWay ? 2.8f : .9f;
    for (float far = .1f; far <= most; far += .1f)
        for (int k = 0; k < 24; k++) {
            const vec2 q = p + vec2(std::cos(float(k) * PI / 12), std::sin(float(k) * PI / 12)) * far;
            if (!clear(q) || (occ.get(q) & OC_BUILD)) continue;
            p = q;
            return true;
        }
    return !inWay;
}

// How far a parked car has to be set back: one that stands across a street until its nose no longer reaches into it, one
// that stands along it to the kerb. Rows of cars are read from the photo, the kerbs from the map, and the two may be a
// step or two apart.
vec2 World::setBack(const Berth& b) const {
    vec2 by;
    float most = 0;
    for (auto& r : roads) {
        Beside o;
        if (!streetBy(b.c, r.hw + b.l + 2, r, o)) continue;
        const float turned = std::fabs(cross(o.u, b.u)), wide = turned * b.l + std::fabs(dot(o.u, b.u)) * b.w,
                    in = o.half - o.off + wide;  // from the kerb to its near side
        const float go = turned > .6f ? (in > .35f && in < 3.2f ? in - .1f : 0)
                                      : (turned < .3f && in > 2 * wide + .3f && o.off > .4f ? in - 2 * wide - .12f : 0);
        if (go > most) most = go, by = o.out * go;
    }
    return by;
}

// Whether a car can be parked there: at the kerb, so that others get past it.
bool World::leavesRoom(const Berth& b) const {
    for (auto& r : roads) {
        Beside o;
        if (!streetBy(b.c, r.hw + b.l + 2, r, o)) continue;
        const float across = std::fabs(cross(o.u, b.u)) * b.l + std::fabs(dot(o.u, b.u)) * b.w;
        if (o.off - across > o.half - .1f) continue;                            // it stands beside the street
        if (o.half + o.off - across < std::min(3.f, o.half * 1.1f)) return false;  // what is left on its other side
        if (o.off + across < o.half - .7f) return false;                        // it stands away from the kerb
    }
    return true;
}

}  // namespace vv
