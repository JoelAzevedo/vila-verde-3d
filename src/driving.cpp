#include "driving.h"

namespace vv {

std::vector<vec2> Driving::discs() const {
    const CarFacts& f = carFacts(type);
    const float a = f.length / 2 - R, s = f.width / 2 - R;
    std::vector<vec2> o;
    for (float x : {1.f, .5f, 0.f, -.5f, -1.f})
        for (float y : {-1.f, 1.f}) o.push_back({a * x, s * y});
    o.push_back({a, 0});
    o.push_back({-a, 0});
    return o;
}

bool Driving::fits(const World& w, vec2 at, vec2 dir, const Others& others) const {
    const float ground = w.footAt(at);
    for (vec2 o : discs()) {
        const vec2 q = at + dir * o.x + perpR(dir) * o.y;
        const float g = w.footAt(q);
        vec2 r = q;
        if (!w.in(q, 3) || std::fabs(g - ground) > .9f || !w.solid.lines(q).clear(r, R, g + KERB) ||
            length(r - q) > .02f || (others && length(others(q, R) - q) > .02f))
            return false;
    }
    return true;
}

bool Driving::start(const World& w, vec2 near, float yaw, const Others& others) {
    struct Spot {
        float cost;
        vec2 p, d;
    };
    constexpr float FAR = 160;
    std::vector<Spot> spots;
    const vec2 look(std::sin(yaw), std::cos(yaw));
    for (const Road& r : w.roads) {
        if (r.cls > RC::Living || r.surf == Surf::Dirt || r.hw < 1.9f || r.bridge) continue;
        if (near.x < r.lo.x - FAR || near.x > r.hi.x + FAR || near.y < r.lo.y - FAR || near.y > r.hi.y + FAR) continue;
        for (size_t i = 0; i + 1 < r.v.size(); i++) {
            const vec2 a = w.rv[size_t(r.v[i])].p, b = w.rv[size_t(r.v[i + 1])].p;
            const float L = length(b - a), half = std::min(r.w[i], r.w[i + 1]);
            if (L < .5f || half < 1.6f) continue;
            const vec2 e = (b - a) / L;
            for (float t = std::min(L / 2, 2.f); t < L; t += 3)
                for (float way : {1.f, -1.f}) {
                    if (way < 0 && r.oneway) continue;
                    const vec2 u = e * way, q = a + e * t + perpR(u) * (r.oneway ? 0.f : std::min(half * .5f, 1.75f));
                    if (const float far = length(q - near); far < FAR)
                        spots.push_back({far + 7 * (1 - dot(u, look)), q, u});
                }
        }
    }
    std::sort(spots.begin(), spots.end(), [](const Spot& a, const Spot& b) { return a.cost < b.cost; });
    for (const Spot& s : spots) {
        w.solid.prepare(s.p, 6);
        if (!fits(w, s.p, s.d, others)) continue;
        p = s.p, d = s.d;
        pose = {};
        v = nodding = swaying = 0;
        stand(w, 1);
        return on = true;
    }
    return false;
}

// The body turns about its middle on its springs, the wheels stay on the street.
vec3 Driving::place(vec3 q) const {
    const vec2 o = d * q.x + perpR(d) * q.z;
    return toWorld(p + o, z + q.y - q.x * pose.nod + q.z * pose.sway + dot(lean, o));
}

Traffic::Guest Driving::guest(bool left, bool own) const {
    CarPose o = pose;
    o.driven = !left;
    if (left) o.brakes = o.back = false;
    return {on, left, own, type,       p,
            d,  v,    who, pose.wheel, carInst(toWorld(p, z + .012f), std::atan2(d.y, d.x), tint, lean, o)};
}

// The ground under the four wheels, of which tyres and springs take in `share` at a time.
void Driving::stand(const World& w, float share) {
    const CarFacts& f = carFacts(type);
    const vec2 right = perpR(d);
    const float s = f.width / 2 - .16f, L = f.front - f.rear;
    auto at = [&](float a, float o) { return w.footAt(p + d * a + right * o); };
    const float fl = at(f.front, -s), fr = at(f.front, s), rl = at(f.rear, -s), rr = at(f.rear, s),
                ahead = (fl + fr - rl - rr) / 2 / L, beside = (fr + rr - fl - rl) / 4 / s,
                mid = (fl + fr + rl + rr) / 4 - ahead * (f.front + f.rear) / 2;
    z += (mid - z) * share;
    lean += (d * ahead + right * beside - lean) * share;
}

void Driving::step(const World& w, const Wish& k, float dt, const Others& others) {
    const int n = std::max(1, int(std::ceil(dt * 90)));
    for (int i = 0; i < n; i++) tick(w, k, dt / float(n), others);
}

void Driving::tick(const World& w, const Wish& k, float h, const Others& others) {
    const CarFacts& f = carFacts(type);
    const float L = f.front - f.rear, gas = clampv(k.gas, -1.f, 1.f), before = v;
    const bool street = w.occ.get(p) & (OC_ROAD | OC_WALK | OC_LOT | OC_PATH), rest = std::fabs(gas) < .02f;
    // the engine pulls hardest at the start
    const float most = !street ? FIELD : k.hurry ? HURRY : MOST;
    float pull = 0;
    if (gas > 0 && v > -.3f)
        pull = gas * (k.hurry ? 6.4f : 4.8f) * std::max(0.f, 1 - v / most) * (v < 6 ? 1.f : .42f + 3.48f / v);
    else if (gas < 0 && v < .3f) pull = gas * 3.f * std::max(0.f, 1 + v / BACK);
    v += (pull - 9.81f * climb() * .55f) * h;
    // brakes, air and tyres hold it back, and whoever takes the foot off the gas does so gently
    float hold = .25f + .0006f * v * v + (street ? 0.f : .9f) + (k.hand ? 6.5f : 0.f);
    if (rest) hold += std::fabs(v) < .6f ? 4.f : .9f;
    if (gas > .02f && v < -.3f) hold += 7.5f * gas;
    if (gas < -.02f && v > .3f) hold -= 9.f * gas;
    v = v > 0 ? std::max(0.f, v - hold * h) : std::min(0.f, v + hold * h);

    pose.brakes = k.hand || (gas < -.02f && v > .3f) || (gas > .02f && v < -.3f);
    pose.back = v < -.05f;

    // The wheel is quick in a car park and calm on the open road, where a sharp bend would turn the car over.
    const float now = std::fabs(v), limit = std::min(.6f, std::atan(L * 6.4f / std::max(now * now, 1.f))),
                want = clampv(k.wheel, -1.f, 1.f) * limit,
                quick = lerp(2.4f, .62f, smoothst(1, 20, now)) * (std::fabs(want) < std::fabs(pose.wheel) ? 1.6f : 1.f);
    pose.wheel += clampv(want - pose.wheel, -quick * h, quick * h);
    const float a = v / L * std::tan(pose.wheel) * h;  // the rear axle follows the front one
    vec2 u(d.x * std::cos(a) + d.y * std::sin(a), d.y * std::cos(a) - d.x * std::sin(a));
    vec2 q = p + d * (f.rear + v * h) - u * f.rear;

    // Off whatever is in the way: each place of its outline that stands in something pushes the body and turns it.
    const vec2 from = p;
    bool touched = false;
    const std::vector<vec2> outline = discs();
    for (int round = 0; round < 6; round++) {
        bool any = false;
        for (vec2 o : outline) {
            const vec2 arm = u * o.x + perpR(u) * o.y, at = q + arm, old = from + d * o.x + perpR(d) * o.y;
            const float floor = z + dot(lean, at - from), foot = w.footAt(at);
            vec2 r = at;
            vec2 off =
                w.solid.lines(at).clear(r, R, floor + KERB) ? r - at : normalize(old - at + vec2(1e-5f, 0)) * .04f;
            if (foot > floor + KERB + .12f || foot < floor - .7f)  // steps, or the edge of a terrace
                off += normalize(old - at + (q - at) * .05f) * .03f;
            if (others) off += others(at, R) - at;
            const float deep = length(off);
            if (deep < 1e-3f) continue;
            any = touched = true;
            constexpr float SPIN = 1.7f;  // how unwilling it is to turn, metres squared
            const vec2 n = off / deep;
            const float lever = cross(arm, n), push = deep / (1 + lever * lever / SPIN) * .9f, t = push * lever / SPIN;
            q += n * push;
            u = normalize(vec2(u.x * std::cos(t) - u.y * std::sin(t), u.x * std::sin(t) + u.y * std::cos(t)));
        }
        if (!any) break;
    }
    if (touched) {  // what is left of its speed is how far it really got
        const float got = dot(q - from, u) / h;
        v = v > 0 ? clampv(got, 0.f, v) : clampv(got, v, 0.f);
    }
    if (w.in(q, 4)) p = q, d = u;
    else v = 0;
    pose.roll = std::fmod(pose.roll + v * h / f.radius + 2 * PI, 2 * PI);
    stand(w, 1 - std::exp(-h * 24));

    const float dive = clampv((before - v) / h * .0034f, -.028f, .036f),
                out = clampv(v * v / L * std::tan(pose.wheel) * .0058f, -.04f, .04f);
    nodding += ((dive - pose.nod) * 140 - nodding * 14) * h, pose.nod += nodding * h;
    swaying += ((out - pose.sway) * 140 - swaying * 14) * h, pose.sway += swaying * h;
}

static float wrapped(float a) { return a - 2 * PI * std::round(a / (2 * PI)); }

void Chase::begin(const Driving& c) {
    yaw = c.yaw();
    hill = c.climb();
    high = c.z;
    aside = above = lift = 0;
    back = 6;
    idle = 9;
}

void Chase::change() {
    inside = !inside;
    aside = above = 0;
}

void Chase::turn(float right, float up) {
    idle = 0;
    aside = wrapped(aside + right);
    above = clampv(above + up, inside ? -.9f : -1.1f, inside ? .8f : .5f);
}

Camera Chase::step(const World& w, const Driving& c, float dt, const std::function<float(vec2)>& covered) {
    const float speed = std::fabs(c.v);
    auto near = [&](float rate) { return 1 - std::exp(-dt * rate); };
    // after a while the view goes back to where the car goes
    if ((idle += dt) > 1.4f && speed > 1.5f) aside -= aside * near(1.7f), above -= above * near(1.7f);
    yaw = wrapped(yaw + wrapped(c.yaw() - yaw) * near(inside ? 14 : 2.6f + .16f * speed));
    hill += (c.climb() - hill) * near(inside ? 12 : 4);
    high += (c.z - high) * near(inside ? 24 : 9);
    if (std::fabs(high - c.z) > 1.2f) high = c.z;
    Camera o;
    if (inside) {
        const vec3 s = carFacts(c.type).seat;
        o.eye = c.place({s.x + .1f, s.y + .62f, s.z});
        o.eye.y += high - c.z;
        o.yaw = yaw + aside;
        o.pitch = clampv(std::atan(hill) - c.pose.nod - .035f + above, -1.2f, 1.2f);
        o.fov = 72;
        return o;
    }
    const float long_ = carFacts(c.type).length, far = (3.6f + long_ * .8f + std::min(speed, 30.f) * .05f) * reach;
    o.yaw = yaw + aside;
    const vec3 to = toWorld(c.p, high + 1.18f);
    auto look = [&](float over) {  // so far down on the car
        o.pitch = -clampv(.18f + over - above, -.28f, 1.35f) + std::atan(hill) * .75f * std::cos(aside);
        return -o.dir();
    };
    // as far back as nothing stands between the camera and the car, or else higher up
    auto free = [&](vec3 away) {
        for (float s = long_ * .4f; s < far + .4f; s += .16f) {
            const vec3 q = to + away * s;
            const vec2 m = toMap(q);
            const Building* h = w.buildingAt(m, .3f);  // eaves over the street do not count
            if (std::max(h ? w.solid.roof(m) + .2f : -1e9f, w.land(m) + .3f + (covered ? covered(m) : 0)) > q.y)
                return std::max(s - .5f, 1.2f);
        }
        return far;
    };
    float want = 0, most = 0;
    for (float a : {0.f, .14f, .3f, .5f, .75f, 1.f}) {
        const float room = free(look(a));
        if (room > most + .4f) most = room, want = a;
        if (room > far * .8f) break;
    }
    lift += (want - lift) * near(3.5f);
    const vec3 away = look(lift);
    const float room = free(away);
    back += (room - back) * near(room < back ? 18 : 2.2f);
    o.eye = to + away * back;
    o.eye.y += (1 - back / far) * .7f;  // over the roof of the car
    o.fov = 60 + 9 * smoothst(6, 30, speed);
    return o;
}

}  // namespace vv
