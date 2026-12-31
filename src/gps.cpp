#include "gps.h"

#include <algorithm>
#include <cmath>

namespace vv {

void Gps::draw(Ui& u, const Text& f, const World& w, const Stories& s, vec2 at, float yaw, const std::string& street, float night) {
    const Look look = Look::at(night);
    auto shade = [&](Color day, Color dark) { return mix(day, dark, look.night).withA(255); };
    constexpr float K = 3.3f, CY = H * .64f;  // dots for a metre; the car stands below the middle, to see farther ahead
    const vec2 ahead(std::sin(yaw), std::cos(yaw)), right(ahead.y, -ahead.x);
    auto P = [&](vec2 p) {
        p = p - at;
        return vec2(W * .5f + dot(p, right) * K, CY - dot(p, ahead) * K);
    };
    const float far = std::hypot(float(W) / 2, CY) / K + 4;
    const vec2 lo = at - vec2(far, far), hi = at + vec2(far, far);
    u.box(0, 0, W, H, 0, shade(Color(248, 243, 232), Color(19, 15, 12)));

    const Color wall = shade(Color(222, 209, 184), Color(42, 34, 28)), known = shade(Color(208, 128, 98), Color(108, 58, 44));
    if (houses.size() > 900) houses.clear();
    for (size_t k = 0; k < w.buildings.size(); k++) {
        const Building& b = w.buildings[k];
        if (length(b.c - at) > far + 30 || b.fp.size() < 3) continue;
        const auto [it, fresh] = houses.try_emplace(k);
        if (fresh) {
            Poly p;
            p.outer = b.fp;
            Ring v;
            std::vector<uint32_t> i;
            triangulate(p, v, i);
            for (uint32_t c : i) it->second.push_back(v[c]);
        }
        const auto& t = it->second;
        for (size_t c = 0; c + 2 < t.size(); c += 3) u.tri(P(t[c]), P(t[c + 1]), P(t[c + 2]), b.landmark ? known : wall);
    }
    // the streets: first all their pale edges, then the small ones and on top of them the large ones
    const Color edge = shade(Color(252, 249, 241), Color(11, 8, 7));
    struct Kind {
        Color c;
        float wide;
    };
    const Kind KINDS[] = {{shade(Color(205, 190, 150), Color(98, 86, 66)), 2.4f},
                          {shade(Color(140, 184, 118), Color(70, 112, 70)), 4.6f},
                          {shade(Color(98, 156, 92), Color(82, 138, 82)), 5.6f},
                          {shade(Color(58, 120, 72), Color(96, 170, 104)), 6.4f}};
    for (int pass = -1; pass < 4; pass++)
        for (const Road& r : w.roads) {
            if (r.cls > RC::Track || r.hi.x < lo.x || r.lo.x > hi.x || r.hi.y < lo.y || r.lo.y > hi.y) continue;
            const int kind = r.cls == RC::Track ? 0 : r.cls <= RC::Secondary ? 3 : r.cls <= RC::Tertiary ? 2 : 1;
            if (pass >= 0 && kind != pass) continue;
            const float wide = (KINDS[kind].wide + (pass < 0 ? 2.4f : 0)) * K;
            for (size_t i = 0; i + 1 < r.v.size(); i++) {
                const vec2 a = w.rv[size_t(r.v[i])].p, b = w.rv[size_t(r.v[i + 1])].p;
                if (std::min(length(a - at), length(b - at)) > far + length(b - a)) continue;
                u.strand(P(a), P(b), wide, pass < 0 ? edge : KINDS[kind].c);
            }
        }
    for (const auto& o : s.all) {
        const vec2 p = P(o.at);
        if (p.x > 26 && p.x < W - 26 && p.y > 26 && p.y < H - 26) u.heart(p.x, p.y, 12, o.read ? shade(Color(196, 140, 136), Color(150, 96, 92)) : RED);
    }
    // the car
    const vec2 c(W * .5f, CY);
    for (int k = 0; k < 2; k++) {
        const float g = k ? 0 : 5;
        const Color ink = k ? shade(RED, Color(232, 96, 88)) : shade(Color(252, 249, 241), Color(11, 8, 7));
        const vec2 tip = c + vec2(0, -24), l = c + vec2(-15, 15), r = c + vec2(15, 15), in = c + vec2(0, 7);
        if (g > 0) u.strand(tip, l, 2 * g, ink), u.strand(tip, r, 2 * g, ink), u.strand(l, in, 2 * g, ink), u.strand(r, in, 2 * g, ink);
        u.tri(tip, l, in, ink), u.tri(tip, in, r, ink);
    }
    // a seam round the edge, as on the panels
    const Color seam = shade(RED, Color(214, 128, 118));
    auto sew = [&](vec2 a, vec2 b) {
        const float d = length(b - a);
        const int n = int(d / 15);
        for (int k = 0; k < n; k++) u.strand(mix(a, b, (float(k) + .16f) / float(n)), mix(a, b, (float(k) + .72f) / float(n)), 2.4f, seam);
    };
    sew({9, 9}, {W - 9, 9}), sew({W - 9, 9}, {W - 9, H - 9}), sew({W - 9, H - 9}, {9, H - 9}), sew({9, H - 9}, {9, 9});
    if (street.empty()) return;
    const float size = std::min(29.f, (W - 90.f) / f.width(street, 1, Text::SERIF_BOLD)), wide = f.width(street, size, Text::SERIF_BOLD);
    u.box(20, 19, wide + 32, 46, 9, shade(Color(253, 250, 243), Color(34, 27, 22)));
    u.text(36, 52, size, street, look.ink, 0, Text::SERIF_BOLD);
}

}  // namespace vv
