#include "sound.h"

#include <algorithm>
#include <atomic>
#include <cmath>

#include "renderer.h"
#include "sun.h"
#include "traffic.h"
#include "world.h"
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#elif defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <mutex>
#include <thread>
#endif

namespace vv {

// ---------------------------------------------------------------- what the sounds are made of
namespace {
constexpr float RATE = float(Sound::RATE);

struct Noise {
    uint32_t s;
    explicit Noise(uint32_t seed) : s(seed * 2654435761u | 1) {}
    uint32_t next() { return s ^= s << 13, s ^= s >> 17, s ^= s << 5; }
    float f() { return float(next() >> 8) / 16777216.f; }  // 0 to 1
    float white() { return f() * 2 - 1; }
    float range(float a, float b) { return a + (b - a) * f(); }
};
struct Pass {  // two poles: what is below the pitch, round it, or above it
    float low = 0, band = 0;
    float high = 0;
    void put(float x, float pitch, float narrow) {
        const float f = 2 * std::sin(PI * std::min(pitch, RATE * .22f) / RATE);
        low += f * band;
        high = x - low - narrow * band;
        band += f * high;
    }
};
// Slow ups and downs that end where they began: a few waves whose lengths fit into the loop.
struct Swell {
    float phase[5], share[5];
    int turns[5];
    Swell(Noise& n, int from, int to) {
        for (int k = 0; k < 5; k++)
            phase[k] = n.f(), share[k] = n.range(.4f, 1), turns[k] = from + int(n.f() * float(to - from + 1));
    }
    float at(float t) const {  // t from 0 to 1, about 0 to 1
        float s = 0, all = 0;
        for (int k = 0; k < 5; k++)
            s += share[k] * std::sin(2 * PI * (t * float(turns[k]) + phase[k])), all += share[k];
        return clampv(.5f + .75f * s / all, 0.f, 1.f);
    }
};
// The end of the noise is laid over its beginning, so that nobody hears where it starts again.
std::vector<float> closed(std::vector<float> v, size_t over) {
    const size_t n = v.size() - over;
    for (size_t i = 0; i < over; i++) {
        const float t = float(i) / float(over);
        v[i] = v[i] * std::sqrt(t) + v[n + i] * std::sqrt(1 - t);
    }
    v.resize(n);
    return v;
}
void level(std::vector<float>& v, float peak) {
    float m = 1e-6f;
    for (float x : v) m = std::max(m, std::fabs(x));
    for (float& x : v) x *= peak / m;
}
// A whistle that glides from one pitch to another; `rough` lets it tremble.
void whistle(std::vector<float>& v, float from, float to, float at, float lasts, float loud, float rough = 0,
             float bow = 0, float over = .12f) {
    const size_t a = size_t(at * RATE), n = size_t(lasts * RATE);
    if (v.size() < a + n) v.resize(a + n, 0.f);
    float p = 0;
    for (size_t i = 0; i < n; i++) {
        const float t = float(i) / float(n), s = float(i) / RATE;
        const float pitch = lerp(from, to, t) + bow * std::sin(PI * t) + rough * std::sin(2 * PI * 62 * s);
        p += pitch / RATE;
        const float shape = std::sin(PI * std::pow(t, .6f));
        v[a + i] += loud * shape * (std::sin(2 * PI * p) + over * std::sin(4 * PI * p));
    }
}
}  // namespace

std::vector<float> Sound::loop(Loop k) {
    static const float LONG[LOOPS] = {8, 7, 5, 8, 4, 4};
    const size_t all = size_t(LONG[k] * RATE), over = size_t(RATE / 2), n = k == CRICKETS ? 0 : all + over;
    std::vector<float> v(n);
    Noise r(uint32_t(k) + 11);
    Pass a, b;
    const Swell slow(r, 1, 4), quick(r, 40, 90);
    for (size_t i = 0; i < n; i++) {
        const float t = float(i) / float(all), s = slow.at(t);
        switch (k) {
            case WIND:
                a.put(r.white(), 130 + 260 * s, 1.1f);
                b.put(a.low, 900, 1.4f);
                v[i] = b.low * (.45f + .55f * s);
                break;
            case LEAVES: {
                const float q = quick.at(t);
                a.put(r.white(), 3300 + 1500 * s, .9f);
                b.put(a.band, 1500, 1.3f);
                v[i] = b.high * (.3f + .7f * s) * (.7f + .3f * q);
                break;
            }
            case WATER:
                a.put(r.white(), 1500, .8f);
                b.put(a.band, 500, 1.2f);
                v[i] = b.high * .16f;
                break;
            case ROAD:
                a.put(r.white(), 190 + 120 * s, 1.2f);
                b.put(r.white(), 620, 1.1f);
                v[i] = a.low * (.6f + .4f * s) + b.band * .1f * s;
                break;
            default:  // PASSING: tyres on the road, and a little of the engine
                a.put(r.white(), 760, .9f);
                b.put(r.white(), 160, .8f);
                v[i] = a.band * .55f + b.low * .8f + .05f * std::sin(2 * PI * t * 4 * 74) +
                       .03f * std::sin(2 * PI * t * 4 * 148);
        }
    }
    if (n) v = closed(std::move(v), over);
    else v.assign(all, 0.f);
    // What has a beginning and an end of its own may run over the end of the loop into its beginning.
    if (k == WATER)
        for (int d = 0; d < int(LONG[k] * 95); d++) {  // drops: each a small bell that rises as the bubble closes
            const size_t at = size_t(r.f() * float(all));
            const float pitch = r.range(420, 2100), fade = r.range(70, 260),
                        loud = r.range(.08f, .5f) * std::sqrt(500 / pitch);
            float p = 0;
            for (size_t i = 0; i < size_t(.05f * RATE); i++) {
                const float s = float(i) / RATE;
                p += pitch * (1 + 5 * s) / RATE;
                v[(at + i) % all] += loud * std::exp(-fade * s) * std::sin(2 * PI * p) * std::min(1.f, s * 900);
            }
        }
    if (k == CRICKETS)
        for (int c = 0; c < 5; c++) {  // three short pulses, a rest, and that from several of them
            const float pitch = r.range(4050, 4700), loud = r.range(.25f, 1), every = LONG[k] / float(5 + c % 3),
                        first = r.f() * every;
            for (int m = 0; m < 5 + c % 3; m++)
                for (int p = 0; p < 3; p++) {
                    const size_t at = size_t((first + every * float(m) + .043f * float(p)) * RATE),
                                 len = size_t(.026f * RATE);
                    for (size_t i = 0; i < len; i++)
                        v[(at + i) % all] +=
                            loud * std::sin(PI * float(i) / float(len)) * std::sin(2 * PI * pitch * float(i) / RATE);
                }
        }
    level(v, .9f);
    return v;
}

std::vector<float> Sound::call(Call k, int which) {
    std::vector<float> v;
    Noise r(uint32_t(k) * 31 + uint32_t(which) * 7 + 5);
    switch (k) {
        case SPARROW: {  // one or two dry chirps
            float t = 0;
            for (int i = 0, n = 1 + which % 3; i < n; i++) {
                const float p = r.range(3100, 4300);
                whistle(v, p * 1.12f, p * .86f, t, r.range(.07f, .11f), r.range(.6f, 1), 420, r.range(200, 700), .35f);
                t += r.range(.16f, .34f);
            }
            break;
        }
        case CHIRP: {  // a run of them, as from a hedge full of sparrows
            float t = 0;
            for (int i = 0, n = 5 + which % 5; i < n; i++) {
                const float p = r.range(2900, 4600);
                whistle(v, p, p * r.range(.8f, 1.15f), t, r.range(.05f, .1f), r.range(.25f, .9f), 380,
                        r.range(-300, 600), .3f);
                t += r.range(.09f, .3f);
            }
            break;
        }
        case TIT: {  // tea-cher, tea-cher
            const float high = r.range(5100, 5700), low = r.range(3700, 4100);
            for (int i = 0, n = 3 + which % 3; i < n; i++) {
                whistle(v, high, high * .99f, .34f * float(i), .11f, .8f, 60);
                whistle(v, low, low * 1.01f, .34f * float(i) + .14f, .13f, .9f, 60);
            }
            break;
        }
        case BLACKBIRD: {  // slow, round notes, then a scratchy end
            float t = 0;
            for (int i = 0, n = 4 + which % 3; i < n; i++) {
                const float p = r.range(1650, 2700), len = r.range(.13f, .34f);
                whistle(v, p, p * r.range(.84f, 1.2f), t, len, .95f, 0, r.range(-220, 260), .05f);
                t += len + r.range(.03f, .11f);
            }
            for (int i = 0; i < 4; i++)
                whistle(v, r.range(4200, 6200), r.range(4200, 6200), t += r.range(.04f, .07f), .045f, .3f, 300);
            break;
        }
        case ROBIN: {  // thin and falling, fast
            float t = 0, p = r.range(5600, 6600);
            for (int i = 0, n = 11 + which % 6; i < n; i++) {
                const float to = clampv(p * r.range(.72f, 1.22f), 2400.f, 7000.f), len = r.range(.04f, .15f);
                whistle(v, p, to, t, len, r.range(.3f, .7f), i % 3 ? 0.f : 180.f, r.range(-400, 400), .04f);
                t += len + r.range(0, .05f), p = i % 4 == 3 ? r.range(3000, 6600) : to;
            }
            break;
        }
        case DOVE:  // the collared dove of every Portuguese town: cu-cuu-cu
            for (int i = 0, n = 2 + which % 2; i < n; i++) {
                const float at = 1.38f * float(i), p = 470 + 25 * float(which % 3);
                whistle(v, p * .97f, p, at, .2f, .6f, 0, 12, .22f);
                whistle(v, p, p * 1.02f, at + .27f, .5f, 1, 0, 34, .22f);
                whistle(v, p * .97f, p * .93f, at + .86f, .2f, .55f, 0, 0, .22f);
            }
            break;
        case SWALLOW: {  // a twitter from above
            float t = 0;
            for (int i = 0, n = 9 + which % 7; i < n; i++) {
                const float p = r.range(3300, 6200);
                whistle(v, p, p * r.range(.75f, 1.3f), t, r.range(.03f, .07f), r.range(.25f, .7f), 220);
                t += r.range(.045f, .1f);
            }
            break;
        }
        default:  // a tawny owl, far away: hooo, a rest, hu-hu-hooo
            whistle(v, 760, 790, 0, .75f, .8f, 0, 30, .1f);
            whistle(v, 770, 760, 2.3f, .16f, .5f, 0, 0, .1f);
            for (int i = 0; i < 7; i++)
                whistle(v, 765, 770, 2.6f + .13f * float(i), .15f, .35f + .06f * float(i), 0, 0, .1f);
            whistle(v, 800, 740, 3.5f, .7f, .8f, 14, 25, .1f);
    }
    level(v, .9f);
    return v;
}

// ---------------------------------------------------------------- who plays it
#ifdef __EMSCRIPTEN__
// clang-format off
EM_JS(int, soundOpen, (int rate), {
    const C = window.AudioContext || window.webkitAudioContext;
    if (!C) return 0;
    let c;
    try { c = new C({latencyHint: 'playback'}); } catch (e) { return 0; }
    const all = c.createGain(), glass = c.createBiquadFilter();  // what stands between the ears and the street
    all.gain.value = 0;
    glass.type = 'lowpass', glass.frequency.value = 15000, glass.Q.value = .5;
    all.connect(glass).connect(c.destination);
    const s = Module.sound = {c, all, glass, rate, loops: [], calls: {}, wake: () => { if (c.state !== 'running' && !document.hidden) c.resume().catch(() => {}); }, seen: () => { (document.hidden ? c.suspend() : c.resume()).catch(() => {}); }};
    try { navigator.audioSession.type = 'playback'; } catch (e) {}  // whoever turns it on wants to hear it, also on an iPhone that is set to silent
    s.buffer = (at, n) => { const b = c.createBuffer(1, n, rate); b.getChannelData(0).set(HEAPF32.subarray(at >> 2, (at >> 2) + n)); return b; };
    for (const e of ['pointerup', 'keydown', 'touchend']) addEventListener(e, s.wake);  // some browsers wait for the next touch
    document.addEventListener('visibilitychange', s.seen);                              // nobody wants to hear a page in the background
    s.wake();
    all.gain.setTargetAtTime(1, c.currentTime, .6);
    return 1;
});
EM_JS(void, soundLoop, (const float* at, int n), {
    const s = Module.sound, b = s.buffer(at, n), join = s.c.createChannelMerger(2), pair = [];
    for (const side of [0, 1]) {  // the same noise from two places of the loop, one for each ear
        const from = s.c.createBufferSource(), g = s.c.createGain();
        from.buffer = b, from.loop = true, g.gain.value = 0;
        from.connect(g).connect(join, 0, side);
        from.start(0, side * b.duration * .43);
        pair.push(g.gain);
    }
    join.connect(s.all);
    s.loops.push(pair);
});
EM_JS(void, soundGain, (int k, float left, float right), {
    const s = Module.sound, t = s.c.currentTime, pair = s.loops[k];
    if (!pair) return;
    [left, right].forEach((v, side) => { const g = pair[side]; g.cancelScheduledValues(t); g.setTargetAtTime(v, t, .25); });
});
EM_JS(void, soundCall, (int id, const float* at, int n, float left, float right, float pitch), {
    const s = Module.sound, b = s.calls[id] = s.calls[id] || s.buffer(at, n);
    if (s.c.state !== 'running') return;
    const join = s.c.createChannelMerger(2), from = s.c.createBufferSource();
    from.buffer = b, from.playbackRate.value = pitch;
    [left, right].forEach((v, side) => { const g = s.c.createGain(); g.gain.value = v; from.connect(g).connect(join, 0, side); });
    join.connect(s.all);
    from.onended = () => join.disconnect();
    from.start();
});
EM_JS(void, soundGlass, (int on), {
    const s = Module.sound, f = s.glass.frequency;
    f.cancelScheduledValues(s.c.currentTime);
    f.setTargetAtTime(on ? 300 : 15000, s.c.currentTime, .12);
});
EM_JS(int, soundKnows, (int id), { return Module.sound.calls[id] ? 1 : 0; });
EM_JS(void, soundClose, (), {
    const s = Module.sound;
    Module.sound = null;
    for (const e of ['pointerup', 'keydown', 'touchend']) removeEventListener(e, s.wake);
    document.removeEventListener('visibilitychange', s.seen);
    s.all.gain.setTargetAtTime(0, s.c.currentTime, .08);
    try { navigator.audioSession.type = 'auto'; } catch (e) {}
    setTimeout(() => s.c.close().catch(() => {}), 400);
});
// clang-format on
struct Sound::Player {
    ~Player() { soundClose(); }
    int made = 0;           // of the loops
    float sent[LOOPS][2] = {};
    bool open() { return soundOpen(Sound::RATE); }
    void more() {  // one with each picture, so that the town does not stand still
        if (made == LOOPS) return;
        const auto v = Sound::loop(Loop(made++));
        soundLoop(v.data(), int(v.size()));
    }
    void gain(int k, float left, float right) {
        float* s = sent[k];
        if (k >= made || !(left >= 0 && right >= 0)) return;
        if (std::fabs(left - s[0]) + std::fabs(right - s[1]) < .003f && (left + right > 0 || s[0] + s[1] == 0)) return;
        soundGain(k, s[0] = left, s[1] = right);
    }
    void call(Call k, int which, float left, float right, float pitch) {
        const int id = int(k) * 8 + which;
        std::vector<float> v;
        if (!soundKnows(id)) v = Sound::call(k, which);
        soundCall(id, v.data(), int(v.size()), left, right, pitch);
    }
    void hush(bool) {}  // the page sees to that itself
    bool shut = false;
    void glass(bool on) {
        if (on != shut) soundGlass(shut = on);
    }
};
#elif defined(_WIN32)
struct Sound::Player {
    static constexpr int FRAMES = 1024, PARTS = 5;
    std::vector<float> loops[LOOPS];
    std::vector<std::vector<float>> songs{size_t(CALLS) * 8};
    std::atomic<float> want[LOOPS][2] = {};
    std::atomic<bool> quiet{false}, over{false}, shut{false};
    struct Voice {
        const std::vector<float>* v;
        double at, step;
        float left, right;
    };
    std::vector<Voice> voices;
    std::mutex gate;
    HWAVEOUT out = nullptr;
    HANDLE done = nullptr;
    std::thread hand;
    WAVEHDR head[PARTS] = {};
    std::vector<int16_t> data[PARTS];

