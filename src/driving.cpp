#include "driving.h"

namespace vv {

std::vector<vec2> Driving::discs() const {
    const CarFacts& f = carFacts(type);
    const float a = f.length / 2 - R, s = f.width / 2 - R;
    std::vector<vec2> o;
    for (int k = -3; k <= 3; k++)  // close enough that no post slips in between
        for (float y : {-1.f, 1.f}) o.push_back({a * float(k) / 3, s * y});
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
        if (!w.in(q, 3) || w.deep(q) || std::fabs(g - ground) > .9f || !w.solid.lines(q).clear(r, R, g + KERB) ||
            length(r - q) > .02f || (others && length(others(q, R) - q) > .02f))
            return false;
    }
    return true;
}

// Moves a place for the car sideways, as little as it takes, until all of it is on the carriageway. False without room.
bool Driving::offKerb(const World& w, vec2& at, vec2 dir) const {
    const CarFacts& f = carFacts(type);
    const float a = f.length / 2 - .3f, s = f.width / 2;
    for (int k = 0; k <= 10; k++)
        for (float side : {-.2f * float(k), .2f * float(k)}) {
            const vec2 q = at + perpR(dir) * side;
            bool all = true;
            for (float x : {-a, 0.f, a})
                for (float y : {-s, s}) all = all && w.lanes.at(q + dir * x + perpR(dir) * y);
            if (all) return at = q, true;
        }
    return false;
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
    for (const bool kerbs : {true, false})  // the second time beside the kerb too, rather than far away
        for (const Spot& s : spots) {
            vec2 at = s.p;
            if (kerbs && s.cost > 70) break;
            if (kerbs && !offKerb(w, at, s.d)) continue;
            w.solid.prepare(at, 6);
            if (!fits(w, at, s.d, others)) continue;
            p = at, d = s.d;
            pose = {};
            v = nodding = swaying = turning = way = 0;
            gear = next = 1;
            revs = 850;
            clutch = false;
            hands.begin();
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
    o.exact = true;
    o.wheel = column() / STEERING;
    if (left) o.brakes = o.back = false;
    Traffic::Guest g;
    g.on = on, g.empty = left, g.own = own;
    g.type = type;
    g.p = p, g.d = d;
    g.v = v, g.who = who, g.wheel = o.wheel;
    g.look = carInst(toWorld(p, z + .012f), std::atan2(d.y, d.x), tint, lean, o);
    g.pose = o;
    g.hold[0] = hands.hold[0], g.hold[1] = hands.hold[1];
    g.lever = lever();
    g.revs = revs;
    return g;
}

// Nobody holds a wheel quite still: on a straight street it goes a little to and fro.
float Driving::column() const {
    const float s = std::sin(way * .31f) + .7f * std::sin(way * .173f + 1.7f) + .4f * std::sin(way * .53f + .6f);
    return pose.wheel * STEERING + .009f * s * std::min(1.f, std::fabs(v) / 8);
}
static vec2 placeOf(int gear) {  // on the pattern on the lever: 1 3 5 ahead, 2 4 R behind
    const int row = gear < 0 ? 2 : (gear - 1) / 2;
    return {gear > 0 && gear % 2 ? .033f : -.033f, .026f * float(row - 1)};
}
vec2 Driving::lever() const {
    const vec2 a = placeOf(gear), b = placeOf(next);
    const float t = hands.lever();
    return {a.x * (1 - smoothst(0, .4f, t)) + b.x * smoothst(.6f, 1, t), lerp(a.y, b.y, smoothst(.3f, .7f, t))};
}
void Driving::change(const Wish& k, float dt) {
    static constexpr float PER[6] = {150, 122, 66, 44, 33, 26};  // turns a minute for every km/h; the first: in reverse
    const float kmh = std::fabs(v) * 3.6f;
    auto turns = [&](int g) { return kmh * PER[std::max(g, 0)]; };
    if (!hands.busy()) {
        gear = next;
        int want = gear;
        if (k.gas < -.02f ? v < .2f : k.gas < .02f && v < -.1f) want = -1;
        else if (gear < 0) want = k.gas > .02f ? 1 : gear;  // also while it still rolls back down a hill
        else {
            if (gear < 5 && turns(gear) > (k.hurry ? 4300.f : 3150.f)) want = gear + 1;
            while (want > 1 && turns(want) < 1150) want--;  // several at once when it has slowed down
        }
        if (want != gear && hands.change()) next = want;
    }
    clutch = hands.busy() && hands.lever() > 0 && hands.lever() < 1;
    const float to =
        std::max(std::fabs(k.gas) > .02f && kmh < 6 ? 1250.f : 850.f, turns(hands.lever() > .5f ? next : gear));
    revs += (std::min(to, 5600.f) - revs) * (1 - std::exp(-dt * 9));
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
    way = std::fmod(way + std::fabs(v) * dt, 6283.f);
    hands.step(column(), dt);
    change(k, dt);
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
    else if (gas < 0 && v < .3f) pull = gas * 4.4f * std::max(0.f, 1 + v / BACK);
    if (clutch && std::fabs(v) > 1.5f) pull *= .35f;  // from rest it goes at once
    v += (pull - 9.81f * climb() * .55f) * h;
    // brakes, air and tyres hold it back, and whoever takes the foot off the gas does so gently
    float hold = .25f + .0006f * v * v + (street ? 0.f : .9f) + (k.hand ? 6.5f : 0.f);
    if (rest) hold += std::fabs(v) < .6f ? 4.f : .9f;
    if (gas > .02f && v < -.3f) hold += 7.5f * gas;
    if (gas < -.02f && v > .3f) hold -= 9.f * gas;
    v = v > 0 ? std::max(0.f, v - hold * h) : std::min(0.f, v + hold * h);

    pose.brakes = k.hand || (gas < -.02f && v > .3f) || (gas > .02f && v < -.3f);
    pose.back = v < -.05f;

    // In a car park the wheel turns as fast as hands can turn it. The faster the car goes the less it takes, or the car
    // would turn over, and the pull to the side builds up gently. The wheel itself has some weight, too.
    const float fast = std::max(v * v, 1.f), limit = std::min(.6f, std::atan(L * (k.hurry ? 6.4f : 5.6f) / fast)),
                want = clampv(k.wheel, -1.f, 1.f) * limit,
                quick =
                    std::min(8.f / STEERING, 21 * L / fast) * (std::fabs(want) < std::fabs(pose.wheel) ? 1.3f : 1.f),
                to = clampv((want - pose.wheel) * 12, -quick, quick);
    turning += clampv(to - turning, -quick * h * 11, quick * h * 11);
    pose.wheel = clampv(pose.wheel + turning * h, -.6f, .6f);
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
            // Steps, the edge of a terrace, or a river. A car that hangs over one already may go on wherever that makes
            // it no worse.
            const float step = foot - w.footAt(old), slope = .3f * length(at - old) + 1e-4f;
            if ((foot > floor + KERB + .12f && step > slope) || (foot < floor - .7f && -step > slope) ||
                (w.deep(at) && !w.deep(old)))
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
    was = c.v;
    pull = into = 0;
    roll = 0;
    head = {};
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
    yaw = wrapped(yaw + wrapped(c.yaw() - yaw) * near(inside ? 15 : 2.6f + .16f * speed));
    hill += (c.climb() - hill) * near(inside ? 10 : 4);
    high += (c.z - high) * near(inside ? 24 : 9);
    if (std::fabs(high - c.z) > 1.2f) high = c.z;
    Camera o;
    if (inside) {
        // The eyes sit still in the car, but whoever drives looks a little into a bend, and the head gives way when the
        // car brakes, gathers speed or pulls to the side.
        const CarFacts& f = carFacts(c.type);
        const vec3 s = f.seat;
        const float bend = c.v * std::tan(c.pose.wheel) / (f.front - f.rear),
                    side = sway ? c.v * bend : 0;  // radians a second; m/s2
        if (dt > 0) pull += (clampv((c.v - was) / dt, -9.f, 6.f) - pull) * near(9);
        was = c.v;
        head += (vec2(clampv(sway ? -pull * .0045f : 0.f, -.025f, .035f), clampv(-side * .005f, -.03f, .03f)) - head) *
                near(7);
        into += (clampv(bend * .28f, -.17f, .17f) - into) * near(4.5f);
        const float tilt = std::atan(dot(c.lean, perpR(c.d))) * .8f - side * .0035f;
        roll += (-tilt - roll) * near(9);
        o.eye = c.place({s.x + .1f + head.x, s.y + .645f - std::fabs(head.x) * .3f, s.z + head.y});
        o.eye.y += high - c.z;
        o.yaw = yaw + aside + into;
        o.pitch = clampv(std::atan(hill) - c.pose.nod * .6f - .1f + above, -1.2f, 1.2f);
        o.roll = roll;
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
