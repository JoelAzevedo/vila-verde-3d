#include "needle.h"

#include <mutex>

namespace vv {

bool Sewing::read() {
    bool ok;
    const std::string text = readFile(findData("start.txt"), &ok);
    std::vector<uint8_t> b;
    unsigned bits = 0;
    int have = 0;
    for (char c : text) {
        const int v = c >= 'A' && c <= 'Z'   ? c - 'A'
                      : c >= 'a' && c <= 'z' ? c - 'a' + 26
                      : c >= '0' && c <= '9' ? c - '0' + 52
                      : c == '+'             ? 62
                      : c == '/'             ? 63
                                             : -1;
        if (v < 0) continue;
        bits = bits << 6 | unsigned(v);
        if ((have += 6) >= 8) b.push_back(uint8_t(bits >> (have -= 8)));
    }
    if (!ok || b.empty()) return false;
    size_t i = 0;
    const auto number = [&] {
        unsigned v = 0;
        for (int s = 0; i < b.size(); s += 7) {
            const uint8_t c = b[i++];
            v |= unsigned(c & 127) << s;
            if (c < 128) break;
        }
        return int(v);
    };
    const auto step = [&] {
        const int v = number();
        return v & 1 ? -(v >> 1) - 1 : v >> 1;
    };
    std::vector<std::array<float, 3>> colours;
    colours.resize(size_t(number()));
    for (auto& c : colours)
        for (float& k : c) k = i < b.size() ? std::pow(float(b[i++]) / 255, 2.2f) : 0;
    kinds.resize(size_t(number()));
    for (auto& k : kinds) {
        k.w = float(number()) / 10;
        const auto& c = colours[std::min(size_t(number()), colours.size() - 1)];
        std::copy(c.begin(), c.end(), k.c);
        k.yarn = number();
    }
    pieces.resize(size_t(number()));
    for (auto& p : pieces) {
        p.w = number();
        p.h = number();
        const size_t n = size_t(number());
        if (n > b.size()) return false;
        for (auto* a : {&p.x, &p.y, &p.u, &p.v}) a->resize(n);
        p.kind.resize(n);
        int x = 0, y = 0, k = 0;
        for (size_t s = 0; s < n; s++) p.x[s] = int16_t(x += step()), p.y[s] = int16_t(y += step());
        for (size_t s = 0; s < n; s++) p.u[s] = int16_t(step()), p.v[s] = int16_t(step());
        for (size_t s = 0; s < n; s++) p.kind[s] = uint8_t(clampv(k += step(), 0, int(kinds.size()) - 1));
    }
    const auto places = [&](size_t n) {
        std::vector<vec2> p;
        int x = 0, y = 0;
        for (size_t s = 0; s < n && i < b.size(); s++) {
            x += step();
            y += step();
            p.push_back(vec2(float(x), float(y)) / 6);
        }
        return p;
    };
    pencil.resize(size_t(number()));
    for (auto& l : pencil) {
        l.main = number();
        l.p = places(size_t(number()));
    }
    path = places(65);
    return pieces.size() == PIECES && path.size() == 65;
}

namespace {
struct Tables {
    uint8_t shine[4097];  // light to a byte
    float dark[257];      // how much a shadow takes, of what the eye sees
    float fuzz[1024];
    Tables() {
        for (int i = 0; i < 4097; i++) shine[i] = uint8_t(255 * std::pow(float(i) / 4096, 1 / 2.2f) + .5f);
        for (int i = 0; i < 257; i++) dark[i] = 1 - std::pow(1 - float(i) / 256 * .96f, 1 / 2.2f);
        for (int i = 0; i < 1024; i++) fuzz[i] = float(mix64(uint64_t(i) + 71) & 65535) / 65535;
    }
};
const Tables& tables() {
    static const Tables t;
    return t;
}
}  // namespace

// A thread is round, has fibres and a sheen, comes out of the cloth and goes back into it, and throws a shadow on what
// lies below. The light comes from above on the left.
Patch Sewing::lay(Picture& pic, int piece, int from, int to, float q) const {
    const Tables& T = tables();
    const Piece& p = pieces[size_t(piece)];
    const vec3 lamp(-.46f, -.58f, .67f), half = normalize(lamp + vec3(0, 0, 1));
    const vec2 m(float(pic.w) / 2, float(pic.h) / 2);
    const auto over = [](uint8_t* c, float r, float g, float b, float a) {
        const float o = a + float(c[3]) / 255 * (1 - a), k = o > 0 ? a / o : 0;
        c[0] = uint8_t(lerp(float(c[0]), r, k) + .5f);
        c[1] = uint8_t(lerp(float(c[1]), g, k) + .5f);
        c[2] = uint8_t(lerp(float(c[2]), b, k) + .5f);
        c[3] = uint8_t(o * 255 + .5f);
    };
    const auto band = [&](int top, int bottom) {
        Patch out;
        for (int n = from; n < to; n++) {
            const size_t s = size_t(n);
            const Kind& kind = kinds[p.kind[s]];
            const float w = kind.w * q, r = w / 2, x0 = m.x + float(p.x[s]) * q / 6, y0 = m.y + float(p.y[s]) * q / 6;
            vec2 d(float(p.u[s]) * q / 6, float(p.v[s]) * q / 6);
            float L = length(d);
            if (L < .01f) d = vec2(1, 0), L = .01f;
            else d = d / L;
            const float all = L + w, taper = std::min(all / 2, kind.yarn ? w * .9f : w * 1.1f);
            const float sx = r * .55f, sy = r * .95f, soft = r * 1.15f, wide = r + soft + sy + 1;  // of the shadow
            const float deep = kind.yarn == 2 ? .42f : .34f, bend = kind.yarn ? .7f : .85f;
            const float cx = x0 + d.x * L / 2, cy = y0 + d.y * L / 2, ax = std::fabs(d.x), ay = std::fabs(d.y);
            const float ex = ax * all / 2 + ay * r + soft + sx + 1, ey = ay * all / 2 + ax * r + soft + sy + 1;
            const int xa = std::max(0, int(cx - ex)), xb = std::min(pic.w, int(cx + ex) + 1);
            const int ya = std::max(top, int(cy - ey)), yb = std::min(bottom, int(cy + ey) + 1);
            if (xa >= xb || ya >= yb) continue;
            out.add(xa, ya, xb, yb);
            const int salt = n * 37;
            const float tone = .93f + .14f * T.fuzz[salt & 1023];
            const auto widthAt = [&](float u) {  // half of it; the ends are round
                float e = std::min(u, all - u);
                if (e <= 0) return 0.f;
                if (e >= taper) return r;
                e = 1 - e / taper;
                return r * std::sqrt(1 - e * e);
            };
            const auto fibre = [&](float j) {
                const int i = int(j);
                return lerp(T.fuzz[(i + salt) & 1023], T.fuzz[(i + 1 + salt) & 1023], j - float(i));
            };
            for (int y = ya; y < yb; y++) {
                uint8_t* c = pic.at(xa, y);
                const float b = float(y) + .5f - y0;
                for (int x = xa; x < xb; x++, c += 4) {
                    const float a = float(x) + .5f - x0, v = b * d.x - a * d.y, u = a * d.x + b * d.y + r;
                    if (std::fabs(v) > wide) continue;
                    const float su = u - sx * d.x - sy * d.y, sv = std::fabs(v + sx * d.y - sy * d.x);
                    const float off = std::max({sv - widthAt(clampv(su, 0.f, all)), -su, su - all});
                    const float dim = clampv(.5f - off / soft, 0.f, 1.f);
                    if (dim > 0) over(c, 26, 17, 9, T.dark[int(dim * dim * (3 - 2 * dim) * deep * 256)]);
                    if (u <= 0 || u >= all) continue;
                    const float h = widthAt(u), cover = clampv(h - std::fabs(v) + .5f, 0.f, 1.f);
                    if (cover <= 0) continue;
                    const float side = clampv(v / std::max(h, .3f), -1.f, 1.f), t = 2 * u / all - 1;
                    const float dive = t * std::fabs(t) * bend, along = std::sqrt(1 - dive * dive / 2);
                    const vec3 nor = normalize(
                        vec3(d.x * dive - d.y * side, d.y * dive + d.x * side, std::sqrt(1 - side * side * .92f)));
                    const float light = std::max(0.f, dot(nor, lamp));
                    const float th = along * (d.x * half.x + d.y * half.y) - dive * .7f * half.z;
                    float k = 1 - th * th, g, sheen;
                    k *= k, k *= k, k *= k;  // to the power of 8
                    if (kind.yarn) {
                        float turn = u / w * (kind.yarn == 2 ? 1.05f : 1.25f) + v / w * 1.25f;
                        turn -= std::floor(turn);
                        g = .7f + .42f * std::sin(turn * PI) * (.86f + .28f * fibre(v / q * 2.2f + u / q * .7f + 64));
                        sheen = k * std::sqrt(k) * nor.z * .13f;
                    } else {
                        g = .86f + .28f * fibre(v / q * 2.6f + 64);
                        sheen = k * k * k * nor.z * .3f;
                    }
                    const float bright = (.4f + 1.02f * light) * g * tone, more = sheen * g;
                    const auto byte = [&](float l) {
                        return float(T.shine[int(clampv(l * bright + more, 0.f, 1.f) * 4096)]);
                    };
                    over(c, byte(kind.c[0]), byte(kind.c[1]), byte(kind.c[2]), cover);
                }
            }
        }
        return out;
    };
    Patch all;
    if (to - from < 400) return band(0, pic.h);
    std::mutex one;
    inBands(pic.h, [&](int a, int b) {
        const Patch part = band(a, b);
        const std::lock_guard<std::mutex> hold(one);
        if (part.any()) all.add(part.x0, part.y0, part.x1, part.y1);
    });
    return all;
}

void Sewing::trace(Picture& pic, float q) const {
    const vec2 m(float(pic.w) / 2, float(pic.h) / 2);
    for (auto& l : pencil) {
        const float r = std::max(.5f, (l.main ? 1.2f : .8f) * q);
        for (size_t i = 1; i < l.p.size(); i++) {
            const vec2 a = m + l.p[i - 1] * q, b = m + l.p[i] * q, d = b - a;
            const int xa = std::max(0, int(std::min(a.x, b.x) - r - 1)),
                      xb = std::min(pic.w, int(std::max(a.x, b.x) + r + 2));
            const int ya = std::max(0, int(std::min(a.y, b.y) - r - 1)),
                      yb = std::min(pic.h, int(std::max(a.y, b.y) + r + 2));
            for (int y = ya; y < yb; y++)
                for (int x = xa; x < xb; x++) {
                    const vec2 p = vec2(float(x) + .5f, float(y) + .5f) - a;
                    const float off = length(p - d * clampv(dot(p, d) / std::max(dot(d, d), 1e-6f), 0.f, 1.f));
                    const float cover = clampv(r - off + .5f, 0.f, 1.f);
                    uint8_t* c = pic.at(x, y);
                    c[0] = 112, c[1] = 134, c[2] = 180;
                    c[3] = std::max(c[3], uint8_t(158 * cover));
                }
        }
    }
}

void weave(Picture& p, int X, int Y, int W, int H, float pitch, const Linen& kind, uint64_t seed) {
    const auto noise = [&](uint64_t n) { return float(mix64(seed + n) & 65535) / 65535 - .5f; };
    const auto threads = [&](int count, int length, uint64_t way) {  // how thick each is, `swell` dots apart
        std::vector<std::vector<float>> all(static_cast<size_t>(count));
        for (size_t i = 0; i < all.size(); i++)
            for (int k = 0; k < length; k++) {
                const uint64_t n = way + i * 7919 + uint64_t(k) * 104729;
                all[i].push_back((noise(n) + noise(n + 1) + noise(n + 2)) * .038f);
            }
        return all;
    };
    const auto across = threads(int(float(W) / pitch) + 1, int(float(H) / kind.swell) + 3, 1ull << 32),
               down = threads(int(float(H) / pitch) + 1, int(float(W) / kind.swell) + 3, 2ull << 32);
    const auto thick = [&](const std::vector<float>& t, float at) {
        const float a = at / kind.swell, f = a - std::floor(a);
        return lerp(t[size_t(a)], t[size_t(a) + 1], f * f * (3 - 2 * f));
    };
    const auto fold = [&](int at, int all, float d) {
        if (!kind.folded) return 0.f;
        const float t = float(at) / float(all) - .5f, a = t * 70, b = (t - .012f) * 60, c = t * 4;
        return d * std::exp(-a * a) - d * .8f * std::exp(-b * b) + d * .35f * std::tanh(t * 9) * std::exp(-c * c);
    };
    struct Column {
        size_t i;
        float side, fold;
    };
    std::vector<Column> column;
    for (int x = 0; x < W; x++) {
        const float a = float(x) / pitch, s = 2 * (a - std::floor(a)) - 1;
        column.push_back({size_t(a), 1 - s * s, fold(x, W, .035f)});
    }
    inBands(H, [&](int from, int to) {
        for (int y = from; y < to; y++) {
            const float b = float(y) / pitch, s = 2 * (b - std::floor(b)) - 1, up = 1 - s * s, fy = fold(y, H, .03f);
            const size_t j = size_t(b);
            uint8_t* c = p.at(X, Y + y);
            for (int x = 0; x < W; x++, c += 4) {
                const Column& at = column[size_t(x)];
                const bool over = (at.i + j) & 1;
                const float top = over ? up * (.62f + .38f * at.side) : at.side * (.62f + .38f * up),
                            t = over ? thick(down[j], float(x)) : thick(across[at.i], float(y));
                const float grain = (float(mix64(uint64_t(y) << 20 | uint64_t(x)) & 255) / 255 - .5f) * .02f;
                const float v = (1 - kind.deep * (1 - top) + t) * (1 + at.fold + fy) + grain;
                for (int k = 0; k < 3; k++) c[k] = uint8_t(clampv(kind.c[k] * v, 0.f, 255.f));
                c[3] = 255;
            }
        }
    });
}

}  // namespace vv