    ~Player() {
        over = true;
        if (hand.joinable()) SetEvent(done), hand.join();
        if (out) {
            waveOutReset(out);
            for (auto& h : head)
                if (h.dwFlags & WHDR_PREPARED) waveOutUnprepareHeader(out, &h, sizeof h);
            waveOutClose(out);
        }
        if (done) CloseHandle(done);
    }
    bool open() {
        WAVEFORMATEX f = {};
        f.wFormatTag = WAVE_FORMAT_PCM;
        f.nChannels = 2;
        f.nSamplesPerSec = Sound::RATE;
        f.wBitsPerSample = 16;
        f.nBlockAlign = 4;
        f.nAvgBytesPerSec = Sound::RATE * 4;
        done = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        if (!done || waveOutOpen(&out, WAVE_MAPPER, &f, DWORD_PTR(done), 0, CALLBACK_EVENT) != MMSYSERR_NOERROR)
            return out = nullptr, false;
        for (int k = 0; k < LOOPS; k++) loops[k] = Sound::loop(Loop(k));
        for (int k = 0; k < PARTS; k++) {
            data[k].assign(FRAMES * 2, 0);
            head[k].lpData = (LPSTR)data[k].data();
            head[k].dwBufferLength = FRAMES * 4;
            waveOutPrepareHeader(out, &head[k], sizeof head[k]);
            head[k].dwFlags |= WHDR_DONE;
        }
        hand = std::thread([this] { run(); });
        return true;
    }
    void run() {
        float now[LOOPS][2] = {}, all = 0, dull = 0, slow[2][2] = {};
        size_t at[LOOPS][2] = {};
        for (int k = 0; k < LOOPS; k++) at[k][1] = size_t(float(loops[k].size()) * .43f);
        std::vector<float> mix(FRAMES * 2);
        while (!over) {
            for (int p = 0; p < PARTS && !over; p++) {
                if (!(head[p].dwFlags & WHDR_DONE)) continue;
                std::fill(mix.begin(), mix.end(), 0.f);
                for (int k = 0; k < LOOPS; k++)
                    for (int s : {0, 1}) {
                        const float to = want[k][s], step = (to - now[k][s]) * .12f / FRAMES;
                        if (to < 1e-4f && now[k][s] < 1e-4f) continue;
                        for (int i = 0; i < FRAMES; i++) {
                            mix[size_t(i) * 2 + size_t(s)] += loops[k][at[k][s]] * (now[k][s] += step);
                            if (++at[k][s] >= loops[k].size()) at[k][s] = 0;
                        }
                    }
                {
                    const std::lock_guard<std::mutex> hold(gate);
                    for (auto& o : voices)
                        for (int i = 0; i < FRAMES && o.at + 1 < double(o.v->size()); i++, o.at += o.step) {
                            const size_t n = size_t(o.at);
                            const float x = lerp((*o.v)[n], (*o.v)[n + 1], float(o.at - double(n)));
                            mix[size_t(i) * 2] += x * o.left, mix[size_t(i) * 2 + 1] += x * o.right;
                        }
                    voices.erase(std::remove_if(voices.begin(), voices.end(),
                                                [](const Voice& o) { return o.at + 1 >= double(o.v->size()); }),
                                 voices.end());
                }
                for (int i = 0; i < FRAMES * 2; i++) {
                    if (!(i & 1)) {
                        all += ((quiet ? 0.f : 1.f) - all) * 6 / RATE;
                        dull += ((shut ? 1.f : 0.f) - dull) * 8 / RATE;
                    }
                    float &a = slow[i & 1][0], &b = slow[i & 1][1], x = mix[size_t(i)];
                    a += (x - a) * .057f, b += (a - b) * .057f;  // nothing much above 300 Hz comes through the glass
                    data[p][size_t(i)] = int16_t(std::tanh(lerp(x, b, dull) * all) * 32000);
                }
                waveOutWrite(out, &head[p], sizeof head[p]);
            }
            WaitForSingleObject(done, 200);
        }
    }
    void gain(int k, float left, float right) { want[k][0] = left, want[k][1] = right; }
    void call(Call k, int which, float left, float right, float pitch) {
        auto& v = songs[size_t(k) * 8 + size_t(which)];
        if (v.empty()) v = Sound::call(k, which);  // never touched again once it is there
        const std::lock_guard<std::mutex> hold(gate);
        voices.push_back({&v, 0, double(pitch), left, right});
    }
    void hush(bool q) { quiet = q; }
    void glass(bool on) { shut = on; }
    void more() {}
};
#else
struct Sound::Player {  // elsewhere one would need a library for it
    bool open() { return false; }
    void gain(int, float, float) {}
    void call(Call, int, float, float, float) {}
    void hush(bool) {}
    void glass(bool) {}
    void more() {}
};
#endif

Sound::Sound() = default;
Sound::~Sound() = default;

bool Sound::turn(bool to) {
    if (to == on()) return true;
    if (!to) {
        player.reset();
        water = {}, green = {};
        return true;
    }
    auto p = std::make_unique<Player>();
    if (!p->open()) return false;
    player = std::move(p);
    for (auto& l : loud) l[0] = l[1] = 0;
    gust = 0, gustAt = 7, told = 0, bird = 1.5f, since = 0;
    return true;
}
void Sound::hush(bool quiet) {
    if (player) player->hush(quiet);
}
float Sound::roll() {
    dice ^= dice << 13, dice ^= dice >> 17, dice ^= dice << 5;
    return float(dice >> 8) / 16777216.f;
}

// ---------------------------------------------------------------- what is to be heard at a place
static constexpr float SQUARE = 32;
static constexpr int ACROSS = int(2 * (MODEL_RADIUS + 64) / SQUARE) + 1;
void Sound::survey(const World& w) {
    green.assign(size_t(ACROSS) * ACROSS, 0);
    for (int t = 0; t < I_TREES; t++)
        for (auto& c : w.chunks) {
            const Range& r = c.inst[size_t(t)];
            for (uint32_t k = t == I_SHRUB ? r.count : 0; k < r.count; k++) {
                const vec2 p = toMap(w.inst[r.first + k].p);
                const int i = int((p.x + MODEL_RADIUS + 64) / SQUARE), j = int((p.y + MODEL_RADIUS + 64) / SQUARE);
                if (i >= 0 && j >= 0 && i < ACROSS && j < ACROSS)
                    if (uint8_t& n = green[size_t(j) * ACROSS + size_t(i)]; n < 250) n++;
            }
        }
    for (auto& d : w.drawn)
        if (d.kind == "monument")
            if (const std::string m = d.f->get("model");
                m == "fountain" || m == "lady fountain")
                water.push_back({d.c, 1});
    for (auto& s : w.streams)
        if (!s.culvert)
            for (size_t i = 0; i < s.p.size(); i += 2) water.push_back({s.p[i], s.river ? .5f : .34f});
}
float Sound::trees(vec2 p) const {
    const float x = (p.x + MODEL_RADIUS + 64) / SQUARE - .5f, y = (p.y + MODEL_RADIUS + 64) / SQUARE - .5f;
    const int i = int(std::floor(x)), j = int(std::floor(y));
    float s = 0;
    for (int b : {0, 1})
        for (int a : {0, 1})
            if (i + a >= 0 && j + b >= 0 && i + a < ACROSS && j + b < ACROSS)
                s += float(green[size_t(j + b) * ACROSS + size_t(i + a)]) * (a ? x - float(i) : 1 - x + float(i)) *
                     (b ? y - float(j) : 1 - y + float(j));
    return clampv(s / 9, 0.f, 1.f);
}

void Sound::listen(const World& w, const Traffic& cars, const Env& e, vec2 at, float high, float yaw, bool inside,
                   float dt) {
    if (!player) return;
    player->more();
    player->glass(inside);
    if (green.empty()) survey(w);
    // a gust now and then; between them there is hardly any wind
    since += dt;
    if (since > gustAt + gustLong) since = 0, gustAt = lerp(16.f, 46.f, roll()), gustLong = lerp(6.f, 13.f, roll());
    const float g = since > gustAt ? (since - gustAt) / gustLong : 0;
    gust = g > 0 ? std::pow(std::sin(PI * g), 2.f) * (.7f + .3f * std::sin(since * 2.1f)) : 0;
    bird -= dt;
    told -= dt;
    if (told > 0 && bird > 0) return;

    float rise, down;
    riseSet(e.month, e.day, 41.65, -8.436, rise, down);
    const bool summer = e.month >= 5 && e.month <= 9;
    const float up = smoothst(6.f, 90.f, high), close = 1 - smoothst(12.f, 70.f, high), leafy = trees(at);
    const vec2 right(std::cos(yaw), -std::sin(yaw));
    auto sides = [&](vec2 p, float& l, float& r) {  // which ear is nearer to it
        const vec2 d = p - at;
        const float turn = length(d) > .5f ? dot(d, right) / length(d) : 0;
        l = std::sqrt(.5f * (1 - .8f * turn)), r = std::sqrt(.5f * (1 + .8f * turn));
    };
    if (told <= 0) {
        told = .2f;
        for (auto& l : loud) l[0] = l[1] = 0;
        auto both = [&](Loop k, float v) { loud[k][0] += v, loud[k][1] += v; };
        both(WIND, .05f + .22f * up + gust * (.16f + .2f * up));
        both(LEAVES, close * leafy * (.025f + .26f * gust));
        const float night = e.hours > down + .8f || e.hours < rise - .8f ? 1.f : 0.f;
        if (summer) both(CRICKETS, night * close * (.012f + .035f * leafy));
        for (auto& f : water) {
            const float d = std::sqrt(dot(f.p - at, f.p - at) + high * high);
            if (d > 60) continue;
            const float v = .34f * f.strong / (1 + d * d / 40);
            float l, r;
            sides(f.p, l, r);
            loud[WATER][0] = std::max(loud[WATER][0], v * l), loud[WATER][1] = std::max(loud[WATER][1], v * r);
        }
        // the hum of the busier streets: more by day, and from above from all of them together
        const float busy = e.hours > 7 && e.hours < 21 ? 1.f : .3f;
        float hum = 0;
        for (auto& r : w.roads) {
            if (r.cls > RC::Secondary || r.lo.x - 260 > at.x || r.hi.x + 260 < at.x || r.lo.y - 260 > at.y ||
                r.hi.y + 260 < at.y)
                continue;
            float best = 1e9f;
            for (size_t i = 0; i + 1 < r.v.size(); i++)
                best = std::min(best, distToSegment(at, w.rv[size_t(r.v[i])].p, w.rv[size_t(r.v[i + 1])].p));
            hum = std::max(hum, 1 / (1 + (best + high * .5f) / 45));
        }
        both(ROAD, busy * (.02f + .13f * hum));
        // the cars that come by
        for (auto& c : cars.bodies) {
            const float d = std::sqrt(dot(c.p - at, c.p - at) + high * high);
            if (d > 70 || c.v < .5f || c.own) continue;
            float l, r;
            sides(c.p, l, r);
            const float v = .5f * std::min(c.v / 12, 1.2f) / (1 + d * d / 50);
            loud[PASSING][0] = std::max(loud[PASSING][0], v * l), loud[PASSING][1] = std::max(loud[PASSING][1], v * r);
        }
        if (inside) {  // the hush of a closed car, and of the street only what comes through
            for (int k : {WIND, LEAVES, CRICKETS})
                for (float& v : loud[k]) v = 0;
            for (float& v : loud[WATER]) v *= .3f;
            for (float& v : loud[ROAD]) v = .09f + .8f * v;
        }
        for (int k = 0; k < LOOPS; k++) player->gain(k, loud[k][0], loud[k][1]);
    }
    if (inside) bird = std::max(bird, 1.5f);
    if (bird > 0) return;
    // birds: most in the first hours of the day and in spring, and none far above the roofs
    const bool light = e.hours > rise - .6f && e.hours < down + .2f;
    const float season = e.month >= 3 && e.month <= 7 ? 1.f : e.month >= 8 && e.month <= 10 ? .6f : .4f;
    const float early = light && e.hours < rise + 2.5f ? 1.6f : 1.f;
    bird = lerp(1.2f, 7.5f, roll()) / (season * early * (.35f + .65f * leafy)) + (light ? 0.f : 24.f);
    if (close < .05f) return;
    Call who = SPARROW;
    const float q = roll();
    if (!light) {
        if (leafy < .45f) return;
        who = OWL;
    } else if (q < .3f) who = CHIRP;
    else if (q < .55f) who = SPARROW;
    else if (q < .67f) who = DOVE;
    else if (q < .8f) who = e.month >= 2 && e.month <= 7 ? BLACKBIRD : ROBIN;
    else if (q < .9f) who = e.month >= 1 && e.month <= 6 ? TIT : ROBIN;
    else who = e.month >= 4 && e.month <= 9 ? SWALLOW : SPARROW;
    const float turn = roll() * 2 * PI, away = who == OWL ? 90 : lerp(9.f, 48.f, roll());
    float l, r;
    sides(at + vec2(std::sin(turn), std::cos(turn)) * away, l, r);
    const float v = close * (who == OWL ? .9f : who == DOVE ? .55f : .42f) / (1 + away / 7);
    player->call(who, int(roll() * 7.99f), v * l, v * r, lerp(.94f, 1.07f, roll()));
}

}  // namespace vv
