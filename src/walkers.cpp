#include "walkers.h"

#include <utility>

namespace vv {

// How often one meets each of the figures, in the order of tools/make_people.py; whether they are dressed for winter
// (-1) or summer (1).
struct Habit {
    float usual, warm;
    bool sits;
};
static constexpr Habit HABITS[24] = {
    {8, 1, true},   {7, -1, true},  {6, -1, true},   {6, 0, true},    {10, .3f, true}, {9, .7f, true},
    {9, 0, true},   {8, .7f, true}, {6, -.6f, true}, {5, 0, true},    {6, 0, true},    {4, -.8f, true},
    {9, .5f, true}, {8, 0, false},  {6, -.4f, true}, {7, -.6f, true}, {7, .4f, true},  {7, -.6f, true},
    {7, 0, false},  {9, .7f, true}, {7, -.3f, true}, {5, 0, false},   {5, 0, true},    {5, 0, true}};

static float yawTo(vec2 d) { return std::atan2(d.x, -d.y); }  // figures look along +z, which is south
static vec2 turned(vec2 d, vec2 to, float most) {             // d turned towards `to`
    const float a = clampv(std::atan2(cross(d, to), dot(d, to)), -most, most), c = std::cos(a), s = std::sin(a);
    return normalize(vec2(d.x * c - d.y * s, d.x * s + d.y * c));
}
static uint64_t hashOf(int a, int b, int c) {
    return mix64((uint64_t(uint32_t(a)) << 34) ^ (uint64_t(uint32_t(b)) << 12) ^ uint64_t(uint32_t(c)));
}
static float share(uint64_t h, int k) { return float((h >> (k * 8)) & 0xffff) / 65536; }

void Walkers::build(const World& w, const People& people) {
    figures = &people;
    ways.build(w);
    patches.clear();
    patches.resize(w.chunks.size());
    shops.assign(w.chunks.size(), {});
    near.clear();
    all.clear();
    begun = false;
    for (size_t k = 0; k < w.signs.size(); k++) shops[size_t(w.chunkOf(toMap(w.signs[k].p)))].push_back(int(k));
}

void Walkers::survey(const World& w, int square) {
    patches[size_t(square)] = std::make_unique<Patch>();
    Patch& here_ = *patches[size_t(square)];
    Rng r(uint64_t(2026 + square * 7919));
    const Chunk& c = w.chunks[size_t(square)];
    auto open = [&](vec2 p) {  // a place for people on foot
        const uint8_t o = w.occ.get(p);
        if (!w.in(p, 5) || !(o & (OC_WALK | OC_PATH)) || o & (OC_BUILD | OC_ROAD | OC_WATER)) return false;
        // over the border the ground may not have been worked out yet, and nobody waits for that here
        const bool here = p.x > c.lo.x + .6f && p.x < c.hi.x - .6f && p.y > c.lo.y + .6f && p.y < c.hi.y - .6f;
        return (here || w.solid.ready(p, .6f)) && w.solid.room(p, .3f);
    };
    auto goal = [&](vec2 p, vec2 face, float weight) {
        here_.goals.push_back({p, face, weight});
        here_.weight += weight;
    };
    for (int k : shops[size_t(square)]) {  // their windows
        const Sign& s = w.signs[size_t(k)];
        const vec2 m = toMap(s.p), u = normalize(toMap(s.along));
        vec2 o = perpR(u);
        if (w.buildingAt(m + o * .9f, 0)) o = -o;
        for (float out : {1.f, 1.4f, 2.f}) {
            const vec2 p = m + o * out + u * r.range(-.3f, .3f) * s.width;
            if (!open(p)) continue;
            goal(p, -o, 1);
            break;
        }
    }
    // pavements, squares, garden paths
    std::vector<vec2> wide;
    for (float y = c.lo.y; y < c.hi.y; y += 5)
        for (float x = c.lo.x; x < c.hi.x; x += 5) {
            const vec2 p(std::min(x + r.f() * 5, c.hi.x), std::min(y + r.f() * 5, c.hi.y));
            if (!open(p)) continue;
            bool space = true;  // a square rather than a pavement
            for (int k = 0; k < 8 && space; k++)
                space = open(p + vec2(std::cos(k * PI / 4), std::sin(k * PI / 4)) * 1.7f);
            goal(p, {0, 0}, space ? .5f : .3f);
            if (space) wide.push_back(p);
        }
    // where people stop and talk
    int group = square * 1000;
    for (vec2 p : wide) {
        if (!r.chance(.035f)) continue;
        const int n = r.chance(.6f) ? 2 : 3;
        const float a = r.range(0, 6.28f), rad = n == 2 ? r.range(.42f, .55f) : r.range(.52f, .64f);
        for (int k = 0; k < n; k++) {
            const float t = a + 2 * PI * (float(k) + r.range(-.07f, .07f)) / float(n);
            const vec2 q = p + vec2(std::cos(t), std::sin(t)) * rad;
            here_.stays.push_back(
                {q, w.footAt(q), yawTo(normalize(p - q)) + r.range(-.12f, .12f), group, k, n, false, false});
        }
        group++;
    }
    // seats: benches and the chairs outside the cafés
    for (int t : {I_BENCH, I_TERRACE})
        for (uint32_t i = c.inst[size_t(t)].first, e = i + c.inst[size_t(t)].count; i < e; i++) {
            const Inst& o = w.inst[i];
            const float cs = std::cos(o.yaw), sn = std::sin(o.yaw);
            auto seat = [&](float x, float z, float fx, float fz, int k, int n, bool cafe) {
                const vec3 p(o.p.x + (cs * x + sn * z) * o.s, o.p.y, o.p.z + (cs * z - sn * x) * o.s);
                const vec2 f = toMap({cs * fx + sn * fz, 0, cs * fz - sn * fx});
                here_.stays.push_back({toMap(p), p.y, yawTo(f), group, k, n, true, cafe});
            };
            if (t == I_BENCH) {
                const float gap = r.range(.3f, .5f);
                seat(-gap, -.03f, .12f, -1, 0, 2, false);
                seat(gap, -.03f, -.12f, -1, 1, 2, false);
            } else
                for (int k = 0; k < 4; k++) {
                    const float a = PI / 4 + float(k) * PI / 2 + (k & 1 ? .16f : -.1f), x = std::cos(a),
                                z = std::sin(a);
                    seat(x * .64f, z * .64f, -x, -z, k, 4, true);
                }
            group++;
        }
}

// Metres from a place to a square of the model.
static float apart(vec2 p, const Chunk& c) {
    return length(vec2(std::max({0.f, c.lo.x - p.x, p.x - c.hi.x}), std::max({0.f, c.lo.y - p.y, p.y - c.hi.y})));
}
float Walkers::settle(const World& w, vec2 at, float reach, bool all_) {
    near.clear();
    float weight = 0;
    int budget = all_ ? 1 << 20 : 1;
    if (all_) w.solid.prepare(at, reach + 20);
    for (size_t k = 0; k < w.chunks.size(); k++) {
        const Chunk& c = w.chunks[k];
        const float d = apart(at, c);
        if (d > reach) continue;
        const vec2 mid = (c.lo + c.hi) / 2;
        if (!patches[k] && budget > 0 && w.solid.ready(mid, CH * .5f + 1)) {
            budget--;
            survey(w, int(k));
        }
        if (!patches[k]) continue;
        near.push_back(int(k));
        weight += patches[k]->weight * clampv((reach - length(mid - at)) / CH + .5f, 0.f, 1.f);
    }
    return weight;
}

int Walkers::figure(int month, bool child, bool sits) {
    const float warm = clampv(1 - (std::fabs(float(month) - 7.3f) - 2) / 2.2f, 0.f, 1.f);  // June to September: 1
    float w[FIGURES] = {}, sum = 0;
    const size_t n = std::min(figures->figures.size(), size_t(FIGURES));
    for (size_t k = 0; k < n; k++) {
        const Figure& f = figures->figures[k];
        const Habit& h = HABITS[size_t(f.who) % 24];
        if (f.child != child || (sits && !h.sits)) continue;
        w[k] = h.usual * (h.warm > 0 ? lerp(1 - h.warm, 1, warm) : lerp(1, 1 + h.warm, warm)) + .05f;
        sum += w[k];
    }
    float x = g.f() * sum;
    size_t last = 0;
    for (size_t k = 0; k < n; k++) {
        if (w[k] <= 0) continue;
        last = k;
        if ((x -= w[k]) <= 0) break;
    }
    return int(last);
}

void Walkers::dress(One& o, int month, bool child) {
    o.figure = figure(month, child, false);
    o.seed = g.f();
    const Figure& f = figures->figures[size_t(o.figure)];
    const float old = ageOf(f, o.seed);
    const std::vector<int>&walks = figures->of(f.woman, WALKING), &rests = figures->of(f.woman, STANDING);
    // brisk, usual, slow
    o.walk = walks[f.child ? 0 : old > 0 ? walks.size() - 1 : size_t(g.f() * 1.999f)];
    o.rest = rests[size_t(g.u32() % rests.size())];
    const Clip& c = figures->clips[size_t(o.walk)];
    o.stride = c.way * f.leg / c.leg * looksOf(f, o.seed).size;
    o.pace = o.stride / c.seconds * g.range(.94f, 1.08f) * (f.child ? 1.12f : 1 - .12f * old);
    o.phase = g.f();
}

Walkers::Goal* Walkers::goal(vec2 from, float nearest, float farthest, vec2 ahead) {
    static std::vector<std::pair<size_t, Patch*>> from_;
    from_.clear();
    size_t n = 0;
    for (int k : near) {
        Patch& p = *patches[size_t(k)];
        const vec2 lo(CH0 + float(k % NCH) * CH, CH0 + float(k / NCH) * CH);
        if (p.goals.empty() || length(vec2(std::max({0.f, lo.x - from.x, from.x - lo.x - CH}),
                                           std::max({0.f, lo.y - from.y, from.y - lo.y - CH}))) > farthest)
            continue;
        n += p.goals.size();
        from_.push_back({n, &p});
    }
    if (!n) return nullptr;
    Goal* second = nullptr;
    for (int t = 0; t < 300; t++) {
        const size_t x = g.u32() % n;
        size_t k = 0;
        while (from_[k].first <= x) k++;
        Goal& q = from_[k].second->goals[x - (k ? from_[k - 1].first : 0)];
        const vec2 r = q.p - from;
        const float l = length(r);
        if (l < nearest || l > farthest || !g.chance(q.weight)) continue;
        if (dot(r, ahead) < 0 && !second) {  // rather go on than back
            second = &q;
            continue;
        }
        return &q;
    }
    return second;
}

bool Walkers::lost(Goal& q) const {
    if (!ways.beyond) q.weight *= .4f;
    return !ways.beyond;
}

bool Walkers::ask(size_t who, const One& o, bool fresh) {
    if (quest.who >= 0) return false;
    Goal* q = goal(o.p, 25, 130, fresh ? vec2(0, 0) : o.d);
    if (!q || !ways.begin(o.p, q->p, g.u32() | 1)) return false;
    quest = {int(who), o, fresh, q};
    return true;
}
void Walkers::answer(const World& w) {
    if (quest.who < 0) return;
    const int found = ways.search(LIGHT ? 900 : 2600);  // what one picture has time for
    if (!found) return;
    One& o = all[size_t(std::min(quest.who, int(all.size()) - 1))];
    const bool wanted = quest.fresh ? !o.on && o.lead < 0 : o.on && o.way.empty();
    quest.who = -1;
    if (!wanted) return;
    std::vector<vec2> way;
    if (found > 0) ways.result(way);
    if (way.size() < 2) {
        lost(*quest.to);
        if (!quest.fresh) o.on = false;
        return;
    }
    if (quest.fresh) {
        o = quest.as;
        o.d = normalize(way[1] - o.p);
        o.v = o.pace;
        o.z = w.footAt(o.p);
        o.on = true;
    }
    o.way = way;
    o.next = 1;
    o.face = quest.to->face;
}

bool Walkers::onward(One& o) {
    for (int t = 0; t < 2; t++) {
        Goal* q = goal(o.p, 25, hurry ? 70.f : 130.f, t ? vec2(0, 0) : o.d);
        if (!q) continue;
        if (!ways.find(o.p, q->p, g.u32() | 1, o.way) || o.way.size() < 2) {
            lost(*q);
            continue;
        }
        o.next = 1;
        o.face = q->face;
        return true;
    }
    return false;
}

bool Walkers::place(const World& w, size_t k, const Scene& s, float nearest, float farthest) {
    One& o = all[k];
    const vec2 at = toMap(s.eye);
    const Goal* q = goal(at, nearest, farthest, {0, 0});
    if (!q) return false;
    if (!s.still && length(q->p - at) < farthest * .75f && w.sees(s.eye, toWorld(q->p, w.floorAt(q->p) + 1.3f)))
        return false;
    o = One();
    dress(o, s.month, false);
    o.p = q->p;
    const float a = g.range(0, 6.28f);
    o.d = {std::cos(a), std::sin(a)};
    if (nearest > 0) {  // the town is alive: the way takes a few pictures to find
        const One as = std::exchange(o, One());
        ask(k, as, true);
        return false;
    }
    if (!onward(o)) return false;
    o.d = normalize(o.way[1] - o.p);
    if (s.still) {  // somewhere along the way, not all at a shop window
        float l = 0;
        for (size_t i = 1; i < o.way.size(); i++) l += length(o.way[i] - o.way[i - 1]);
        l *= g.f() * .9f;
        while (o.next < o.way.size()) {
            const float b = length(o.way[o.next] - o.p);
            if (b > l) {
                o.d = normalize(o.way[o.next] - o.p);
                o.p += o.d * l;
                break;
            }
            l -= b;
            o.p = o.way[o.next++];
        }
        if (o.next >= o.way.size()) return false;
    }
    o.v = o.pace;
    o.z = w.footAt(o.p);
    o.on = true;
    return true;
}

static vec2 ahead(vec2 p, const std::vector<vec2>& way, size_t next, float s) {
    for (size_t k = next; k < way.size(); k++) {
        const float l = length(way[k] - p);
        if (l >= s) return mix(p, way[k], s / l);
        s -= l;
        p = way[k];
    }
    return p;
}

void Walkers::walk(const World& w, size_t k, float dt, const std::vector<Traffic::Body>& cars) {
    One& o = all[k];
    float want = o.pace;
    vec2 dir = o.d;
    if (o.pause > 0) {
        o.pause -= dt;
        want = 0;
        if (length(o.face) > .5f) dir = o.face;
    } else {
        while (o.next < o.way.size() &&
               (length(o.way[o.next] - o.p) < .7f ||
                (o.next + 1 < o.way.size() && dot(o.way[o.next] - o.p, o.way[o.next + 1] - o.way[o.next]) < 0 &&
                 length(o.way[o.next] - o.p) < 1.6f)))
            o.next++;
        if (o.next >= o.way.size()) {  // there
            if (length(o.face) > .5f || g.chance(.25f)) o.pause = g.range(3, 13);
            o.way.clear();
            return;
        }
        dir = normalize(ahead(o.p, o.way, o.next, 1.3f) - o.p);
    }
    // others: around them on the right
    vec2 push(0, 0);
    float slow = 1;
    for (size_t i = 0; i < here.size(); i++) {
        const vec2 r = here[i].p - o.p;
        const float l = length(r), gap = l - here[i].r - .24f;
        if (gap > 1.9f || l < 1e-3f) continue;
        if (i < all.size() && (all[i].lead == int(k) || i == k)) continue;
        const vec2 n = r / l;
        if (gap < .22f) push += n * -(.22f - gap) * 4.f;
        const float in = dot(n, dir);
        if (want > 0 && in > .35f) {
            const float away = cross(dir, n) > .12f ? 1.f : cross(dir, n) < -.3f ? -1.f : 1.f;
            push += perpR(dir) * (away * (1.9f - gap) / 1.9f * .85f * in);
            if (in > .8f && gap < .5f) slow = std::min(slow, .3f + gap);
        }
    }
    if (want > 0) {
        dir = normalize(dir + push);
        // step onto a road only when nothing comes
        auto road = [&](vec2 p) { return (w.occ.get(p) & (OC_ROAD | OC_WALK)) == OC_ROAD; };
        if (!road(o.p) && (road(o.p + o.d * .5f) || road(o.p + o.d * .9f))) {
            const bool zebra = ways.crossing(o.p + o.d * 1.6f, .4f) != nullptr;
            const vec2 mid = o.p + o.d * 2.6f;
            bool stop = false;
            for (auto& c : cars) {
                const vec2 r = mid - c.p;
                const float a = dot(r, c.d) - c.half, side = std::fabs(cross(c.d, r));
                if (a < -2 * c.half - 1 || a > 60 || side > 3.4f) continue;
                if (c.v < .4f && a > .8f) continue;  // it lets them pass
                stop |= zebra ? a < 2.2f + c.v * c.v / 7 : a < 1.5f + c.v * 4.2f;
            }
            if (stop) {
                want = 0;
                o.wait += dt;
            }
            if (zebra) crossing.push_back({o.p + o.d * .5f, 1.6f});
            if (o.wait > 16) {  // some other way, then: it is looked for while the next pictures are drawn
                o.wait = 0;
                o.way.clear();
                return;
            }
        } else o.wait = 0;
        if (road(o.p)) crossing.push_back({o.p + o.d * .7f, .9f});
    }
    const float bend = dot(o.d, dir);
    if (length(dir) > .5f) o.d = turned(o.d, dir, (want > 0 ? 3.6f : 2.2f) * dt);
    want *= slow * clampv(.35f + .75f * bend, .2f, 1.f);
    o.v += clampv(want - o.v, -4.f * dt, 2.2f * dt);
    const vec2 to = o.p + (o.d * o.v + (o.pause > 0 ? vec2(0, 0) : push * .5f)) * dt, q = w.solid.slide(o.p, to, .22f);
    const float went = length(q - o.p);
    o.stuck = o.v > .3f && went < o.v * dt * .3f ? o.stuck + dt : std::max(0.f, o.stuck - dt);
    o.phase += std::min(went, o.v * dt * 1.2f) / o.stride;
    o.p = q;
    if (o.stuck > 1.2f) {
        o.stuck = 0;
        o.way.clear();
    }
}

// Beside the one they walk with, or behind where it is narrow.
void Walkers::follow(const World& w, size_t k, float dt) {
    One& o = all[k];
    const One& l = all[size_t(o.lead)];
    vec2 to = l.p + perpR(l.d) * (o.side * .62f);
    if (!w.solid.room(to, .24f) || !w.solid.room(l.p + perpR(l.d) * (o.side * .31f), .1f) || ways.effort(to) <= 0 ||
        ((w.occ.get(to) & (OC_ROAD | OC_WALK)) == OC_ROAD && (w.occ.get(l.p) & OC_WALK)))
        to = l.p - l.d * .85f + perpR(l.d) * (o.side * .16f);
    const vec2 r = to - o.p;
    vec2 v = l.d * l.v + r * 1.7f;
    const float s = length(v), most = std::max(l.pace, .6f) * 1.35f;
    if (s > most) v = v * (most / s);
    const vec2 q = w.solid.slide(o.p, o.p + v * dt, .2f);
    const float went = length(q - o.p);
    o.v = lerp(o.v, dt > 0 ? went / dt : 0, std::min(1.f, dt * 6));
    o.phase += went / o.stride;
    const vec2 look = length(v) > .25f                      ? mix(l.d, normalize(v), .5f)
                      : l.pause > 0 && length(l.face) > .5f ? l.face
                                                            : l.d;
    o.d = turned(o.d, normalize(look), 4 * dt);
    o.p = q;
    if (length(o.p - l.p) > 9) o.on = false;
    if ((w.occ.get(o.p) & (OC_ROAD | OC_WALK)) == OC_ROAD) crossing.push_back({o.p, .9f});
}

// Those who stay where they are.
void Walkers::residents(const Scene& s, float reach, float busy) {
    const vec2 at = toMap(s.eye);
    const int slot = int(s.hours / 2) + 100 * s.month;
    const float evening = smoothst(7.f, 10.f, s.hours) * smoothst(24.f, 22.f, s.hours);
    for (int k : near)
        for (size_t i = 0; i < patches[size_t(k)]->stays.size(); i++) {
            const std::vector<Stay>& stays = patches[size_t(k)]->stays;
            const Stay& q = stays[i];
            if (length(q.p - at) > reach) continue;
            const int base = k * 4096;
            const uint64_t party = hashOf(q.group, slot, 7), own = hashOf(base + int(i), slot, 11);
            const float many = share(party, 0);  // is anybody here, and how many?
            if (!q.sits && many > .62f * busy) continue;
            if (q.sits && !q.cafe && share(own, 0) * (many < .5f ? .8f : 1.6f) > .34f * busy) continue;
            if (q.cafe && (many > .72f * evening || share(own, 0) > .68f)) continue;
            g = Rng(own);
            const int f = figure(s.month, q.sits && !q.cafe && share(own, 2) < .05f, q.sits);
            const float seed = g.f();
            // they speak in turns
            int first = q.number, of = q.of;
            if (q.sits) {  // who else is there?
                std::vector<int> party_;
                for (size_t j = i - size_t(q.number); j < i - size_t(q.number) + size_t(q.of) && j < stays.size();
                     j++) {
                    const uint64_t h = hashOf(base + int(j), slot, 11);
                    if (q.cafe ? share(h, 0) <= .68f : share(h, 0) * (many < .5f ? .8f : 1.6f) <= .34f * busy)
                        party_.push_back(int(j - i) + q.number);
                }
                of = int(party_.size());
                for (int j = 0; j < of; j++)
                    if (party_[size_t(j)] == q.number) first = j;
            }
            float talk = 0;
            if (of > 1) {
                const float beat = 4.2f + 2 * share(party, 1), t = s.time / beat + 50 * share(party, 2),
                            n = std::floor(t);
                auto speaks = [&](float turn) { return int(hashOf(q.group, int(turn), 3) % uint64_t(of)) == first; };
                const float in = smoothst(0, .16f, t - n);
                talk = speaks(n) ? (speaks(n - 1) ? 1.f : in) : (speaks(n - 1) ? 1 - in : 0.f);
            }
            const Figure& who = figures->figures[size_t(f)];
            const Looks looks = looksOf(who, seed);
            auto one = [&](Move m, float from) {  // of the recordings, somewhere in it
                const std::vector<int>& all_ = figures->of(who.woman, m);
                const int c = all_[size_t(from * 7919) % all_.size()];
                return Pose::Layer{c, s.time / figures->clips[size_t(c)].seconds + from * 53};
            };
            Shown o;
            o.p = toWorld(q.p, q.z);
            o.yaw = q.yaw;
            o.seed = seed;
            Pose& b = o.pose;
            if (q.sits) {
                b.now = one(SITTING, seed);
                b.arms = one(TALKING, seed);
                b.busy = talk * .92f;
                b.seat = .46f / looks.size;
                if (of > 1 && !q.cafe) b.look = (first ? -1.f : 1.f) * (.25f + .3f * talk);  // side by side on a bench
            } else {
                b.now = one(of > 1 ? LISTENING : STANDING, seed);
                b.next = one(TALKING, seed);
                b.over = talk;
            }
            b.stoop = .3f * ageOf(who, seed);
            if (talk > .3f) {  // words
                const float beat = s.time * 9 + seed * 50;
                b.speech = .075f * talk * std::max(0.f, std::sin(beat) * .6f + std::sin(beat * .37f + 1) * .6f);
            }
            live(s, seed, b);
            shown[size_t(f)].push_back(o);
            here.push_back({q.p, q.sits ? .3f : .24f});
        }
}

void Walkers::feel(const World& w, One& o, float dt) const {
    constexpr float R = .34f;
    const vec2 l = perpL(o.d) * (R * .5f), f = o.d * R;
    // a kerb under one foot is no slope
    const float a = clampv((w.footAt(o.p + f) - w.footAt(o.p - f)) / (2 * R), -.3f, .3f),
                c = clampv((w.footAt(o.p + l) - w.footAt(o.p - l)) / R, -.2f, .2f), t = std::min(1.f, dt * 5);
    o.ahead += (a - o.ahead) * t;
    o.cant += (c - o.cant) * t;
}

void Walkers::glance(const Scene& s, One& o, float dt) const {
    const float t = s.time * .13f + o.seed * 40, n = std::floor(t);
    float to = .5f * (share(hashOf(int(o.seed * 1e6f), int(n), 5), 0) - .5f);  // a look around
    if (s.visitor && o.seed * 7 - std::floor(o.seed * 7) < .65f) {
        const vec2 r = *s.visitor - o.p;
        const float l = length(r), a = std::atan2(cross(o.d, r), dot(o.d, r));
        if (l < 5 && l > .4f && std::fabs(a) < 1.6f) to = clampv(a, -1.f, 1.f);
    }
    o.look += (to - o.look) * std::min(1.f, dt * 3);
}

void Walkers::live(const Scene& s, float seed, Pose& p) const {
    const float t = s.time / (2.6f + 2.4f * seed) + seed * 71, in = (t - std::floor(t)) * (2.6f + 2.4f * seed);
    p.lids = in < .16f ? .74f * std::sin(in / .16f * PI) : 0;
}

// Cars look out for the visitor too: for whoever is on the road, and for whoever is about to step on to it, sooner
// where there is a crossing.
void Walkers::notice(const World& w, const Scene& s) {
    if (!s.visitor) {
        met = false;
        return;
    }
    const vec2 p = *s.visitor;
    if (!met || length(p - last) > 3) going = {};
    else if (s.dt > 1e-4f) going = mix(going, (p - last) / s.dt, std::min(1.f, s.dt * 8));
    last = p;
    met = true;
    auto road = [&](vec2 q) { return (w.occ.get(q) & (OC_ROAD | OC_WALK)) == OC_ROAD; };
    if (road(p)) crossing.push_back({p, 1.f});
    if (length(going) < .4f) return;
    for (float t = .2f; t < 1.9f; t += .15f) {
        const vec2 q = p + going * t;
        if (!road(q)) continue;
        if (ways.crossing(q, .4f)) crossing.push_back({q, 1.4f});
        else if (t < .7f) crossing.push_back({q, 1.f});
    }
}

void Walkers::step(const World& w, const Scene& s, const std::vector<Traffic::Body>& cars) {
    for (auto& v : shown) v.clear();
    crossing.clear();
    here.clear();
    self = SIZE_MAX;
    if (!figures || s.height > 210) return;
    const vec2 at = toMap(s.eye);
    const float reach = reachOf(s.height);
    const float h = s.hours, busy = .05f + .95f * smoothst(6.f, 9.5f, h) * smoothst(24.f, 19.f, h) *
                                               (1 - .25f * smoothst(2, 0, std::fabs(h - 13.3f)));
    const bool first = !begun || s.still;
    begun = true;
    hurry = first && !s.still;
    ways.collect();
    ways.atOnce = first;
    // where there is little to walk to there are few people
    const float much = settle(w, at, reach, first) / (.0035f * PI * reach * reach);
    if (first && !VV_ALONE) ways.prepare(at, reach);
    const size_t n = size_t(lerp(78, 120, smoothst(150, 330, reach)) * busy * s.share * std::min(1.f, much));
    const Rng keep = g;
    if (first) {
        g = Rng(uint64_t(1931 + int(at.x) * 37 + int(at.y)));
        all.clear();
    }
    if (all.size() < n) all.resize(n);
    if (first) quest.who = -1;
    if (!s.still) {
        answer(w);
    }
    // new people, a few at a time
    int tries = first ? 100000 : 1;
    Scene fresh = s;
    fresh.still = first;
    for (size_t k = 0; k < n && tries > 0; k++) {
        One& o = all[k];
        if (o.on || o.lead >= 0) continue;
        bool led = false;  // somebody who still walks with this one keeps the place taken
        for (auto& q : all) led |= q.on && q.lead == int(k);
        if (led) continue;
        for (int t = 0; t < (first ? 6 : 1) && !o.on; t++, tries--)
            place(w, k, fresh, first ? 0.f : reach * .3f, reach);
        if (!o.on || !g.chance(.33f)) continue;
        for (size_t j = k + 1; j < n; j++) {  // not alone
            One& c = all[j];
            if (c.on || c.lead >= 0) continue;
            const bool parent = figures->figures[size_t(o.figure)].woman || g.chance(.3f);
            c = One();
            dress(c, s.month, parent && g.chance(.45f));
            c.lead = int(k);
            c.side = g.chance(.5f) ? 1.f : -1.f;
            c.p = o.p + perpR(o.d) * (c.side * .5f);
            if (!w.solid.room(c.p, .2f)) c.p = o.p - o.d * .7f;
            c.d = o.d;
            c.v = o.pace = std::min(o.pace, c.pace);
            c.z = o.z;
            c.on = true;
            break;
        }
    }
    auto around = [&] {
        here.clear();
        for (auto& o : all) here.push_back({o.on ? o.p : vec2(1e6f, 1e6f), .24f});
    };
    auto stayers = [&] {
        const Rng own = g;
        for (auto& v : shown) v.clear();
        residents(s, reach, busy);
        g = own;
        self = SIZE_MAX;
        if (!s.visitor) return;
        self = here.size();
        here.push_back({*s.visitor, .3f});
    };
    auto move = [&](float dt) {
        for (size_t k = 0; k < all.size(); k++) {
            One& o = all[k];
            if (!o.on) {
                o.lead = -1;
                continue;
            }
            if (o.lead >= 0) {
                if (!all[size_t(o.lead)].on) o.on = false;
                else follow(w, k, dt);
            } else if (o.way.empty() && o.pause <= 0) {
                if (first) o.on = onward(o);
                else ask(k, o, false);
            } else walk(w, k, dt, cars);
            if (length(o.p - at) > reach * 1.2f || (k >= n && !w.sees(s.eye, toWorld(o.p, o.z + 1.3f)))) o.on = false;
            here[k] = {o.on ? o.p : vec2(1e6f, 1e6f), .24f};
            o.z += (w.footAt(o.p) - o.z) * std::min(1.f, dt * 9);
            feel(w, o, dt);
            glance(s, o, dt);
            o.stand = clampv(o.stand + (o.v < .25f ? 1.f : -1.f) * dt / .35f, 0.f, 1.f);
        }
    };
    around();
    stayers();
    if (first)
        for (int k = 0; k < 24; k++) move(.05f);
    else if (!s.still)
        for (float t = std::min(s.dt, .1f); t > 1e-4f; t -= .05f) {
            crossing.clear();
            move(std::min(t, .05f));
        }
    notice(w, s);
    const vec2 lens = toMap(s.eye);
    for (auto& o : all) {
        if (!o.on || (s.still && s.height < 4 && length(o.p - lens) < 5))
            continue;  // nobody walks past a saved picture
        Shown q;
        q.p = toWorld(o.p, o.z);
        q.yaw = yawTo(o.d);
        q.seed = o.seed;
        q.pose.now = {o.walk, o.phase};
        q.pose.next = {o.rest, s.time / figures->clips[size_t(o.rest)].seconds + o.seed * 53};
        q.pose.over = smoothst(0, 1, o.stand);
        q.pose.look = o.look;
        q.pose.stoop = .3f * ageOf(figures->figures[size_t(o.figure)], o.seed);
        q.pose.ahead = o.ahead;
        q.pose.side = o.cant;
        live(s, o.seed, q.pose);
        q.was.next({q.p, q.yaw}, o.was);
        shown[size_t(o.figure)].push_back(q);
    }
    if (s.still) g = keep;
}

}  // namespace vv
