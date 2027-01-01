// Vila Verde 3D - window, input, camera, on-screen information and offscreen screenshots.
#include "driving.h"
#include "facade.h"
#include "film.h"
#include "gps.h"
#include "look.h"
#include "onfoot.h"
#include "pace.h"
#include "renderer.h"
#include "search.h"
#include "settings.h"
#include "sound.h"
#include "start.h"
#include "stories.h"
#include "today.h"
#include "toolbar.h"
#include "words.h"
#include <algorithm>
#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <mutex>
#include <sstream>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include <malloc.h>
#include <unistd.h>
#include <emscripten/html5.h>
#define GLFW_INCLUDE_ES3
#include <GLFW/glfw3.h>
#else
#define GLAD_GL_IMPLEMENTATION
#include "glad/gl.h"
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
#endif

#if !VV_ALONE
#include <thread>
#endif

using namespace vv;

#ifdef __EMSCRIPTEN__
EM_JS(void, pageStage, (const char* name, float from, float to, double seconds),
      { Module.stage(UTF8ToString(name), from, to, seconds); });
EM_JS(void, pageCursor, (int hand), { Module.canvas.style.cursor = hand ? 'pointer' : 'auto'; });
EM_JS(void, pageSay, (const char* text), { document.getElementById('said').textContent = UTF8ToString(text); });
EM_JS(void, pageHold, (int on), { Module.hold(on); });
EM_JS(void, pageSearch, (), { Module.search(); });
EM_JS(void, pageFound, (int sign, const char* name, const char* note, int from, int to),
      { Module.found(sign, UTF8ToString(name), UTF8ToString(note), from, to); });
EM_JS(double, pageTime, (),
      { return (document.timeline && document.timeline.currentTime || performance.now()) / 1000; });
#endif

#ifndef VV_VERSION
#define VV_VERSION "development"
#endif
static const char* const VERSION = "Version " VV_VERSION;

struct Place {
    const char *en, *pt;
    vec2 at;
    float h;
    vec2 target;
    float th;
    vec2 foot = {}, look = {};  // where somebody on foot is put down and looks at, if not the same
    float lookH = 0;
};  // heights above local ground
static const Place PLACES[] = {
    {"Overview", "Vista geral", {-560, -820}, 430, {-60, 30}, 0},
    {"Library", "Biblioteca", {15, 55}, 7.5f, {-1, 6}, 5.2f},
    {"Town square", "Praça do Município", {-6, -100}, 9, {-19, -48}, 1, {2, -45}, {-38, -50.6f}, 3},
    {"New parish church", "Igreja nova", {-30, -131.5f}, 5.2f, {-1, -148.6f}, 11},
    {"Chapel of Santo António", "Capela de Santo António", {23, -10.5f}, 2.8f, {41.5f, -1}, 4.2f},
    {"Praça da República", "Praça da República", {96, 78}, 34, {52, 190}, 0, {48, 150}, {65, 186}, 3},
#if !defined(VV_LIGHT) || VV_LIGHT > 600  // these lie further out than the smallest edition reaches
    {"Fairground", "Campo da Feira", {-112, 452}, 19, {-196, 520}, 0, {-128, 470}, {-169, 499}, 2.5f},
#endif
    {"Fire station", "Quartel dos Bombeiros", {-198.5f, 257.5f}, 2.8f, {-215, 267}, 5.5f},
#if !defined(VV_LIGHT) || VV_LIGHT > 600
    {"Hospital", "Hospital da Misericórdia", {205, 425}, 24, {120, 480}, 3, {150, 405}, {107, 430}, 4},
#ifndef VV_LIGHT
    {"Alívio sanctuary", "Santuário do Alívio", {172.5f, -2569}, 3.2f, {183.4f, -2534}, 9},
#endif
    {"Secondary school", "Escola Secundária", {262, -395}, 26, {165, -335}, 2, {244, -371}, {208, -354}, 3},
#endif
};
static const int NPLACES = int(sizeof PLACES / sizeof *PLACES);

// Size of the window in the units of the mouse position, and in pixels. Inside a web page the page decides both.
#ifdef __EMSCRIPTEN__
static int pageW = 1280, pageH = 720;
static void windowSize(GLFWwindow*, int& w, int& h) { w = pageW, h = pageH; }
static void pixelSize(GLFWwindow*, int& w, int& h) { w = pageW, h = pageH; }
#else
static void windowSize(GLFWwindow* win, int& w, int& h) { glfwGetWindowSize(win, &w, &h); }
static void pixelSize(GLFWwindow* win, int& w, int& h) { glfwGetFramebufferSize(win, &w, &h); }
#endif

// How far the camera may go, and how far there is ground under it.
static constexpr float EDGE = MODEL_RADIUS, FAR_OUT = EDGE * 2.2f;

// How one goes about: in the order in which the key F takes them.
enum class Way { Foot, Drone, Car };

struct App {
    GLFWwindow* win = nullptr;
    World world;
    Renderer r;
    Camera cam;
    Env env;
    Today today;
    Sound sound;
    vec2 nowAt[2];  // the button that goes back to the present hour
    bool ready = false, stats = false;
    bool help = false, mini = true, uiOn = true, drag = false, touch = false;
    bool loud = false;  // somebody wanted sound the last time
    struct {
        bool on = false;
        vec2 p;
        float high = 0, yaw = 0, pitch = 0;
        Way way = Way::Foot;
    } back;  // where one was before the page had to begin again
    std::string first;  // the story at whose place one begins: --place, or ?place= in the address of the page
    int labelMode = 0, measure = 0;
    vec3 mA, mB;
    int samples = 24;  // frames averaged into a saved picture
    float live = 0;    // seconds for which the town moves before it is saved, as it does in the window
    float speed = 1, timeS = 0, toast = 0, still = 0;
    double wordAt = 0;
    bool shown = false;  // the page has laid the town open: only from then on can anybody read a line of help
    std::string toastText, street, parish;
    vec2 streetP{1e9f, 0};         // where the name of the street was looked up
    double streetAsked = -1;
    float steep = 0;  // how much the way ahead climbs, metres for each metre
    double mx = 0, my = 0;
    vec2 mouse;
    bool fly = false;
    Camera from, to;
    float flyT = 0, flyD = 1, flyUp = 0;
    float axes[3] = {0, 0, 0};
    vec2 mid;  // middle of the model
    int fbW = 1280, fbH = 720;
    float ui = 1;
    float page = 0;  // pixels per CSS pixel when the program runs inside the web page, which has its own bar; else 0
    bool clockRun = false;

    Stories stories;
    Gps gps;
    // What somebody looks for: the letters so far, what they find, and which of that Enter takes.
    Search search;
    std::string letters;
    std::vector<Search::Hit> hits;
    int hit = 0;
    static constexpr size_t MOST = 6;
    bool onCard = false;                      // the button went down on a card
    Way way = Way::Drone, then = Way::Drone;  // now, and where the flight ends
    bool walks() const { return way == Way::Foot; }
    bool rides() const { return way == Way::Car; }
    Way going() const { return fly ? then : way; }
    OnFoot foot;
    Driving car;
    Chase chase;
    bool leap = false, near = false;  // the key for a jump went down; the right button brings things closer
    float lens = LENS, close = 26;    // vertical angle of the view on foot, and while things are closer
    float zoom = 0, wide = 62;  // how far it has been brought closer in the air and in the car; the usual angle there
    vec3 drift;                 // speed in the air
    static constexpr float LENS = 58;
    float afoot = 1;  // 1 on foot, 0 in the air and in the car, in between while one changes from one to the other

    void say(const std::string& s, float seconds = 2.6f) {
        toastText = s;
        toast = seconds;
    }
    // Held upright, a phone shows little of what lies to the left and right: there the view opens wider, a little less
    // so on foot, where everything is near.
    float opened(float fov) const {
        const float asp = float(fbW) / float(std::max(fbH, 1));
        if (asp >= 1) return fov;
        const float wide =
            2 * std::atan(std::tan(fov * PI / 360) * std::pow(asp, lerp(-.55f, -.488f, afoot))) * 180 / PI;
        return std::min(wide, std::max(fov, 88.f));
    }
    Camera lensed() const {
        Camera c = cam;
        c.fov = opened(c.fov);
        return c;
    }
    // The closest place inside the model, a few steps from its edge.
    vec2 nearestInside(vec2 p) const {
        vec2 best = mid;
        for (float r2 = 4; r2 < 2500; r2 *= 1.04f)
            for (int a = 0; a < 64; a++) {
                const vec2 q = p + vec2(std::cos(float(a) * PI / 32), std::sin(float(a) * PI / 32)) * r2;
                if (world.in(q, 4)) return q;
            }
        return best;
    }
    Camera aim(vec2 at, float h, vec2 target, float th, float fov = 62) const {
        Camera c;
        c.eye = toWorld(at, world.groundAt(at) + h);
        const vec3 t = toWorld(target, world.ter.at(target) + th), d = normalize(t - c.eye);
        c.yaw = std::atan2(d.x, -d.z);
        c.pitch = std::asin(d.y);
        c.fov = fov;
        return c;
    }
    Camera placeCam(int k) const {
        const Place& p = PLACES[k];
        return aim(p.at, p.h, p.target, p.th, k == 0 ? 50.f : 62.f);
    }
    void go(int k) {
        if (!ready || k < 0 || k >= NPLACES) return;
        const Place& p = PLACES[k];
        const Way as = k ? going() : Way::Drone;  // whoever is on foot or drives gets to a place in the street
        say(tr(p.en, p.pt));
        if (as == Way::Foot) return flyTo(footCam(k), as);
        const bool own = length(p.foot) > 0;
        const vec2 at = own ? p.foot : p.at, d = (own ? p.look : p.target) - at;
        if (as != Way::Car || !drive(at, std::atan2(d.x, d.y), 0)) flyTo(placeCam(k), Way::Drone);
    }
    Camera footCam(int k) const {  // of somebody who stands there
        const Place& p = PLACES[k];
        const bool own = length(p.foot) > 0;
        const vec2 at = world.solid.nearest(own ? p.foot : p.at, ROOM, 60);
        Camera c = aim(at, world.footAt(at) - world.groundAt(at) + OnFoot::EYES, own ? p.look : p.target,
                       own ? p.lookH : p.th, LENS);
        c.pitch = clampv(c.pitch, -.2f, .35f);
        return c;
    }
    Camera storyCam(int k) const {
        const Stories::Story& s = stories.all[size_t(k)];
        return aim(s.eye, s.h, s.target, s.th);
    }
    // To the place of a story, which then stands in the part of the picture that its card leaves free.
    void visit(int k) {
        if (!ready || k < 0 || k >= int(stories.all.size())) return;
        const Way as = going() == Way::Drone ? Way::Drone : Way::Foot;  // out of the car, to look at something
        Camera c = storyCam(k);
        if (as == Way::Foot) c.fov = LENS;
        const float focal = float(fbH) / 2 / std::tan(opened(c.fov) * PI / 360);
        if (float(fbW) / ui < 620) c.pitch -= std::atan(.24f * float(fbH) / focal);
        else c.yaw -= std::atan(std::min(209 * ui, .22f * float(fbW)) / focal);
        flyTo(c, as);
    }
    // From where in the streets one sees a house or a place well: some way before it, and with no wall in front of one's nose.
    vec2 before(const Search::Entry& e, vec2& along) const {
        const bool place = e.kind == Search::HAMLET;
        const Building* house = e.house;
        const float size = house ? house->rad : 0, far = place ? 160.f : 75.f,
                    want = place ? 0.f : house ? clampv(7 + size * .4f, 10.f, 28.f) : e.kind == Search::SHOP ? 11.f : 20.f;
        const vec3 name = toWorld(e.at, world.land(e.at) + e.up);
        struct Spot {
            float cost;
            vec2 p, d;
        };
        std::vector<Spot> spots;
        for (const Road& r : world.roads) {
            const float reach = far + size;
            if (r.cls > RC::Track || e.at.x < r.lo.x - reach || e.at.x > r.hi.x + reach || e.at.y < r.lo.y - reach || e.at.y > r.hi.y + reach) continue;
            for (float s = 0; s < r.len; s += 3) {
                vec2 d;
                const vec2 p = world.roadPoint(r, s, &d);
                const float middle = length(p - e.at), away = house ? inside(house->fp, p) ? 0 : distToRing(house->fp, p) : middle;
                if (away < far) spots.push_back({std::fabs(away - want) + middle * .06f, p, d});
            }
        }
        std::sort(spots.begin(), spots.end(), [](const Spot& a, const Spot& b) { return a.cost < b.cost; });
        if (spots.empty()) return e.at;
        Spot best = spots[0];
        best.cost = 1e9f;
        for (size_t k = 0; k < std::min<size_t>(spots.size(), 40) && !place; k++) {
            Spot q = spots[k];
            if (q.cost >= best.cost) break;
            if (!world.sees(toWorld(q.p, world.land(q.p) + OnFoot::EYES), name)) q.cost += 30;
            const vec2 to = normalize(e.at - q.p);
            for (float s = 1; s < 8; s += .5f)
                if (world.solid.at(q.p + to * s)) {
                    q.cost += (8 - s) * 4;
                    break;
                }
            if (q.cost < best.cost) best = q;
        }
        along = best.d;
        return best.p;
    }
    // The longest view that one has from a place, for a square, a pitch or a graveyard: one stands in it and looks across.
    vec2 across(vec2 p) const {
        vec2 best(0, 1);
        float most = 0;
        for (int k = 0; k < 16; k++) {
            const vec2 d(std::sin(PI * float(k) / 8), std::cos(PI * float(k) / 8));
            float s = 1;
            while (s < 24 && !world.solid.at(p + d * s)) s += .7f;
            if (s > most + .5f) most = s, best = d;
        }
        return best;
    }
    // Whether one gets from a place to a street in a straight line: not behind the fence of a playground.
    bool fromStreet(vec2 p) const {
        constexpr float FAR = 45;
        for (const Road& r : world.roads) {
            if (r.cls > RC::Track || p.x < r.lo.x - FAR || p.x > r.hi.x + FAR || p.y < r.lo.y - FAR ||
                p.y > r.hi.y + FAR)
                continue;
            for (float s = 0; s < r.len; s += 4) {
                const vec2 q = world.roadPoint(r, s, nullptr), d = q - p;
                const float far = length(d);
                if (far > FAR) continue;
                float k = .5f;
                while (k < far && !world.solid.at(p + d * (k / far))) k += .4f;
                if (k >= far) return true;
            }
        }
        return false;
    }
    // Before the board with the name of a shop, a school or an office, where its front was drawn after street pictures:
    // as far away as the board asks for, where one can stand and nothing is in between.
    bool beforeBoard(const Search::Entry& e, vec2& at, vec2& to, float& up) const {
        static const char* const ANY[] = {"vila",         "verde",        "loja", "casa",        "cafe",
                                          "das",          "dos",          "the",  "restaurante", "pastelaria",
                                          "supermercado", "supermercados"};  // stands on many a board
        std::vector<std::string> words;
        std::istringstream in(e.plain);
        for (std::string s; in >> s;)
            if (s.size() > 2 && std::none_of(std::begin(ANY), std::end(ANY), [&](const char* a) { return s == a; }))
                words.push_back(s);
        float best = 0, z = 0, wide = 0;
        vec2 face;
        for (auto& b : world.buildings) {
            if (length(b.c - e.at) > b.rad + 45 || !world.in(b.c)) continue;
            for (auto& l : boardsOn(b)) {
                const std::string says = " " + Search::simple(l.text) + " ";
                int same = 0;
                for (auto& s : words) same += says.find(" " + s + " ") != std::string::npos;
                if (!same && (e.kind != Search::BUILDING || &b != e.house)) continue;
                const vec2 a = b.fp[size_t(l.side)], d = normalize(b.fp[(size_t(l.side) + 1) % b.fp.size()] - a),
                           p = a + d * (l.u + l.wide / 2);
                const float score =
                    l.high * std::sqrt(l.wide) * (same ? 4.f * float(same) : 1.f) / (1 + length(p - e.at) * .25f);
                if (score <= best) continue;
                best = score, to = p, face = perpR(d), wide = l.wide;
                z = elevationFoot(world, b) + l.z + l.high / 2;
            }
        }
        if (best <= 0) return false;
        const vec2 along = perpL(face);
        const float want = clampv(std::max(wide * 1.3f, (z - world.land(to)) * 2) + 3, 8.f, 34.f);
        const vec3 name = toWorld(to + face * .5f, z);
        for (float far : {1.f, .8f, 1.25f, .6f, 1.6f})
            for (float side : {0.f, 3.f, -3.f, 7.f, -7.f, 12.f, -12.f}) {
                const vec2 q = to + face * (want * far) + along * side, p = world.solid.nearest(q, ROOM, 3);
                if (length(p - q) > 2 || !world.in(p, 2) || world.buildingAt(p, .5f) ||
                    std::fabs(world.footAt(p) - world.land(to)) > 4)
                    continue;
                if (!world.sees(toWorld(p, world.footAt(p) + OnFoot::EYES), name) || !fromStreet(p)) continue;
                at = p, up = clampv((z - world.ter.at(to)) * .75f, 1.5f, 9.f);
                return true;
            }
        return false;
    }
    // Where somebody who looks for something arrives, and what he looks at: in a street along it, in a square across
    // it, at a school or the pools through the gate, and a house or a shop he sees from the street before it.
    void standpoint(const Search::Entry& e, vec2& at, vec2& to, float& up) const {
        at = e.at, to = e.at + e.along * 30.f, up = 1.5f;
        if (e.kind == Search::STREET) return;
        vec2 along;
        const bool open = e.kind == Search::BUILDING && !e.house, gate = length(e.door) > 0;
        if (gate) {
            at = e.door, to = e.look, up = 3;
            return;
        }
        if (e.kind != Search::HAMLET && beforeBoard(e, at, to, up)) return;
        if (open) at = world.solid.nearest(e.at, ROOM, 60), along = across(at);
        else at = before(e, along);
        if (open || e.kind == Search::HAMLET) to = at + along * 30.f;
        else to = e.at, up = clampv(e.up * .5f, 1.5f, 7.f);
    }
    // To what somebody has looked for. A story opens its card.
    void seek(const Search::Entry& e) {
        if (!ready) return;
        if (e.story >= 0) {
            stories.open(e.story);
            return visit(e.story);
        }
        stories.close();
        if (e.kind == Search::BUILDING)  // the places of the list have a view of their own
            for (int k = 1; k < NPLACES; k++)
                if (e.plain.rfind(Search::simple(PLACES[k].pt), 0) == 0 && length(PLACES[k].target - e.at) < 150) return go(k);
        vec2 at, to;
        float up;
        standpoint(e, at, to, up);
        const vec2 d = to - at;
        const Way as = going();
        say(e.name);
        if (as == Way::Car && drive(at, std::atan2(d.x, d.y), 0)) return;
        if (as == Way::Drone) return flyTo(aim(at - normalize(d) * 36.f, 24, to, up, 62), Way::Drone);
        flyTo(onFootAt(at, to, up), Way::Foot);
    }
    Camera onFootAt(vec2 at, vec2 to, float up) const {
        const vec2 p = world.solid.nearest(at, ROOM, 60);
        Camera c = aim(p, world.footAt(p) - world.groundAt(p) + OnFoot::EYES, to, up, LENS);
        c.pitch = clampv(c.pitch, -.2f, .35f);
        return c;
    }
    void ask(const std::string& s) {
        letters = s;
        hits = search.find(world, stories, letters, toMap(cam.eye), MOST);
        hit = 0;
    }
    static std::string about(const Search::Hit& h) {
        return Search::word(*h.what) + tr(", ", ", a ") + Search::far(h.away) + tr(" away", "");
    }
    // One of what was found, or without any letters one of the places that are always in the list.
    void choose(int k) {
        const bool any = k >= 0 && k < int(hits.size());
        const Search::Entry* e = any ? hits[size_t(k)].what : nullptr;
        tools.open = Toolbar::NONE;
        if (e) seek(*e);
        else if (letters.empty() && k >= 0 && k < NPLACES) go((k + 1) % NPLACES);
        letters.clear();
        hits.clear();
    }
    void flyTo(const Camera& c, Way after) {
        from = cam;
        to = c;
        const float d = length(to.eye - from.eye);
        fly = true;
        flyT = 0;
        flyD = clampv(.9f + d / 900, 1.1f, 3.6f);
        way = Way::Drone;
        then = after;
        // high enough to pass over the houses on the way
        flyUp = 0;
        for (int i = 1; i < 80; i++) {
            const float s = float(i) / 80, bow = std::sin(PI * s);
            const vec3 p = mix(from.eye, to.eye, s) + vec3(0, bow * std::min(220.f, d * .16f), 0);
            if (const Building* b = world.buildingAt(toMap(p), 1); b && bow > .12f)
                flyUp = std::max(flyUp, (above(toMap(p), *b) + 1.5f - p.y) / bow);
        }
        flyUp = std::min(flyUp, 90.f);
        while (to.yaw - from.yaw > PI) to.yaw -= 2 * PI;
        while (to.yaw - from.yaw < -PI) to.yaw += 2 * PI;
    }
    static constexpr float ROOM = .34f;  // round whoever is put down somewhere
    void walkOn() {
        const bool out = rides();
        way = Way::Foot;
        drift = vec3();
        lens = LENS;
        zoom = 0;
        // The view of a place from the air: down to where somebody on foot sees it well, and not to what lies below.
        for (int k = 1; k < NPLACES && !out; k++)
            if (length(PLACES[k].foot) > 0 && length(cam.eye - placeCam(k).eye) < 1) return flyTo(footCam(k), way);
        const vec2 here = out ? toMap(car.place({-1.7f, 0, -1.6f})) : toMap(cam.eye),  // by the door of the driver
            p = world.solid.nearest(world.in(here, 2) ? here : nearestInside(here), ROOM, 60);
        if (!out && length(p - here) < .8f && cam.eye.y - world.footAt(p) < 3) return foot.fall(world, p, cam.eye);
        Camera c = cam;  // from high up, or from above a roof, down into the nearest street
        c.eye = toWorld(p, world.footAt(p) + OnFoot::EYES);
        c.pitch = out ? 0 : clampv(cam.pitch, -.2f, .2f);
        if (out) c.yaw = car.yaw() + .35f;  // the car stays in view
        c.fov = LENS;
        c.roll = 0;
        flyTo(c, way);
    }
    // Up from the street, to where one looks over the walls and into the gardens, and out of the trees.
    void rise() {
        fly = false;
        way = Way::Drone;
        drift = vec3();
        zoom = 0;
        wide = 62;
        const vec2 here = toMap(cam.eye), ahead(std::sin(cam.yaw), std::cos(cam.yaw));
        const float g = world.land(here);
        if (cam.eye.y - g > 7) return;
        float top = g + 12;
        for (float back : {0.f, 5.f, 9.f}) top = std::max(top, r.crowns(world, here - ahead * back, 2) + 2);
        top = std::min(top, g + 36);
        Camera c = cam;
        c.eye = aloft(cam.eye, toWorld(here, top));
        c.eye = aloft(c.eye, c.eye - toWorld(ahead, 0) * 9.f);
        c.pitch = -clampv(.32f + (top - g - 12) * .018f, .32f, .7f);
        c.fov = wide;
        c.roll = 0;
        flyTo(c, way);
    }
    Driving::Others others() const {
        return [this](vec2 p, float half) { return r.around(p, half, true); };
    }
    // Into a car: the one that was left close by, or else one in the nearest street. False where there is none.
    bool drive(vec2 near, float yaw, float close) {
        if (!(car.on && length(car.p - near) < close) && !car.start(world, near, yaw, others())) return false;
        chase.begin(car);
        drift = vec3();
        zoom = 0;
        flyTo(chase.step(world, car, 0), Way::Car);
        return true;
    }
    // For a picture: in the street nearest to a place, after some seconds of full gas.
    void pose(vec2 near, float yaw, float seconds, bool inside) {
        if (!car.start(world, near, yaw, nullptr)) return;
        way = Way::Car;
        chase.inside = inside;
        chase.begin(car);
        Driving::Wish k;
        for (float t = -2; t < seconds; t += 1 / 60.f) {
            k.gas = t > 0 ? 1.f : 0.f;
            if (t > 0) car.step(world, k, 1 / 60.f, nullptr);
            cam = chase.step(world, car, 1 / 60.f);
        }
    }
    void take(Way w) {
        if (!ready) return;
        if (w == Way::Foot && going() != w) walkOn();
        if (w == Way::Drone && going() != w) rise();
        if (w == Way::Car && going() != w && !drive(toMap(cam.eye), cam.yaw, 25))
            return say(tr("There is no street near here for the car", "Não há nenhuma rua aqui perto para o carro"));
        hold(true);
    }
    // For tests and pictures: what somebody does from the start on, like "F:2 F:2 W:3 WD:1.5 @40,-5:1". Keys and how
    // many seconds they are held, ^ for Shift, _ for the space bar; after @ degrees to the right and up that the view
    // turns.
    std::vector<int> pressed;
    void play(const std::string& what) {
        std::istringstream in(what);
        for (std::string word; in >> word;) {
            if (word[0] == '=') {  // the search, with these letters
                tools.open = Toolbar::PLACES;
                ask(word.substr(1));
                continue;
            }
            const size_t colon = word.find(':');
            const float seconds = colon < word.size() ? float(std::atof(word.c_str() + colon + 1)) : 0;
            const int n = int(seconds * 60);
            float right = 0, up = 0;
            if (word[0] == '@') std::sscanf(word.c_str() + 1, "%f,%f", &right, &up);
            else
                for (char c : word.substr(0, colon)) {
                    const int k = c == '^' ? GLFW_KEY_LEFT_SHIFT : c == '_' ? GLFW_KEY_SPACE : std::toupper(c);
                    pressed.push_back(k);
                    key(k, 0);
                }
            for (int i = 0; i < n; i++) {
                const vec2 turned = vec2(right, up) * (PI / 180 / float(n));
                if (rides()) chase.turn(turned.x, turned.y);
                else cam.yaw += turned.x, cam.pitch += turned.y;
                move(1 / 60.f);
                accompany();
                r.pass(world, cam, env, timeS += 1 / 60.f, 1 / 60.f);
            }
            pressed.clear();
        }
    }
    void leave() {  // a car that stands where somebody has left it is there as long as it may be seen
        if (!car.on || going() == Way::Car) return;
        const vec3 at = car.place({0, .9f, 0}), d = at - cam.eye;
        const float far = length(d);
        if (far > 14 && (dot(d, cam.dir()) < far * .3f || far > 400 || !world.sees(cam.eye, at))) car.on = false;
    }

    // The mouse belongs to the view while one walks, as in any first-person game: it looks around without a button.
    // Escape gives it back, and so does a card with something to click on, until that is closed.
    bool held = false, regain = false;
    float mouseSpeed = 1;
    void hold(bool on) {
        if (touch || on == held) return;
#ifdef __EMSCRIPTEN__
        pageHold(on);  // the browser decides, see vv_held
#else
        glfwSetInputMode(win, GLFW_CURSOR, on ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
        if (glfwRawMouseMotionSupported()) glfwSetInputMode(win, GLFW_RAW_MOUSE_MOTION, on);
        glfwGetCursorPos(win, &mx, &my);
        gotMouse(on);
#endif
    }
    void gotMouse(bool on) {
        held = on;
        drag = near = false;
        if (on) {
            regain = false;
            toast = std::min(toast, .4f);
            if (!std::exchange(taught, true))
                say(tr("The mouse looks around now, Esc gives it back", "Agora o rato olha em volta, Esc devolve-o"),
                    6);
        } else if (!regain)
            say(page > 0 ? tr("Click to look around again", "Clique para voltar a olhar em volta")
                         : tr("Click to look around again, Esc once more to quit",
                              "Clique para voltar a olhar em volta, Esc outra vez para sair"),
                5);
    }
    bool taught = false;
    void turn(float dx, float dy, bool raw) {  // by what the mouse moved, in its own steps or in points of the screen
        if (fly) return;
        const float s = (raw ? .0012f : .0017f) * mouseSpeed * std::tan(cam.fov * PI / 360) * 1.54f;
        if (rides()) return chase.turn(dx * s, -dy * s);
        cam.yaw += dx * s;
        cam.pitch = clampv(cam.pitch - dy * s, -1.5f, 1.5f);
    }
    void faster(float by) {
        mouseSpeed = clampv(mouseSpeed * by, .15f, 8.f);
        say(fmt(tr("Mouse speed %.0f %%", "Velocidade do rato: %.0f %%"), double(mouseSpeed) * 100));
        keep("mouse", double(mouseSpeed));
    }

    Pace pace;
    Toolbar tools;
    float barHigh = 72;                    // from the lower edge to the top of the bar, in the units of the interface
    float barLeft = 0, barRight = 0;       // how much of the width of the page lies left of either end of the bar
    bool sliding = false, posing = false;  // the hours follow the mouse; a picture is being saved, without the bar unless something of it is open
    std::string paceText() const {
        return pace.limit ? fmt(tr("Max %d FPS", "Máx. %d FPS"), pace.limit) : tr("No FPS limit", "Sem limite de FPS");
    }
    void limitTo(int fps) {
        pace.limit = clampv(fps, 0, Pace::MOST);
        keep("fps", pace.limit);
#ifndef __EMSCRIPTEN__
        follow();
#endif
        std::string s = paceText();
        if (pace.beyond()) {
            s += fmt(tr(". This screen shows %d a second", ". Este ecrã mostra %d por segundo"), pace.screen());
            if (page > 0 && float(fbW) / ui > 640)
                s += tr(", and a browser draws no more", ", e um navegador não desenha mais");
        }
        say(s, pace.beyond() ? 5.f : 2.6f);
    }
    // How much detail is drawn: what the visitor has chosen, or else what the graphics card turns out to be good for.
    int wanted = -1, highest = 2;  // -1: automatic; highest: what was not too much for the card
    bool waits = false;            // somebody who has asked for another level
    std::string levelText() const {
        static const char* const EN[] = {"automatic", "low", "medium", "high"};
        static const char* const PT[] = {"automáticos", "baixos", "médios", "altos"};
        return tr("Graphics: ", "Gráficos: ") + std::string(tr(EN[wanted + 1], PT[wanted + 1]));
    }
    void levelTo(int k) {
        wanted = clampv(k, -1, 2);
        keep("level", wanted);
        const int to = wanted < 0 ? clampv(int(kept("fits", double(r.q.level))), 0, highest) : wanted;
        r.change(Quality::of(to));
        waits = r.changing();
        say(levelText() + (waits ? tr(". A moment...", ". Um momento...") : ""), waits ? 60.f : 2.6f);
    }
    void refit(int to) {  // on its own account
        keep("fits", to);
        r.change(Quality::of(to));
    }
    void changeLevel() {  // once a picture
        if (!r.changing() || r.changeStep() < 1) return;
        most = share = 1;
        dots = {};
        paceFrom = settledAt = clockTime();
        paceFrames = weak = strong = 0;
        if (std::exchange(waits, false)) say(levelText());
    }
    void soundTo(bool to) {
        if (!sound.turn(to))
            return say(tr("There is nothing here to play sound with", "Aqui não há com que tocar o som"));
        keep("sound", to);
        say(to ? tr("Sound: on", "Som: ligado") : tr("Sound: off", "Som: desligado"));
    }
    void use() {  // the story of what one looks at, or else of what is beside one
        if (stories.reading()) return stories.close();
        if (stories.links(mouse)) return click(mouse);
        if (const int k = stories.beside(); k >= 0) stories.open(k);
        else
            say(tr("No story here. The hearts show where there are some.",
                   "Aqui não há história. Os corações mostram onde há."));
    }

    bool pick(vec2 px, vec3& hit) const {
        mat4 inv = inverse(r.viewProj);
        float x = px.x / fbW * 2 - 1, y = 1 - px.y / fbH * 2;
        auto un = [&](float z) {
            const float* m = inv.m;
            float w = m[3] * x + m[7] * y + m[11] * z + m[15];
            return vec3((m[0] * x + m[4] * y + m[8] * z + m[12]) / w, (m[1] * x + m[5] * y + m[9] * z + m[13]) / w,
                        (m[2] * x + m[6] * y + m[10] * z + m[14]) / w);
        };
        vec3 a = un(-1), d = normalize(un(1) - a);
        float t = 0;
        for (int k = 0; k < 4000 && t < 9000; k++) {
            vec3 p = a + d * t;
            vec2 m = toMap(p);
            float gap = length(m) < EDGE ? p.y - world.groundAt(m) : 50;
            if (gap < .03f) {
                hit = p;
                return true;
            }
            t += clampv(gap * .4f, .02f, 12.f);
        }
        return false;
    }

    void key(int k, int mods) {
#ifndef __EMSCRIPTEN__
        if (k == GLFW_KEY_F11) return fullScreen();
        if (looking()) {  // the letters themselves come through type()
            if (k == GLFW_KEY_ESCAPE) tools.open = Toolbar::NONE;
            else if ((k == GLFW_KEY_ENTER || k == GLFW_KEY_KP_ENTER) && !hits.empty()) choose(hit);
            else if (k == GLFW_KEY_DOWN) hit = std::min(hit + 1, std::max(0, int(hits.size()) - 1));
            else if (k == GLFW_KEY_UP) hit = std::max(0, hit - 1);
            else if (k == GLFW_KEY_BACKSPACE && !letters.empty()) {
                std::string s = letters;
                while (s.size() > 1 && (s.back() & 0xC0) == 0x80) s.pop_back();
                s.pop_back();
                ask(s);
            }
            return;
        }
        if (k == GLFW_KEY_ESCAPE) {
            if (stories.reading()) stories.close();
            else if (held) hold(false);
            else if (glfwGetWindowMonitor(win)) fullScreen();
            else glfwSetWindowShouldClose(win, 1);
            return;
        }
        if (start.choosing) {
            if (k == GLFW_KEY_ENTER || k == GLFW_KEY_KP_ENTER || k == GLFW_KEY_SPACE) enter();
            else if (k == GLFW_KEY_E || k == GLFW_KEY_RIGHT) speak(Lang::English);
            else if (k == GLFW_KEY_P || k == GLFW_KEY_LEFT) speak(Lang::Portuguese);
            else if (k == GLFW_KEY_TAB) speak(lang == Lang::English ? Lang::Portuguese : Lang::English);
            return;
        }
#endif
        if (!ready) return;
        if (k == GLFW_KEY_ESCAPE) stories.close();
        bool sh = mods & GLFW_MOD_SHIFT;
        if (k >= GLFW_KEY_0 && k <= GLFW_KEY_9) go(k - GLFW_KEY_0);
        switch (k) {
            case GLFW_KEY_F:
            case GLFW_KEY_G: {  // up with the drone or into the car, and with the same key back on foot
                const Way there = k == GLFW_KEY_F ? Way::Drone : Way::Car, w = going() == there ? Way::Foot : there;
                take(w);
                if (going() == w)
                    say(w == Way::Foot    ? tr("On foot", "A pé")
                        : w == Way::Drone ? tr("Drone", "Drone")
                                          : tr("By car", "De carro"));
                break;
            }
            case GLFW_KEY_SPACE: leap = walks(); break;
            case GLFW_KEY_C:
                if (rides() && !r.q.carFrom(car.type)) chase.change();  // phones may lack its inside
                break;
            case GLFW_KEY_E:
                if (way != Way::Drone) use();
                break;
            case GLFW_KEY_B:
                foot.sway = !foot.sway;
                say(foot.sway ? tr("Head moves with the steps", "A cabeça mexe com os passos")
                              : tr("Head kept still", "Cabeça parada"));
                break;
            case GLFW_KEY_H:
            case GLFW_KEY_F1: help = !help; break;
            case GLFW_KEY_M: mini = !mini; break;
            case GLFW_KEY_F3: stats = !stats; break;
            case GLFW_KEY_X: limitTo(pace.next(sh ? -1 : 1)); break;
            case GLFW_KEY_J:
                if (!LIGHT) levelTo(sh ? (wanted < 0 ? 2 : wanted - 1) : wanted < 2 ? wanted + 1 : -1);
                break;
            case GLFW_KEY_O: soundTo(!sound.on()); break;
            case GLFW_KEY_I: stories.list(); break;
            case GLFW_KEY_ENTER:
            case GLFW_KEY_KP_ENTER:
                if (const int n = stories.next(); stories.reading() && n >= 0) {
                    stories.open(n);
                    visit(n);
                }
                break;
            case GLFW_KEY_U:
                uiOn = !uiOn;
                if (!uiOn) say(tr("Panels hidden. U shows them again", "Painéis escondidos. U volta a mostrá-los"), 4);
                break;
            case GLFW_KEY_L:
                labelMode = (labelMode + 1) % 3;
                env.streetNames = labelMode < 2;
                say(labelMode == 0   ? tr("Names: landmarks and streets", "Nomes: locais e ruas")
                    : labelMode == 1 ? tr("Names: shops and cafés too", "Nomes: também lojas e cafés")
                                     : tr("Names off", "Sem nomes"));
                break;
            case GLFW_KEY_V:
                env.source = !env.source;
                say(env.source ? tr("Buildings by origin", "Edifícios por origem") : tr("Normal view", "Vista normal"));
                break;
            case GLFW_KEY_R:
                measure = measure ? 0 : 1;
                say(measure ? tr("Click two points to measure", "Clique em dois pontos para medir")
                            : tr("Measuring off", "Medição desligada"));
                break;
            case GLFW_KEY_N:
                if (sh) return present();
                env.hours = env.hours > 7 && env.hours < 21 ? 22.6f : 10.6f;
                today.leave();
                break;
            case GLFW_KEY_K:
                clockRun = !clockRun;
                today.leave();
                say(clockRun
                        ? tr("Clock running: one hour per 4 seconds", "Relógio a andar: uma hora em cada 4 segundos")
                        : tr("Clock stopped", "Relógio parado"));
                break;
            case GLFW_KEY_T:
                env.hours += sh ? -.25f : .25f;
                if (env.hours >= 24) env.hours -= 24;
                if (env.hours < 0) env.hours += 24;
                today.leave();
                break;
            case GLFW_KEY_Y: {
                static const int dm[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
                env.day += sh ? -7 : 7;
                today.leave();
                if (env.day > dm[env.month - 1]) {
                    env.day -= dm[env.month - 1];
                    env.month = env.month % 12 + 1;
                }
                if (env.day < 1) {
                    env.month = (env.month + 10) % 12 + 1;
                    env.day += dm[env.month - 1];
                }
                break;
            }
            case GLFW_KEY_P: startSearch(true); break;
#ifndef __EMSCRIPTEN__
            case GLFW_KEY_F12: {
                char n[64];
                std::snprintf(n, sizeof n, "vila-verde-%05d.png", int(timeS * 10) % 100000);
                say(std::string(save(n, fbW, fbH, uiOn) ? tr("Saved ", "Imagem guardada: ")
                                                        : tr("This folder is read-only, could not save ",
                                                             "Esta pasta é só de leitura, não foi possível guardar ")) +
                    n);
                break;
            }
#endif
            default: break;
        }
    }
    // The search is open in the bar of the program. A page has its own.
    bool looking() const { return !page && tools.open == Toolbar::PLACES; }
    bool pageAsks = false;  // the web page has its own search, see web/index.html
    bool covered() const { return looking() || pageAsks; }
    bool typedKey = false;  // the letter of the key that opened it is still to come
    void startSearch(bool byKey) {
        if (held) hold(false);
#ifdef __EMSCRIPTEN__
        pageSearch();
#endif
        if (!page) tools.open = Toolbar::PLACES;
        typedKey = byKey;
        ask("");
    }
    void type(unsigned c) {
        if (std::exchange(typedKey, false) || c < 32 || letters.size() > 40) return;
        std::string s = letters;
        if (c < 0x80) s += char(c);
        else if (c < 0x800) s += char(0xC0 | c >> 6), s += char(0x80 | (c & 63));
        else return;
        ask(s);
    }
    void slide(float h) {  // somebody chooses an hour
        env.hours = h;
        clockRun = false;
        today.leave();
    }
    void present() {  // the day and the hour that it is now in Vila Verde
        clockRun = false;
        today.now(env);
    }
    bool onNow(vec2 p) const {
        return uiOn && p.x > nowAt[0].x && p.x < nowAt[1].x && p.y > nowAt[0].y && p.y < nowAt[1].y;
    }
    // Up or down with the drone, at the edge of the picture: 1, -1 or 0 where neither is.
    vec2 liftAt[2]{};
    int lifting = 0;  // while the button of the mouse is down there
    float lift = 0;   // what the keys ask for
    int onLift(vec2 p) const {
        if (!uiOn || p.x < liftAt[0].x || p.x > liftAt[1].x || p.y < liftAt[0].y || p.y > liftAt[1].y) return 0;
        const float t = (p.y - liftAt[0].y) / (liftAt[1].y - liftAt[0].y);
        return t < .36f ? 1 : t > .64f ? -1 : 0;
    }
    void click(vec2 p) {
        int to;
        if (onNow(p)) return present();
        if (uiOn && stories.click(p, to)) return visit(to);
        if (uiOn && !page) {
            int place;
            switch (tools.click(p, place)) {
                case Toolbar::PLACES:
                    if (place >= 0) choose(place);
                    else if (looking()) startSearch(false);
                    return;
                case Toolbar::FULL:
#ifndef __EMSCRIPTEN__
                    fullScreen();
#endif
                    return;
                case Toolbar::STORIES: return key(GLFW_KEY_I, 0);
                case Toolbar::FOOT: return take(Way::Foot);
                case Toolbar::DRONE: return take(Way::Drone);
                case Toolbar::CAR: return take(Way::Car);
                case Toolbar::NAMES: return key(GLFW_KEY_L, 0);
                case Toolbar::SOURCE: return key(GLFW_KEY_V, 0);
                case Toolbar::MEASURE: return key(GLFW_KEY_R, 0);
                case Toolbar::LEVEL: return levelTo(wanted < 2 ? wanted + 1 : -1);
                case Toolbar::SOUND: return soundTo(!sound.on());
                case Toolbar::LIMIT: return limitTo(pace.next(1));
                case Toolbar::SPEED: return faster(mouseSpeed > 2.9f ? .5f / mouseSpeed : 1.25f);
                case Toolbar::SETTINGS:
                case Toolbar::HOUR:
                case Toolbar::MOUSE: return;
                case Toolbar::NONE: break;
            }
        }
        if (!measure) return;
        vec3 h;
        if (!pick(p, h)) return;
        if (measure == 2) {
            mB = h;
            measure = 3;
        } else {
            mA = h;
            measure = 2;
        }
    }
    void look(float dx, float dy) {
        if (fly && then != Way::Drone) return;  // on the way down to the street
        float s = .0042f * cam.fov / 62;
        if (rides()) return chase.turn(dx * s, -dy * s);
        cam.yaw += dx * s;
        cam.pitch = clampv(cam.pitch - dy * s, -1.55f, 1.4f);
        fly = false;
    }

    // Flying goes over the houses, not through them.
    float above(vec2 m, const Building& h) const { return std::max(world.solid.roof(m), h.base + 2) + .7f; }
    bool airy(vec3 p) const {
        const Building* h = world.buildingAt(toMap(p), .35f);
        return !h || p.y > above(toMap(p), *h) - .05f;
    }
    vec3 aloft(vec3 a, vec3 b) const {
        const int n = clampv(int(length(b - a) / .5f) + 1, 1, 60);
        const vec3 step = (b - a) / float(n);
        for (int k = 0; k < n; k++) {
            const vec3 q = a + step;
            const vec2 m = toMap(q);
            const Building* h = world.buildingAt(m, .6f);
            if (!h || q.y >= above(m, *h)) {
                a = q;
                continue;
            }
            if (!airy(a)) {  // squeezed between two houses: any way but into a wall, unless one is in it already
                const Building *in = world.buildingAt(m, .05f), *was = world.buildingAt(toMap(a), 0);
                if (!in || q.y >= above(m, *in) || (was && a.y < above(toMap(a), *was))) a = q;
                continue;
            }
            const float top = above(m, *h);
            const vec3 up(q.x, top, q.z), side = toWorld(beside(h->fp, m, .62f), q.y), lift(a.x, q.y, a.z);
            if (top - a.y < 2.5f && world.buildingAt(toMap(a), .55f) && airy(up)) a = up;  // on a roof: along its slope
            else if (length(side - a) < length(step) * 1.5f + .1f && airy(side)) a = side;
            else if (airy(lift)) a = lift;
        }
        return a;
    }
    void accompany() {  // what the others in the town have to know
        env.onFoot = walks();
        leave();
        const bool left = going() != Way::Car;
        r.guest(car.guest(left, rides() && chase.inside));
        const bool seated = rides() && chase.inside;
        if (seated) {
            const vec2 at = car.p;
            whereabouts(at);
            // The map in the car: thirty times a second are enough for so small a picture.
            if (const double now = clockTime(); !wasSeated || now - mapped > .033) {
                mapped = now;
                r.screen(Gps::W, Gps::H, [&](Ui& u) { gps.draw(u, r.text, world, stories, at, car.yaw(), street, r.dark()); });
            }
        } else if (wasSeated) r.screen(0, 0, nullptr);
        wasSeated = seated;
    }
    bool wasSeated = false;
    double mapped = 0;
    void whereabouts(vec2 m) {  // the names of the street and of the parish, a few times a second
        const double now = clockTime();
        if (now - streetAsked < .3 && length(m - streetP) < 30) return;
        streetAsked = now, streetP = m;
        street = world.in(m) ? world.streetAt(m) : "";
        parish = world.in(m) ? world.parishAt(m) : "";
    }
    static vec2 beside(const Ring& r, vec2 p, float d) {  // the closest point that lies d outside an outline
        float best = 1e9f;
        vec2 at = p, n(0, 0);
        for (size_t i = 0, j = r.size() - 1; i < r.size(); j = i++) {
            float t;
            const float q = distToSegment(p, r[j], r[i], &t);
            if (q < best) {
                best = q;
                at = mix(r[j], r[i], t);
                n = perpR(normalize(r[i] - r[j]));
            }
        }
        const vec2 o = p - at;
        if (!inside(r, p) && length(o) > 1e-3f) n = normalize(o);
        return at + n * d;
    }

    // Where the light edition ends the town goes on, for those who come back with a computer.
    float toldAt = -1e9f;
    void atTheEnd() {
        if (!LIGHT || length(toMap(cam.eye)) < EDGE - 4 || timeS - toldAt < 25) return;
        toldAt = timeS;
        say(tr("The light version ends here. On a computer the town goes on.",
               "A versão leve acaba aqui. Num computador a vila continua."),
            6);
    }
    void move(float dt) {
        afoot += (float(going() == Way::Foot) - afoot) * (1 - std::exp(-dt * 5));
        auto K = [&](int k) {
            if (looking()) return false;  // letters go into the search
            return (win && glfwGetKey(win, k) == GLFW_PRESS) ||
                   std::find(pressed.begin(), pressed.end(), k) != pressed.end();
        };
        vec3 f = cam.dir(), rt = normalize(cross(f, {0, 1, 0})), in(0);
        float fw = (K(GLFW_KEY_W) || K(GLFW_KEY_UP)) - (K(GLFW_KEY_S) || K(GLFW_KEY_DOWN)) + axes[1],
              sd = (K(GLFW_KEY_D) || K(GLFW_KEY_RIGHT)) - (K(GLFW_KEY_A) || K(GLFW_KEY_LEFT)) + axes[0],
              up = (K(GLFW_KEY_E) || K(GLFW_KEY_SPACE)) - (K(GLFW_KEY_Q) || K(GLFW_KEY_C)) + axes[2] + float(lifting);
        lift = up;
        bool fast = K(GLFW_KEY_LEFT_SHIFT) || K(GLFW_KEY_RIGHT_SHIFT);
        if (fly) {
            flyT += dt / flyD;
            float t = clampv(flyT, 0.f, 1.f), s = t * t * t * (t * (t * 6 - 15) + 10);
            vec3 a = from.eye, b = to.eye;
            vec3 p = mix(a, b, s);
            float d = length(b - a);
            p.y += std::sin(PI * s) * (std::min(220.f, d * .16f) + flyUp);
            vec2 m = toMap(p);
            p.y = std::max(p.y, world.dry(m) + 1.6f + std::sin(PI * s) * std::min(14.f, d * .25f));
            cam.eye = p;
            cam.yaw = lerp(from.yaw, to.yaw, s);
            cam.pitch = lerp(from.pitch, to.pitch, s);
            cam.fov = lerp(from.fov, to.fov, s);
            cam.roll = lerp(from.roll, to.roll, s);
            if (t >= 1) {
                fly = false;
                cam = to;
                wide = to.fov;
                if (then == Way::Foot) walkOn();
                else way = then;
            }
            if ((fw || sd || up) && then == Way::Drone) fly = false;
            drift = vec3();
            return;
        }
        const float closer = 1 - std::exp(-dt * 12);
        if (way != Way::Foot) zoom += ((near ? 1.f : 0.f) - zoom) * closer;
        if (rides()) {
            Driving::Wish k;
            k.gas = fw;
            k.wheel = sd;
            k.hand = K(GLFW_KEY_SPACE);
            k.hurry = fast || (touch && axes[1] > .97f);
            car.step(world, k, dt, others());
            chase.sway = foot.sway;
            cam = chase.step(world, car, dt, [this](vec2 p) { return r.covered(p); });
            cam.fov = lerp(cam.fov, std::min(close, cam.fov), zoom);
            return;
        }
        if (walks()) {
            OnFoot::Wish k;
            k.go = {sd, fw};
            k.yaw = cam.yaw;
            k.run = fast || (touch && axes[1] > .5f && length(vec2(axes[0], axes[1])) > .97f);
            k.duck = K(GLFW_KEY_C) || axes[2] < 0;
#ifndef __EMSCRIPTEN__
            k.duck |= K(GLFW_KEY_LEFT_CONTROL);  // in a browser Ctrl and W close the page
#endif
            k.jump = std::exchange(leap, false);
            foot.step(world, k, dt, [&](vec2 p, float half) { return r.around(p, half); });
            cam.eye = foot.eyes();
            const float angle = near ? close : lens + (foot.running() && foot.speed() > 5 ? 5.f : 0.f);
            cam.fov += (angle - cam.fov) * (1 - std::exp(-dt * (near ? 16 : 9)));
        } else {
            // The drone keeps its height whatever way it looks. It takes a moment to gather speed and glides to a stop,
            // and the higher it is the faster it goes.
            vec2 m = toMap(cam.eye);
            const float h = std::max(2.f, cam.eye.y - world.land(m)),
                        v = clampv(5 + h * .4f, 6.f, 260.f) * speed * (fast ? 2.8f : 1.f), l = std::hypot(fw, sd);
            vec3 want = (vec3(std::sin(cam.yaw), 0, -std::cos(cam.yaw)) * fw + rt * sd) * (v / std::max(1.f, l));
            want.y = clampv(up, -1.f, 1.f) * v * .6f;
            const vec3 pull = want - drift;
            drift += pull * (1 - std::exp(-dt * (length(want) > .01f ? 2.2f : 2.8f)));
            if (length(want) < .01f && length(drift) < .04f) drift = vec3();
            const float lean =
                foot.sway ? clampv((dot(drift, rt) * .7f + dot(pull, rt) * .6f) / v, -1.f, 1.f) * .06f : 0;
            cam.roll += (lean - cam.roll) * (1 - std::exp(-dt * 5));
            if (std::fabs(cam.roll) < 1e-4f && !lean) cam.roll = 0;
            cam.fov = lerp(wide, std::min(close, wide), zoom);
            const vec3 before = cam.eye;
            cam.eye = aloft(before, before + drift * dt);
            if (length(cam.eye - before - drift * dt) > .02f) drift = (cam.eye - before) / std::max(dt, 1e-3f);
            m = toMap(cam.eye);
            float R = length(m);
            if (R > FAR_OUT) {
                m = m * (FAR_OUT / R);
                cam.eye.x = m.x;
                cam.eye.z = -m.y;
            }
            cam.eye.y = clampv(cam.eye.y, world.dry(m) + 1.2f, FAR_OUT);
        }
    }

    static std::string fmt(const char* f, ...) {
        char b[256];
        va_list a;
        va_start(a, f);
        std::vsnprintf(b, sizeof b, f, a);
        va_end(a);
        std::string s = b;
        if (lang == Lang::Portuguese)  // 1,5 and not 1.5
            for (size_t i = 1; i + 1 < s.size(); i++)
                if (s[i] == '.' && std::isdigit((unsigned char)s[i - 1]) && std::isdigit((unsigned char)s[i + 1]))
                    s[i] = ',';
        return s;
    }
    static std::string credit() {  // what the licences of the map and the ground ask for
        return tr("Map © OpenStreetMap contributors, Overture Maps, Microsoft; ground and land use © DGT, hills © EU Copernicus",
                  "Mapa © colaboradores do OpenStreetMap, Overture Maps, Microsoft; terreno e uso do solo © DGT, serras © UE "
                  "Copernicus");
    }
    bool creditLow(bool bar) const {  // it fits at the lower edge, to the left of the bar
        const float from = page > 0 ? barLeft * float(fbW) : tools.left;
        return !bar || 34 * ui + r.text.width(credit(), 11.5f * ui, 1) < from;
    }
    bool nearTheGround() const { return !fly && cam.eye.y - world.land(toMap(cam.eye)) < 9; }  // where one passes by places
    float credited = 0;  // seconds that a phone has shown whose the maps are; later that stands behind "More"
    void hud(float dt) {
        Ui& u = r.ui;
        const float S = ui, W = float(fbW), H = float(fbH);
        const Color ink(255, 255, 255), red(226, 74, 58);
        const Look look = Look::at(r.dark());
        bool narrow = W / S < 620;
        const bool bar = page > 0 || !posing || tools.open != Toolbar::NONE,  // the tools at the bottom
            low = H / S < 520 && !narrow,             // a phone held sideways: the card takes the whole height
            foot_ = creditLow(bar), above_ = !foot_ && !narrow;  // the credit of the map stands under the first panel
        const float under = touch ? 50 : 78;          // the lower edge of what stands there: with fingers only the name
        const Stories::View v{world,
                              r.text,
                              look,
                              r.viewProj,
                              cam.eye,
                              W,
                              H,
                              S,
                              (low                ? 14
                               : above_ || narrow ? under + 30
                                                  : under + 12) *
                                  S,
                              H - (bar ? barHigh + 12 : 52) * S,
                              H - (touch ? 262
                                   : bar ? barHigh + 98
                                         : 138) *
                                      S,
                              touch ? vec2(-1, -1) : mouse,
                              dt,
                              nearTheGround(),
                              held,
                              touch};
        std::vector<Stories::Box> used = {{0, 0, 330 * S, (under + 12) * S}, {W - 240 * S, 0, W, 80 * S}};
        const bool hooped = mini && !(rides() && chase.inside);  // in the driver's seat the screen of the car has the map
        if (hooped && !touch) used.push_back({W - 228 * S, H - 300 * S, W, H});
        stories.panel(u, v, used);
        if (labelMode < 2) stories.markers(u, v, used);
        labels(used);
        if (measure > 1) {
            auto P = [&](vec3 p, vec2& o) {
                vec4 c = r.viewProj.mul(p);
                if (c.w < .1f) return false;
                o = {(c.x / c.w * .5f + .5f) * W, (.5f - c.y / c.w * .5f) * H};
                return true;
            };
            vec3 e = mB;
            if (measure == 2 && !pick(mouse, e)) e = mA;
            vec2 a, b;
            if (P(mA, a) && P(e, b)) {
                u.line(a, b, 5 * S, Color(10, 16, 18, 170));
                u.line(a, b, 2.4f * S, ink);
                for (vec2 q : {a, b}) {
                    u.ring(q.x, q.y, 7 * S, 7 * S, red);
                    u.ring(q.x, q.y, 7 * S, 2 * S, ink);
                }
                float d = length(e - mA);
                vec2 m = toMap(e) - toMap(mA);
                std::string s = d < 1000 ? fmt("%.1f m", d) : fmt("%.3f km", d / 1000),
                            s2 = fmt(tr("level %.1f m, rise %+.1f m", "na horizontal %.1f m, desnível %+.1f m"),
                                     length(m), e.y - mA.y);
                vec2 c = mix(a, b, .5f);
                float w =
                    std::max(r.text.width(s, 20 * S, Text::SERIF_BOLD), r.text.width(s2, 13.5f * S, Text::SERIF)) +
                    32 * S;
                u.cloth(c.x - w / 2, c.y - 70 * S, w, 58 * S, look.cloth, S);
                u.text(c.x - w / 2 + 16 * S, c.y - 44 * S, 20 * S, s, look.ink, 0, Text::SERIF_BOLD);
                u.text(c.x - w / 2 + 16 * S, c.y - 24 * S, 13.5f * S, s2, look.soft, 0, Text::SERIF);
            }
        }
        // place panel
        vec2 m = toMap(cam.eye);
        double la, lo;
        world.proj.toGeo(m, la, lo);
        whereabouts(m);
        float g = world.land(m);
        std::string slope;
        if (way != Way::Drone) {  // of the way one looks along
            const vec2 look = vec2(std::sin(cam.yaw), std::cos(cam.yaw)) * 3.f;
            const float now = rides() ? car.climb() : (world.land(m + look) - world.land(m - look)) / 6;
            steep += (now - steep) * (1 - std::exp(-5 * dt));
            if (const long k = std::lround(std::fabs(steep) * 100); k > 1)
                slope = fmt(steep > 0 ? tr("  ·  climbs %ld %%", "  ·  sobe %ld %%")
                                      : tr("  ·  falls %ld %%", "  ·  desce %ld %%"),
                            k);
        }
        std::string t = !street.empty() ? street
                        : world.in(m)   ? parish
                                        : tr("Outside the model", "Fora do modelo"),
                    s = fmt(tr("%.5f° N  %.5f° W", "%.5f° N  %.5f° O"), la, -lo),
                    s3 = length(m) > EDGE ? fmt(tr("%.0f m from the library", "a %.0f m da biblioteca"), length(m))
                         : way != Way::Drone
                             ? fmt(tr("%.0f m above sea level", "%.0f m acima do nível do mar"), g) + slope
                             : fmt(tr("%.0f m above ground, %.0f m above sea",
                                      "%.0f m acima do solo, %.0f m de altitude"),
                                   cam.eye.y - g, cam.eye.y) +
                                   (length(drift) > .4f ? fmt("  ·  %.0f km/h", double(length(drift)) * 3.6) : "");
        // The name of the place, the hour and the date stand on the picture itself, without a panel.
        const float left = 20 * S, big = std::min((touch ? 22 : 27) * S, (narrow ? W - 40 * S : W * .42f) /
                                                                             r.text.width(t, 1, Text::SERIF_BOLD));
        if (!low || !stories.reading()) {
            onPicture(u, left, 40 * S, big, t, Text::SERIF_BOLD);
            if (!touch) onPicture(u, left, 62 * S, 14.5f * S, env.source || measure ? s + "  ·  " + s3 : s3);
        }
        if (rides() && touch) {  // how fast it goes; without fingers it stands over the small map
            const std::string n = fmt("%.0f", double(std::fabs(car.v)) * 3.6);
            const float unit = r.text.width(" km/h", 14 * S, Text::SERIF), x = W - 20 * S - unit,
                        base = (narrow ? 98 : 40) * S;
            onPicture(u, x - r.text.width(n, 26 * S, Text::SERIF_BOLD), base, 26 * S, n, Text::SERIF_BOLD);
            onPicture(u, x, base, 14 * S, " km/h");
        }
        // clock
        static const char* mon[2][12] = {{"January", "February", "March", "April", "May", "June", "July", "August",
                                          "September", "October", "November", "December"},
                                         {"janeiro", "fevereiro", "março", "abril", "maio", "junho", "julho", "agosto",
                                          "setembro", "outubro", "novembro", "dezembro"}};
        float rise, set;
        riseSet(env.month, env.day, 41.65, -8.436, rise, set);
        auto clk = [&](float h) {
            int q = int(std::lround(h * 60)) % 1440;
            return fmt("%02d:%02d", q / 60, q % 60);
        };
        std::string a = clk(env.hours),
                    b = fmt(tr("%d %s", "%d de %s"), env.day, mon[lang == Lang::Portuguese][env.month - 1]),
                    c = fmt(tr("Sun %s to %s", "Sol das %s às %s"), clk(rise).c_str(), clk(set).c_str());
        const float right = W - 20 * S;
        if (!narrow) {
            const float one = r.text.width("00:00", 27 * S, Text::SERIF_BOLD),
                        two = r.text.width(b, 15 * S, Text::SERIF);
            onPicture(u, right - two, 40 * S, 15 * S, b);
            onPicture(u, right - two - 10 * S - one, 40 * S, 27 * S, a, Text::SERIF_BOLD);
            onPicture(u, right - r.text.width(c, 14.5f * S, Text::SERIF), 62 * S, 14.5f * S, c);
        }
        nowAt[0] = nowAt[1] = {};
        if (!narrow && !today.live && !held) {  // back to the hour that it is
            const std::string n = tr("Now ", "Agora ") + clk(moment().hours);
            const float size = (touch ? 16.5f : 15) * S, high = (touch ? 40 : 32) * S,
                        wide = r.text.width(n, size, Text::SERIF_BOLD), x = right - wide, y = 72 * S + high / 2;
            nowAt[0] = {x - 10 * S, 72 * S}, nowAt[1] = {right + 10 * S, 72 * S + high};
            onPicture(u, x, y + size * .33f, size, n, Text::SERIF_BOLD);
            const Color thread = !touch && onNow(mouse) ? Color(255, 255, 255) : Color(255, 255, 255, 190);
            for (float at = 0; at < wide; at += 6 * S)
                u.line({x + at, y + size * .72f}, {x + std::min(at + 3.8f * S, wide), y + size * .72f}, 1.5f * S,
                       thread);
        }
        // what the colours mean while the mapped / estimated view is on; not beside a card that takes the whole height
        if (env.source && !(low && stories.reading())) {
            const char* K[] = {
                tr("Front seen from the street", "Fachada vista da rua"),
                tr("Seen only from the air, front typical or plain", "Visto só do ar, fachada típica ou lisa")};
            const Color sw[] = {Color(38, 150, 196), Color(236, 138, 44)};
            const bool list = W / S < 1180;
            float w = 0, x, y = (narrow ? under + 10 : 14) * S;
            for (auto k : K)
                w = list ? std::max(w, r.text.width(k, 15 * S, Text::SERIF) + 58 * S)
                         : w + r.text.width(k, 15 * S, Text::SERIF) + 34 * S;
            if (!list) w += 22 * S;
            // in the middle, or as far to the right as the words at the left need, or else below them
            const float words = std::max(r.text.width(t, big, Text::SERIF_BOLD),
                                         touch ? 0.f : r.text.width(s + "  ·  " + s3, 14.5f * S, Text::SERIF));
            x = narrow ? 14 * S : std::max((W - w) / 2, left + words + 18 * S);
            if (!narrow && x + w > W - 240 * S) x = 14 * S, y = (under + (above_ ? 30 : 12)) * S;
            u.cloth(x, y, w, (list ? 64 : 42) * S, look.cloth, S);
            y += (list ? 3 : 4) * S;
            x += 18 * S;
            for (int i = 0; i < 2; i++) {
                u.box(x, y + 11 * S, 12 * S, 12 * S, 3 * S, sw[i]);
                u.text(x + 19 * S, y + 22 * S, 15 * S, K[i], look.ink, 0, Text::SERIF);
                if (list) y += 24 * S;
                else x += r.text.width(K[i], 15 * S, Text::SERIF) + 34 * S;
            }
        }
        // the tools; a page has its own
        if (!page && bar) {
            Toolbar::State t;
            t.on[Toolbar::STORIES] = stories.reading();
            t.on[Toolbar::FOOT] = going() == Way::Foot;
            t.on[Toolbar::DRONE] = going() == Way::Drone;
            t.on[Toolbar::CAR] = going() == Way::Car;
            t.on[Toolbar::NAMES] = labelMode < 2;
            t.on[Toolbar::SOURCE] = env.source;
            t.on[Toolbar::MEASURE] = measure > 0;
            t.hours = env.hours;
            t.clock = a;
            t.settings = {
                {Toolbar::LEVEL, levelText()},
                {Toolbar::SOUND, sound.on() ? tr("Sound: on", "Som: ligado") : tr("Sound: off", "Som: desligado")},
                {Toolbar::LIMIT, paceText()},
                {Toolbar::SPEED,
                 fmt(tr("Mouse speed %.0f %%", "Velocidade do rato: %.0f %%"), double(mouseSpeed) * 100)}};
            for (int k = 1; k <= NPLACES; k++)
                t.places.push_back(tr(PLACES[k % NPLACES].en, PLACES[k % NPLACES].pt));  // the overview comes last
            t.asked = letters;
            for (auto& h : hits) t.found.push_back({int(h.what->kind), h.what->name, about(h), h.from, h.to});
            t.hit = hit;
            t.caret = std::fmod(clockTime(), 1.06) < .6;
#ifndef __EMSCRIPTEN__
            t.full = win && glfwGetWindowMonitor(win);
#endif
            t.held = held;
            t.mouse = held || drag ? vec2(-1, -1) : mouse;
            tools.draw(u, r.text, t, look, W, H, S, hooped ? 232 * S : 0);
            barHigh = (H - tools.top) / S;
        } else tools.hide();
        // minimap
        float edge = H - (barHigh + 20) * S;  // where the right side is still free
        if (hooped && !narrow && !touch) {
            const bool above = (page > 0 ? barRight * W : tools.right) > W - 224 * S;  // the bar would touch it
            const float R = 88 * S, x = W - 118 * S, y = H - 114 * S - (above ? barHigh : 0) * S,
                        span = cam.eye.y - g < 40 ? 260.f : clampv((cam.eye.y - g) * 2.2f, 330.f, EDGE * 1.03f);
            edge = y - R - 18 * S;
            vec2 centre = span > EDGE * .7f || length(m) > EDGE ? mid : m;
            const float wide = length(m) > EDGE ? EDGE * 1.03f : span;
            // the small map is held by an embroidery frame, with the screw that tightens it on top
            u.shade(vec2(x, y + 4 * S), R + 10 * S, 11 * S, Color(24, 16, 10, 120));
            u.ring(x, y, R + 2 * S, R + 2 * S, look.cloth.withA(255));
            u.minimap(x, y, R, centre, wide, cam.yaw, H, mix(Color(255, 255, 255), Color(168, 152, 140), look.night));
            stories.onMap(u, centre, wide, cam.yaw, x, y, R - 3 * S, S);
            const Color wood = mix(Color(255, 255, 255), Color(150, 128, 112), look.night), brass(186, 142, 66),
                        bright(222, 182, 104);
            u.hoop(x, y, R + 11 * S, 12.5f * S, wood);
            u.box(x - 8 * S, y - R - 13 * S, 16 * S, 8 * S, 2 * S, mix(brass, Color(90, 64, 40), look.night * .6f));
            u.box(x - 2.4f * S, y - R - 17 * S, 4.8f * S, 14 * S, 1.6f * S,
                  mix(bright, Color(120, 92, 58), look.night * .6f));
            vec2 off = m - centre;
            float ss = std::sin(cam.yaw), cc = std::cos(cam.yaw);
            vec2 q((off.x * cc - off.y * ss) / wide * R, -(off.x * ss + off.y * cc) / wide * R);
            if (length(q) > R - 10 * S) q = q * ((R - 10 * S) / length(q));
            const vec2 tip = vec2(x, y) + q + vec2(0, -8 * S), l = tip + vec2(-6.4f * S, 14 * S),
                       k = tip + vec2(6.4f * S, 14 * S), in = tip + vec2(0, 10.5f * S);
            for (int i = 0; i < 2; i++) {  // where one is, and which way one looks: up
                const Color c = i ? Color(46, 36, 30) : Color(255, 255, 255);
                const float t_ = (i ? 3.2f : 6.4f) * S;
                u.strand(tip, l, t_, c), u.strand(tip, k, t_, c), u.strand(l, in, t_, c), u.strand(k, in, t_, c),
                    u.strand(tip, in, t_ + S, c);
            }
            const vec2 n = vec2(x, y) + vec2(-ss, -cc) * (R - 14 * S);
            u.ring(n.x, n.y, 9 * S, 9 * S, mix(Color(248, 243, 232, 225), Color(166, 148, 132, 225), look.night));
            u.text(n.x - r.text.width("N", 12.5f * S, Text::SERIF_BOLD) / 2, n.y + 4.3f * S, 12.5f * S, "N",
                   Color(46, 36, 30), 0, Text::SERIF_BOLD);
        }
        if (rides() && !touch && !help) {  // how fast the car goes
            const std::string n = fmt("%.0f", double(std::fabs(car.v)) * 3.6);
            const float w = 96 * S, h = 70 * S, x = W - w - 20 * S, y = edge - 12 * S - h;
            if (y > under * S + 90 * S) {
                u.cloth(x, y, w, h, look.cloth, S);
                u.text(x + (w - r.text.width(n, 32 * S, Text::SERIF_BOLD)) / 2, y + 38 * S, 32 * S, n, look.ink, 0,
                       Text::SERIF_BOLD);
                u.text(x + (w - r.text.width("km/h", 13.5f * S, Text::SERIF)) / 2, y + 56 * S, 13.5f * S, "km/h",
                       look.soft, 0, Text::SERIF);
            }
        }
        climber(u, look, S, W, edge - 12 * S, cam.eye.y - g, under * S + 90 * S);
        if (!low || !stories.reading()) {  // the credit the map's licence asks for, wherever there is room
            const std::string whose = credit();
            const float size = 11.5f * S;
            const size_t cut = r.text.width(whose, size, 1) > W - 30 * S ? whose.find("; ") : whose.size();
            float y = foot_ ? H - 18 * S : (under + (narrow && env.source ? 116 : touch ? 8 : 6)) * S;
            credited += touch && page > 0 ? dt : 0;
            const float seen = .86f * clampv((15 - credited) / 1.5f, 0.f, 1.f);
            if (seen > 0) onPicture(u, left, y, size, whose.substr(0, cut), 1, seen);
            if (seen > 0 && cut < whose.size())
                onPicture(u, left, y + (foot_ ? -15 : 15) * S, size, whose.substr(cut + 2), 1, seen);
        }
        if (held) {  // what a click or E is meant for
            u.ring(W / 2, H / 2, 3.4f * S, 3.4f * S, Color(12, 18, 20, 120));
            u.ring(W / 2, H / 2, 2.1f * S, 2.1f * S, stories.links(mouse) ? Color(120, 226, 120) : ink.withA(225));
        }
        if (bar && !touch && !help && !covered()) {  // how to move, over the bar that has the keys of the tools
            std::string k =
                going() == Way::Foot
                    ? tr("WASD walk, Shift run, Space jump, C crouch, right button closer, E story, F drone, G car, "
                         "H all the keys",
                         "WASD andar, Shift correr, Espaço saltar, C agachar, botão direito aproximar, E história, "
                         "F drone, G carro, H todas as teclas")
                : going() == Way::Car
                    ? tr("WASD drive, Shift faster, Space handbrake, C view from inside, E story, G on foot, F drone, "
                         "H all the keys",
                         "WASD conduzir, Shift mais depressa, Espaço travão de mão, C vista de dentro, E história, G a "
                         "pé, F drone, H todas as teclas")
                    : tr("WASD fly, Space up, C down, Shift faster, right button or wheel closer, F on foot, G car, H all "
                         "the keys",
                         "WASD voar, Espaço subir, C descer, Shift mais depressa, botão direito ou roda aproximar, F a pé, "
                         "G carro, H todas as teclas");
            for (size_t i = 0; (i = k.find(", ", i)) != std::string::npos; i += 6) k.replace(i, 2, "  ·  ");
            const float size = std::min(14.5f * S, (W - 44 * S) / r.text.width(k, 1, Text::SERIF)),
                        w = size * r.text.width(k, 1, Text::SERIF);
            if (size > 11 * S) onPicture(u, (W - w) / 2, H - (barHigh + 11) * S, size, k);
        }
        if (help) {
            const char* L[][2] = {
                {"F", tr("Drone; again: on foot", "Drone; outra vez: a pé")},
                {"G", tr("Car; again: on foot", "Carro; outra vez: a pé")},
                {"W A S D", tr("Move, fly or drive (arrow keys too)", "Andar, voar ou conduzir (também com as setas)")},
                {tr("Mouse", "Rato"),
                 tr("Look around, after a click into the town", "Olhar em volta, depois de clicar na vila")},
                {"Shift", tr("Run, or go faster", "Correr, ou ir mais depressa")},
                {tr("Space, C", "Espaço, C"),
                 tr("Drone: up, down. On foot: jump, crouch", "Drone: subir, descer. A pé: saltar, agachar")},
                {"", tr("Car: handbrake, view from inside", "Carro: travão de mão, vista de dentro")},
                {"E", tr("On foot, by car: story of what is ahead", "A pé, de carro: história do que está à frente")},
                {tr("Right button", "Botão direito"), tr("See things closer", "Ver mais de perto")},
                {tr("Wheel", "Roda"), tr("Closer or further away", "Aproximar ou afastar")},
                {"+  -", tr("Speed of the mouse", "Velocidade do rato")},
                {"B", tr("Head and drone sway or keep still", "Cabeça e drone balançam ou ficam parados")},
                {"P", tr("Search for a street, a shop or a place", "Procurar uma rua, uma loja ou um local")},
                {tr("1 to 9, 0", "1 a 9, 0"),
                 tr("Go to a landmark, 0 for the overview", "Ir para um local, 0 para a vista geral")},
                {tr("I, Enter", "I, Enter"),
                 tr("Stories of the places, on to the next one", "Histórias dos locais, ir para a próxima")},
                {"T, Shift T", tr("Later or earlier", "Mais tarde ou mais cedo")},
                {"Y, Shift Y", tr("A week later or earlier", "Uma semana depois ou antes")},
                {"N", tr("Night or day; Shift: now", "Noite ou dia; Shift: agora")},
                {"K", tr("Let the clock run", "Pôr o relógio a andar")},
                {"L", tr("Names: streets, shops, off", "Nomes: ruas, lojas, desligados")},
                {"R", tr("Measure a distance", "Medir uma distância")},
                {"V", tr("Show what is real", "Mostrar o que é real")},
                {"M, U", tr("Minimap, hide all panels", "Minimapa, esconder todos os painéis")},
                {"X, Shift X",
                 tr("FPS limit: 60, 90, 120, 144, 240, none", "Limite de FPS: 60, 90, 120, 144, 240, nenhum")},
                {"J, Shift J",
                 tr("Graphics: automatic, low, medium, high", "Gráficos: automáticos, baixos, médios, altos")},
                {"O", tr("Sound on and off", "Ligar e desligar o som")},
                {"F3", tr("Drawing speed", "Velocidade de desenho")},
                {"F12", tr("Save a picture", "Guardar uma imagem")},
                {"F11", tr("Full screen", "Ecrã inteiro")},
                {"Esc", tr("Free the mouse, quit", "Libertar o rato, sair")}};
            int n = int(sizeof L / sizeof *L) - (page > 0 ? 3 : 0);
            const float room = H / S - (bar ? barHigh : 0), row = std::min(24.f, (room - 84) / float(n)),
                        size = std::min(14.5f, row * .64f) * S;
            float wide = 0;
            for (int i = 0; i < n; i++) wide = std::max(wide, r.text.width(L[i][1], size, Text::SERIF));
            const float w = wide + 180 * S, h = (float(n) * row + 68) * S, x = (W - w) / 2, y = (room * S - h) / 2;
            u.cloth(x, y, w, h, look.cloth, S);
            const std::string v = std::string(tr("Version ", "Versão ")) + VV_VERSION;
            u.text(x + 24 * S, y + 38 * S, 22 * S, tr("Controls", "Controlos"), look.ink, 0, Text::SERIF_BOLD);
            u.text(x + w - 24 * S - r.text.width(v, 13.5f * S, Text::SERIF), y + 38 * S, 13.5f * S, v, look.soft, 0,
                   Text::SERIF);
            for (int i = 0; i < n; i++) {
                const float at = y + (68 + float(i) * row) * S;
                u.text(x + 24 * S, at, size, L[i][0], look.mark, 0, Text::SERIF_BOLD);
                u.text(x + 152 * S, at, size, L[i][1], look.ink, 0, Text::SERIF);
            }
        }
        if (stories.reading() || help) toast = std::min(toast, .4f);
        if (!covered()) word(dt, bar);  // it waits while the search stands in its place
    }
    void word(float dt, bool bar = true) {  // a word on what has just been done
        const double now = clockTime();
        const float gone = float(std::min(now - wordAt, .5));
        wordAt = now;
        if (toast <= 0) return;
        if (page <= 0) toast -= dt;
        else if (shown) toast -= std::max(dt, gone);  // `dt` is less than what goes by while pictures are slow
        const float S = ui, W = float(fbW),
                    up = touch ? barHigh + (float(fbH) < 520 * S ? 52  // between the hints of the page, or over them
                                            : way == Way::Drone  ? 341
                                                                 : 270)
                         : bar ? barHigh + 64
                               : 92;
        const Look look = Look::at(r.dark());
        const float al = std::min(1.f, toast * 2),
                    size = std::min(16 * S, (W - 64 * S) / r.text.width(toastText, 1, Text::SERIF_BOLD)),
                    w = size * r.text.width(toastText, 1, Text::SERIF_BOLD) + 40 * S, y = float(fbH) - (up + 6) * S;
        r.ui.cloth((W - w) / 2, y, w, 40 * S, look.cloth.withA(int(look.cloth.a * al)), S);
        r.ui.text((W - w) / 2 + 20 * S, y + 20 * S + size * .33f, size, toastText, look.ink.withA(int(255 * al)), 0,
                  Text::SERIF_BOLD);
    }
    // How high the drone is, with the keys that take it up and down. Phones have two buttons of the page for that.
    void climber(Ui& u, const Look& look, float S, float W, float bottom, float high, float top) {
        liftAt[0] = liftAt[1] = {};
        const float w = 96 * S, h = 126 * S, x = W - w - 20 * S, y = bottom - h;
        if (going() != Way::Drone || touch || help || y < top) return;
        liftAt[0] = {x, y}, liftAt[1] = {x + w, bottom};
        u.cloth(x, y, w, h, look.cloth, S);
        const int over = held ? 0 : onLift(mouse);
        for (int way_ : {1, -1}) {
            const bool on = way_ > 0 ? lift > 0 : lift < 0;
            const float yc = way_ > 0 ? y + 26 * S : bottom - 26 * S;
            if (on) redCloth(u, x + 8 * S, yc - 18 * S, w - 16 * S, 36 * S, S);
            else if (over == way_) u.box(x + 9 * S, yc - 17 * S, w - 18 * S, 34 * S, 6 * S, look.mark.withA(34));
            const Color ink = on ? PALE : look.ink;
            const std::string k = way_ > 0 ? tr("Space", "Espaço") : "C";
            const float kw = std::max(20 * S, r.text.width(k, 11.5f * S) + 11 * S), kx = x + (w - kw - 20 * S) / 2,
                        ax = kx + kw + 14 * S, d = 6 * S * float(way_);
            keyCap(u, r.text, kx, yc, S, k, on ? RED : look.cloth.withA(255), ink);
            u.strand({ax, yc + d}, {ax, yc - d}, 2 * S, ink);
            u.strand({ax - 4.4f * S, yc - d * .22f}, {ax, yc - d}, 2 * S, ink);
            u.strand({ax + 4.4f * S, yc - d * .22f}, {ax, yc - d}, 2 * S, ink);
        }
        const std::string v = fmt("%.0f m", double(std::max(0.f, high)));
        u.text(x + (w - r.text.width(v, 19 * S, Text::SERIF_BOLD)) / 2, y + h / 2 + 6 * S, 19 * S, v, look.ink, 0,
               Text::SERIF_BOLD);
    }
    void labels(std::vector<Stories::Box>& used) {
        if (labelMode == 2) return;
        Ui& u = r.ui;
        const float S = ui;
        vec2 m = toMap(cam.eye);
        float g = world.land(m), h = std::max(2.f, cam.eye.y - g);
        int shown = 0;
        const double now = clockTime();
        for (auto& l : world.labels) {
            if ((l.kind == 2 && labelMode != 1) || (l.kind == 0 && stories.named(l.p))) continue;
            float d = length(l.p - cam.eye), lim = l.kind == 2   ? 130 + h * .8f
                                                   : l.kind == 1 ? 900 + h * 3
                                                   : l.prio >= 8 ? 480 + h * 6
                                                                 : 260 + h * 3;
            if (d > lim || (l.kind == 2 && h > 260)) continue;
            vec4 c = r.viewProj.mul(l.p);
            if (c.w < 2) continue;
            float x = (c.x / c.w * .5f + .5f) * fbW, y = (.5f - c.y / c.w * .5f) * fbH;
            if (x < 0 || x > fbW || y < 20 * S || y > fbH) continue;
            float al = smoothst(lim, lim * .8f, d),
                  sz = (l.kind == 1   ? 15.f
                        : l.prio >= 8 ? 14.5f
                                      : 12.5f) *
                       S,
                  w = r.text.width(l.text, sz, l.kind == 2);
            Stories::Box b{x - w / 2 - 6 * S, y - sz - 6 * S, x + w / 2 + 6 * S, y + 7 * S};
            bool hit = b.x0 < 0 || b.x1 > float(fbW);
            for (auto& q : used) hit |= b.x0 < q.x1 && b.x1 > q.x0 && b.y0 < q.y1 && b.y1 > q.y0;
            if (hit) continue;
            // On a house in front of it, a name would seem to be the name of that house.
            const bool hidden = d < 900 && !world.sees(cam.eye, l.p);
            l.clear = now - l.drawn > .3 ? float(!hidden)
                                         : clampv(l.clear + float(now - l.drawn) * (hidden ? -5 : 5), 0.f, 1.f);
            l.drawn = now;
            if (l.clear <= 0) continue;
            al *= l.clear;
            used.push_back(b);
            if (++shown > 46) break;
            vec4 bt = r.viewProj.mul(l.p - vec3(0, l.kind == 1 ? 26.f : l.prio >= 8 ? 1.5f : 3.f, 0));
            if (bt.w > 1 && l.kind != 3) {
                float by = (.5f - bt.y / bt.w * .5f) * fbH;
                if (by > y + 8 * S)
                    u.line({x, y + 5 * S}, {x, std::min(by, y + 70 * S)}, 1.4f * S,
                           Color(255, 255, 255, int(190 * al)));
            }
            Color k = l.kind == 3 ? Color(196, 230, 250) : l.kind == 1 ? Color(255, 236, 190) : Color(255, 255, 255);
            k.a = uint8_t(255 * al);
            u.text(x - w / 2, y, sz, l.text, k, .3f, l.kind == 2);
        }
    }

    // ---- Before the town is there.
    // Two kinds of work have to be done. Any core of the processor can build the town itself. What the graphics card
    // needs, its materials and programs, has to come from the thread that draws. A program with a window does both at
    // the same time, so the window stays alive; a web page has one thread only and does them in turn.
    StartScreen start;
    std::vector<World::Step> steps;
    std::atomic<size_t> step{0};      // of the town, that are done
    std::atomic<double> stepFrom{0};  // when the present one began
    std::atomic<bool> badMap{false};
    std::string mapError, cardError;
    bool cardFailed = false, mixed = false;
    int texCount = 0;
    double begunAt = 0, readyAt = 0;
    float drawnHours = 0;
    std::mutex spentLock;
    std::vector<std::pair<std::string, double>> spent;                // seconds that each part of the start took
    static constexpr int MIXES = TEX_LAYERS + LEAF_LAYERS + FIGURES;  // pictures, which come before all else
    static constexpr float MIX = 3.8f, COMPILE = .6f, GATHER = .6f;   // seconds of these on an ordinary computer

    void speak(Lang l) {  // chosen on the start page, for the next time as well
        lang = l;
        keep("language", l == Lang::Portuguese);
    }
    void enter() {
        start.choosing = false;
        start.chosen(clockTime());
    }
    void took(const char* what, double began) {
        const std::lock_guard<std::mutex> hold(spentLock);
        auto at = std::find_if(spent.begin(), spent.end(), [&](auto& s) { return s.first == what; });
        if (at == spent.end()) at = spent.insert(at, {what, 0});
        at->second += clockTime() - began;
    }
    void begin() {
        steps = world.steps();
        steps.insert(steps.begin(), {tr("Opening the files", "A abrir os ficheiros"), .08f, [this] {
                                         badMap = !world.load(mapError) || !r.people.load(mapError) ||
                                                  !r.arms.load(mapError);
                                         stories.load();
                                     }});
#if VV_ALONE
        // A page has little memory: what is finished goes to the card before the next part is made.
        const auto name = [this](int k) { return steps[steps.size() - size_t(k)].name; };
        steps.insert(steps.end() - 1, {name(2), .04f, [this] { r.takeTown(world); }});
        steps.insert(steps.end() - 5, {name(6), .03f, [this] {
                                           world.packSurfaces();
                                           r.takeSurfaces(world);
                                       }});
#endif
#ifndef __EMSCRIPTEN__
        r.mix();
#endif
        begunAt = stepFrom = clockTime();
    }
    bool buildStep() {  // a part of the town; false when nothing is left
        const size_t k = step;
        if (k >= steps.size() || badMap) return false;
        const double began = clockTime();
        steps[k].run();
        took(steps[k].name, began);
        stepFrom = clockTime();
        step = k + 1;
        return true;
    }
    static const char* mixing() { return tr("Mixing materials", "A misturar os materiais"); }
    static const char* compiling() { return tr("Preparing the graphics card", "A preparar a placa gráfica"); }
    static const char* lighting() { return tr("Lighting the town", "A iluminar a vila"); }
    // What will be needed round the viewer, and before that round the place that a flight goes to.
    Crew crew;
    void lookAhead() {
        world.solid.collect();
        vec3 eye = fly ? to.eye : cam.eye;
        if (rides()) eye += toWorld(car.d * (car.v * 2), 0);
        const vec2 at = toMap(eye);
        const float h = eye.y - world.land(at);
        // A web page does it itself between two pictures. Little of it while somebody walks, for then a picture that
        // comes late is seen; whoever stands still gets everything round him sooner.
        const bool rests = !fly && length(cam.eye - lookedFrom) < 1e-3f;
        lookedFrom = cam.eye;
        const double left = pace.limit ? 1. / pace.limit - workMs / 1000 - .004 : 0;
        const double until = clockTime() + (LIGHT     ? rests ? .004 : .002
                                            : rests   ? clampv(left, .0035, .01)
                                            : walks() ? .0035
                                                      : .007);
        crew.work(until - clockTime());
        while (crew.idle() && clockTime() < until) {
            Chore c = h < 60 ? world.solid.next(at, 70) : nullptr;  // whoever walks needs that first of all
            if (!c) c = r.next(world, eye);
            if (!c && h < 210) c = world.solid.next(at, Walkers::reachOf(h) + 60);
            if (!c && h < 210) c = r.nextWay(world, eye);
            if (!c) break;
            crew.give(std::move(c));
            crew.work(until - clockTime());
        }
    }
    vec3 lookedFrom;
    bool cardStep() {  // a part for the graphics card; false when nothing is left, or while its driver is busy
        if (mixed || cardFailed) return false;
        const double began = clockTime();
        const char* what = compiling();
        bool some = true;
        if (r.startPrograms()) {
        } else if (texCount < MIXES && (r.mixReady() || !r.programsLeft())) {
            if (!r.mixReady()) return false;
            what = mixing();
            r.textureStep();
            texCount++;
        } else if (const size_t waiting = r.programsLeft()) {
            cardFailed = r.finishPrograms(cardError) < 0;
            some = r.programsLeft() < waiting;
        } else {
            if (!r.mixReady()) return false;
            what = mixing();
            if (r.textureStep()) texCount++;
            else mixed = true;
        }
        took(what, began);
        return some;
    }
    bool failed() const { return badMap || cardFailed; }
    bool built() const { return step >= steps.size(); }
    const char* stage() const {
        const size_t k = step;  // read once: it may go on meanwhile
        if (k < steps.size()) return steps[k].name;
        if (mixed) return lighting();
        return texCount >= MIXES && r.programsLeft() ? compiling() : mixing();
    }
    // How much is done, in seconds of an ordinary computer. `next` receives what the present stage adds to it.
    float done(float& all, float* next = nullptr) const {
        const size_t k = step;
        float town = 0, before = 0;
        for (size_t i = 0; i < steps.size(); i++) {
            town += steps[i].seconds;
            if (i < k) before += steps[i].seconds;
        }
        const float mix = MIX * (.52f * std::min(1.f, float(texCount) / float(MIXES)) +
                                 .48f * clampv(float(texCount - MIXES) / float(r.mixes() - MIXES), 0.f, 1.f)),
                    card = COMPILE * r.programsDone();
        all = town + MIX + COMPILE + GATHER;
        if (next)
            *next = k < steps.size()                        ? steps[k].seconds
                    : mixed                                 ? GATHER
                    : texCount >= MIXES && r.programsLeft() ? COMPILE - card
                                                            : MIX - mix;
        return before + (mixed ? MIX : mix) + card;
    }
    static double toll(double taken, float work) {  // seconds that this computer takes for one of those
        return work < .5f ? .7 : clampv(taken / double(work), .02, 20.);
    }
    Camera opening() const {
        const int k = stories.find(first);
        return k < 0 ? placeCam(1) : storyCam(k);
    }
    void welcome() {
        cam = footCam(1);  // one begins on foot, in front of the library
        way = Way::Foot;
        lens = LENS;
        afoot = 1;
        foot.stand(world, toMap(cam.eye));
        say(touch
                ? tr("Tap a heart to read the story of that place", "Toque num coração para ler a história desse local")
                : tr("Click to look around with the mouse, and walk with W A S D. F is the drone, G the car.",
                     "Clique para olhar em volta com o rato e ande com W A S D. F é o drone, G é o carro."),
            touch ? 4.5f : 10);
        if (loud) sound.turn(true);
        if (back.on && world.in(back.p, 5)) return comeBack();
        if (first.empty()) return;
        if (const int k = stories.find(first); k >= 0) arrive(k);
        else if (LIGHT)
            say(tr("That place is only in the edition for computers", "Esse local só existe na edição para computador"),
                10);
    }
    void comeBack() {
        toast = 0;
        cam.yaw = back.yaw;
        if (back.way == Way::Drone) {
            way = Way::Drone;
            cam.eye = toWorld(back.p, world.land(back.p) + std::max(back.high, 2.f));
            cam.pitch = back.pitch;
            cam.fov = wide = 62;
            afoot = 0;
            return;
        }
        const vec2 p = world.solid.nearest(back.p, ROOM, 60);
        foot.stand(world, p);
        cam.eye = toWorld(p, world.footAt(p) + OnFoot::EYES);
        cam.pitch = clampv(back.pitch, -.5f, .5f);
        if (back.way == Way::Car) drive(p, back.yaw, 25);
    }
    void arrive(int k) {  // on foot at the place of a story, its card open
        stories.open(k);
        visit(k);
        fly = false;
        cam = to;
        wide = to.fov;
        walkOn();
    }
    int handed = 0;
    bool hand() {  // the finished town to the graphics card, a part a call; false after the last one
        static const char* const PART[] = {
            "town", "trees, cars and walkers", "people", "names", "ground", "light around", "far country"};
        note(PART[handed]);
        return r.uploadPart(world, handed++);
    }
    void show() {
        const double began = clockTime();
        if (!handed) {
            r.populate(world, opening(), env);
            r.upload(world);
        }
        // where little memory is, close-up detail is only made while one goes about
        const size_t bytes = LIGHT ? 0 : r.prepare(world, opening().eye);
        r.allThere();
        crew.open();
        if (bytes) logf("%.1f MB of close-up detail made ready\n", double(bytes) / 1e6);
        took(lighting(), began);
        start.close();
        ready = true;
        readyAt = clockTime();
        cam = placeCam(1);
        logf(
            "%d buildings, %d with the front as seen from the street, %d seen only from the air, %.1f km of streets, %d trees, %zu triangles before close-up detail, %.0f MB\n",
            world.stats.seen + world.stats.aerial, world.stats.seen, world.stats.aerial, world.stats.roadKm,
            world.stats.trees, world.stats.tris, double(world.stats.bytes) / 1048576);
    }
#ifdef __EMSCRIPTEN__
    // The page draws the start screen (web/index.html). While a step runs, the page cannot do anything else, so it
    // hears one picture ahead what comes, how far that will move the bar and how long it may take.
    const char* told = nullptr;
    void tell() {
        float all, next, d = done(all, &next);
#if !VV_ALONE
        if (const size_t k = step; k < steps.size()) {  // the step at work counts by the time it usually takes
            float town = 0;
            for (size_t i = 0; i < k; i++) town += steps[i].seconds;
            const float in =
                steps[k].seconds *
                float(clampv((clockTime() - stepFrom) / (steps[k].seconds * toll(stepFrom - begunAt, town)), 0., .95));
            d += in, next = std::max(.02f, next - in);
        }
#endif
        told = stage();
        pageStage(told, d / all, (d + next) / all, next * toll(clockTime() - begunAt, d));
    }
#if VV_ALONE
    // The page is built in short steps. The next one follows at once and does not wait for the screen, except after a
    // new line of text, which should be seen; and when only the graphics card is still at work.
    enum class Next { Now, Seen, Later } next = Next::Seen;
    void load() {
        next = Next::Seen;
        if (steps.empty()) begin();
        if (failed()) return;
        if (told != stage()) return tell();
        const double began = clockTime();
        if (built() && mixed) {
            if (handed < 7 && hand()) return;
            show();
            r.warm = 0;
            return welcome();
        }
        next = Next::Later;
        while (r.startPrograms() || buildStep() || cardStep()) {
            next = Next::Now;
            if (told != stage() || clockTime() - began > .03) break;
        }
        if (told == stage() && !mixed && built()) tell();  // many small steps: a better guess from time to time
    }
#else
    // With more threads the town is built beside the page, which goes on moving. Here only the graphics card gets its
    // part.
    enum class Next { Now, Seen, Later } next = Next::Seen;
    std::thread builder;
    double sharedAt = 0;
    void load() {
        next = Next::Seen;
        const double began = clockTime();
        if (steps.empty()) return begin(), tell();
        if (failed()) return;
        if (!builder.joinable() && !built()) {
            buildStep();  // the files belong to the thread of the page
            if (failed()) return;
            for (const char* f :
                 {"fronts.txt", "figures.bin", "fonts/Inter-SemiBold-latin.ttf", "fonts/TownSignSerif.ttf"})
                keepFile(f);
            r.mix();
            builder = std::thread([this] {
                while (buildStep()) {}
            });
            return tell();
        }
        if (built() && builder.joinable()) {
            builder.join();
            r.populate(world, opening(), env);
        }
        if (built() && mixed) {
            if (told != stage()) return tell();
            if (handed < 7 && hand()) return;
            show();
            r.warm = 0;
            return welcome();
        }
        while (clockTime() - began < .01 && (r.startPrograms() || cardStep())) {}
        if (told != stage() || began - sharedAt > .5) sharedAt = began, tell();
        next = Next::Later;
    }
#endif
#else
    std::thread builder;
    bool lightingShown = false;
    void drawStart() {
        drawInto(0);
        setView(0, 0, fbW, fbH);
        glClearColor(.075f, .1f, .105f, 1);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        const float W = float(fbW), H = float(fbH);
        if (start.choosing) start.choice(r.ui, W, H, ui, clockTime());
        else if (failed()) {
            const std::string& e = badMap ? mapError : cardError;
            r.ui.text((W - r.text.width(e, 15 * ui)) / 2, H / 2, 15 * ui, e, Color(255, 180, 170));
        } else {
            if (steps.empty()) {
                begin();
                builder = std::thread([this] {
                    while (buildStep()) {}
                });
            }
            const double now = clockTime(), since = stepFrom;
            const size_t k = step;
            float all, town = 0, d = done(all);
            for (size_t i = 0; i < k; i++) town += steps[i].seconds;
            if (k < steps.size())  // the step at work counts by the time it usually takes
                d += steps[k].seconds *
                     float(clampv((now - since) / (steps[k].seconds * toll(since - begunAt, town)), 0., .95));
            const float share = clampv(d / all, .001f, 1.f);
            start.loading(r.ui, W, H, ui, stage(), share, float(now - begunAt) * (1 - share) / share, now);
            lightingShown = built() && mixed;
        }
        r.flushUi(fbW, fbH);
    }
    void load() {  // after a picture has been shown
        if (steps.empty() || failed()) return;
        const double began = clockTime();
        while (clockTime() - began < .03 && cardStep()) {}
        if (!lightingShown) return;  // this one takes a moment, so it is announced first
        builder.join();
        show();
        welcome();
        pace.limit = asked;
        follow();
    }
    bool loadAll() {  // without a window to look at
        begin();
        while (r.startPrograms()) {}
        while (buildStep()) {}
        while (!mixed && !failed())
            if (!cardStep()) std::this_thread::sleep_for(std::chrono::milliseconds(3));
        if (failed()) return false;
        show();
        return true;
    }
#endif
    // The time between two pictures. The clock wobbles a little where the screen does not, and houses that pass by
    // would shake with it.
    double last = 0, shownAt = 0, beat = 1 / 60.;
    float passed() {
#ifdef __EMSCRIPTEN__
        const double now = pageTime();  // when the browser began this picture
#else
        const double now = clockTime();
#endif
        const double real = now - last;
        last = now;
        if (real > .1 || real < 0 || std::fabs(now - shownAt) > .15) {
            shownAt = now;
            return float(clampv(real, 0., .1));
        }
        beat += (real - beat) * .06;
        double usual = beat;
        if (const double one = pace.between(); one > 0) usual = one * std::max(1., std::round(real / one));
        const double step = std::max(0., usual + (now - shownAt - usual) * .15);
        shownAt += step;
        return float(step);
    }
    int drawn = 0;  // pictures so far
    void frame() {
        const float dt = passed();
        int w, h;
        pixelSize(win, w, h);
        if (w > 0 && h > 0) {
            fbW = w;
            fbH = h;
        }
        int ww, wh;
        windowSize(win, ww, wh);
        if (page > 0)  // as large as the page makes its bar, seat() in web/index.html
            ui = page * (touch ? 1.f : clampv(float(fbH) / page / 1000, 1.f, 3.f));
        else {
            float sx = 1, sy = 1;
#ifndef __EMSCRIPTEN__
            glfwGetWindowContentScale(win, &sx, &sy);  // the size of text that was chosen in the system settings
#endif
            const float dots = ww > 0 ? float(fbW) / float(ww) : 1.f;
            ui = clampv(std::max({sx, dots, float(fbH) / 1000}), 1.f, 3.f);
        }
        if (!ready) {
#ifdef __EMSCRIPTEN__
            load();
#else
            drawStart();
#endif
            return;
        }
        changeLevel();
        timeS += dt;
        const double moment = clockTime();
        const bool weighs = LIGHT && page > 0 && moment > weighAt;
        if (!weighs) lookAhead();
        counted++;
        if (stats && lastAt > 0) {  // the longest time from one picture to the next, over some seconds
            const double gap = (moment - lastAt) * 1000;
            if (gap >= longest || moment > longestAt + 5) longest = gap, longestAt = moment;
        }
        lastAt = moment;
        if (const double since = moment - countFrom; since > .5) {
            fps = counted / since;
            countFrom += since;
            counted = 0;
        }
        today.step(env);
        if (clockRun) {
            env.hours += dt / 4;
            if (env.hours >= 24) env.hours -= 24;
        }
        if (held && stories.reading()) {  // a card has things to click on
            regain = true;
            hold(false);
        } else if (regain && !stories.reading()) {
            regain = false;
            hold(true);
        }
        if (held) mouse = vec2(float(fbW), float(fbH)) / 2;
        move(dt);
        atTheEnd();
        drawInto(0);
        const float jump = std::fabs(env.hours - drawnHours);
        if (std::min(jump, 24 - jump) > .9f) r.restart();  // nothing of the old light may linger in the new picture
        drawnHours = env.hours;
        accompany();
        if (sound.on()) {
            const vec2 ear = toMap(cam.eye);
            sound.listen(world, r.cars(), env, ear, cam.eye.y - world.land(ear), cam.yaw,
                         rides() && chase.inside, dt);
        }
        if (weighs) waitForCard();  // for whatever is left of the picture before
        const double begun = clockTime();
        r.perPart = stats;
        r.watch(true);
        r.draw(world, lensed(), env, fbW, fbH, timeS, dt, false);
        if (uiOn) hud(dt);
        else tools.hide(), word(dt);
#ifdef __EMSCRIPTEN__
        if (stories.news()) pageSay(stories.spoken().c_str());  // for those who have the screen read to them
#endif
        if (stats) {
            std::string now = fmt(tr("%.0f FPS now, %d x %d, %.1f million triangles, quality %d",
                                     "%.0f FPS agora, %d x %d, %.1f milhões de triângulos, qualidade %d"),
                                  fps, int(std::lround(float(fbW) * r.sharp)), int(std::lround(float(fbH) * r.sharp)),
                                  double(r.trisDrawn) * 1e-6, r.q.level);
            now += fmt(tr(", processor %.1f ms", ", processador %.1f ms"), workMs);
            if (const double ms = LIGHT ? cardTook : double(r.cardMs); ms > 0)
                now += fmt(tr(", graphics card %.1f ms", ", placa gráfica %.1f ms"), ms);
            now += fmt(tr(", longest wait %.0f ms", ", espera mais longa %.0f ms"), longest);
            // Lines that are wider than the window go on below, after a comma. On a phone they begin under the name of the street.
            float below = fbW < fbH ? 104 * ui : 26 * ui;
            auto tell = [&](std::string rest, float size) {
                while (!rest.empty()) {
                    size_t cut = rest.size();
                    while (r.text.width(rest.substr(0, cut), size) > float(fbW) - 24 * ui) {
                        const size_t comma = cut > 3 ? rest.rfind(", ", cut - 3) : std::string::npos;
                        if (comma == std::string::npos) break;
                        cut = comma + 1;
                    }
                    const std::string l = rest.substr(0, cut);
                    r.ui.text((float(fbW) - r.text.width(l, size)) / 2, below, size, l, Color(255, 255, 255), .35f);
                    below += size * 1.4f;
                    rest = cut < rest.size() ? rest.substr(cut + 1) : "";
                }
            };
            tell(now, 13 * ui);
            const std::string head = tr("Start:", "Arranque:");
            std::string l = head;
            const float room = float(fbW) - 640 * ui;  // between the panels in the corners
            double sum = 0;
            for (auto& [n, s] : spent) {
                sum += s;
                if (s >= .4) l += fmt(" %s %.1f s,", n.c_str(), s);
            }
            const std::string end =
                fmt(tr(" in all %.1f s of work, ready after %.1f s", " ao todo %.1f s de trabalho, pronto em %.1f s"),
                    sum, readyAt - begunAt);
            tell((r.text.width(l + end, 11 * ui) > room ? head : l) + end, 11 * ui);
            if (r.cardMs > 0) {
                const char* const PART[Renderer::PARTS] = {tr("Shadows", "Sombras"),
                                                           tr("mirror", "espelho"),
                                                           tr("houses", "casas"),
                                                           tr("trees, things", "árvores, coisas"),
                                                           tr("cars", "carros"),
                                                           tr("people", "pessoas"),
                                                           tr("far trees", "árvores ao longe"),
                                                           tr("grass", "relva"),
                                                           tr("ground", "chão"),
                                                           tr("sky", "céu"),
                                                           tr("air", "ar"),
                                                           tr("finish", "acabamento")};
                std::string s;
                for (int k = 0; k < Renderer::PARTS; k++)
                    s += (k ? ", " : "") + fmt("%s %.1f", PART[k], double(r.partMs[k]));
                tell(s + " ms", 11 * ui);
            }
        }
#ifndef __EMSCRIPTEN__
        if (const double since = clockTime() - readyAt; since < .7)  // the start screen fades away
            r.ui.box(0, 0, float(fbW), float(fbH), 0, Color(19, 26, 27, int(255 * (1 - since / .7))));
#endif
        r.flushUi(fbW, fbH);
        r.watch(false);
        const double given = clockTime();
        workMs = lerp(workMs, (given - begun) * 1000, .05);
        if (weighs) {
            waitForCard();
            weigh(clockTime() - given);
        }
        drawn++;
    }
    // On a phone the number of dots follows the time that the graphics need for them. Phones do not tell it, so now and
    // then the program waits until a picture is finished. What lies ahead has to wait too, or that picture would be
    // late.
    Dots dots;
    double weighAt = 0, cardTook = 0;  // when the next picture is waited for, and how many ms the last one took
    void weigh(double card) {
        const double now = clockTime();
        weighAt = readyAt + 2;  // the first pictures wait for the graphics programs
        if (now < weighAt) return;
        cardTook = card * 1000;
        share = dots.next(card, 1. / std::min(pace.limit ? pace.limit : 60, pace.screen() ? pace.screen() : 60));
        weighAt = now + dots.again();
    }
    double workMs = 0;  // of this program in a frame, without the graphics card
    double fps = 0, countFrom = 0;
    double lastAt = 0, longest = 0, longestAt = 0;
    int counted = 0;  // pictures since then
    // Draws fewer pixels when the graphics card cannot keep up, and more again when it can. Where the card tells how
    // long a picture takes, that decides: a window in the background is slow as well, but not for that reason.
    double paceFrom = 0, paceLast = 0;
    int paceFrames = 0, slow = 0, quick = 0;
    float most = 1, share = 1, base = 1;  // the most that worked, what is drawn now; `base` is what the page allows
    double rate = 60;                     // pictures a second that the screen can show
    void keepPace(double now) {
        const bool gap = now - paceLast > .4;  // the window was hidden: this stretch does not count
        paceLast = now;
        if (now - readyAt < 4 || gap) {
            paceFrom = now;
            paceFrames = 0;
            r.sharp = base * share;
            return;
        }
        if (LIGHT) return void(r.sharp = base * share);  // weigh() decides
        paceFrames++;
        if (now - paceFrom < 2.5) return;
        const double v = paceFrames / (now - paceFrom);
        paceFrom = now;
        paceFrames = 0;
        const bool modest = r.q.level < 1;
        // Who asks for more pictures than usual gets them, if need be somewhat softer ones.
        const int asked = page > 0 && pace.screen() ? std::min(pace.limit, pace.screen()) : pace.limit;
        const float more = std::max(1.f, float(asked) / float(Pace::USUAL));
        if (r.cardMs > 0) {
            const float room = modest ? 24.f : 14.6f, need = r.cardMs;  // milliseconds for a picture
            const double few = modest ? 34 : 52;
            if (need > room * 1.18f && v < few)
                share = std::max(.45f, share * clampv(std::sqrt(room / need), .72f, .94f));
            else if (more > 1 && need * more > room * 1.18f && v < few * double(more))
                share = std::min(share, std::max(.7f, share * clampv(std::sqrt(room / more / need), .72f, .94f)));
            else if (need * more < room * .72f)
                share = std::min(1.f, share * std::min(1.25f, std::sqrt(room / more * .9f / need)));
        } else {
            rate = std::max(rate, v);
            slow = v < std::min(modest ? 24. : 36., rate * .7) ? slow + 1 : 0;
            quick = v > std::min(modest ? 40. : 54., rate * .9) && share < most ? quick + 1 : 0;
            if (slow > 1 && share > .5f) {
                if (share < 1) most = share * .82f;
                share = std::max(.45f, share * .82f);
                slow = 0;
            } else if (quick > 3) {
                share = std::min(most, share / .82f);
                quick = 0;
            }
        }
        r.sharp = base * share;
        judge(now);
    }
    // Nobody has chosen how much detail there is to be. If the card cannot keep up although it draws far fewer pixels,
    // it gets a lower level, and one that has little to do gets a higher one, but never again one that was too much.
    double settledAt = 0;
    int weak = 0, strong = 0;
    void judge(double now) {
        if (wanted >= 0 || LIGHT || r.changing() || now - std::max(readyAt, settledAt) < 12) return;
        const int l = r.q.level;
        const float full = r.cardMs / (share * share);  // for a picture with all its pixels, 0 if nobody knows
        const bool few = pace.limit && pace.limit < 50;
        weak = l > 0 && (full > 0 ? full > 27 : share < .6f && !few) ? weak + 1 : 0;
        strong = l < highest && full > 0 && full < (l ? 5.f : 6.f) ? strong + 1 : 0;
        if (weak >= 4) highest = l - 1, refit(l - 1);
        else if (strong >= 5) refit(l + 1);
    }
#ifndef __EMSCRIPTEN__
    int winX = 80, winY = 80, winW = 1440, winH = 860;  // the window before it filled the screen
    void fullScreen() {
        if (glfwGetWindowMonitor(win)) {
            glfwSetWindowMonitor(win, nullptr, winX, winY, winW, winH, 0);
            return follow();
        }
        glfwGetWindowPos(win, &winX, &winY);
        glfwGetWindowSize(win, &winW, &winH);
        GLFWmonitor* on = screenHere();
        if (const GLFWvidmode* m = on ? glfwGetVideoMode(on) : nullptr)
            glfwSetWindowMonitor(win, on, 0, 0, m->width, m->height, m->refreshRate);
        follow();
    }
    GLFWmonitor* screenHere() const {  // the one that holds the middle of the window
        if (GLFWmonitor* whole = glfwGetWindowMonitor(win)) return whole;
        int n = 0;
        GLFWmonitor** all = glfwGetMonitors(&n);
        if (n < 2) return glfwGetPrimaryMonitor();
        int left, top, w, h;
        glfwGetWindowPos(win, &left, &top);
        glfwGetWindowSize(win, &w, &h);
        for (int k = 0; k < n; k++) {
            int x, y;
            glfwGetMonitorPos(all[k], &x, &y);
            const GLFWvidmode* m = glfwGetVideoMode(all[k]);
            const int cx = left + w / 2, cy = top + h / 2;
            if (m && cx >= x && cx < x + m->width && cy >= y && cy < y + m->height) return all[k];
        }
        return glfwGetPrimaryMonitor();
    }
    // Keeps the pace on the screen that the window is on.
    int asked = Pace::USUAL;  // the limit for the town; the start screen never needs more than the usual one
    int screenRate = 0;
    int rateHere() const {
        GLFWmonitor* on = screenHere();
        const GLFWvidmode* m = on ? glfwGetVideoMode(on) : nullptr;
        return m ? m->refreshRate : 0;
    }
    void follow() {
        screenRate = rateHere();
        glfwSwapInterval(pace.interval(screenRate));
    }
    void moved() {
        if (rateHere() != screenRate) follow();
    }
    // A picture that is drawn without a window.
    struct Canvas {
        int W, H;
        GLuint fb[2], rb[2], tx;
        std::vector<uint8_t> px;
        Canvas(int w, int h) : W(w), H(h), px(size_t(w) * size_t(h) * 3) {
            glGenFramebuffers(2, fb);
            glGenRenderbuffers(2, rb);
            glGenTextures(1, &tx);
            drawInto(fb[1]);
            glBindTexture(GL_TEXTURE_2D, tx);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, W, H, 0, GL_RGB, GL_UNSIGNED_BYTE, nullptr);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tx, 0);
            drawInto(fb[0]);
            glBindRenderbuffer(GL_RENDERBUFFER, rb[0]);
            glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, W, H);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, rb[0]);
            glBindRenderbuffer(GL_RENDERBUFFER, rb[1]);
            glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, W, H);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, rb[1]);
        }
        ~Canvas() {
            drawInto(0);
            glDeleteFramebuffers(2, fb);
            glDeleteRenderbuffers(2, rb);
            glDeleteTextures(1, &tx);
        }
        void begin() const { drawInto(fb[0]); }
        const std::vector<uint8_t>& read() {  // the lowest row first
            glBindFramebuffer(GL_READ_FRAMEBUFFER, fb[0]);
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fb[1]);
            glBlitFramebuffer(0, 0, W, H, 0, 0, W, H, GL_COLOR_BUFFER_BIT, GL_NEAREST);
            drawInto(fb[1]);
            glPixelStorei(GL_PACK_ALIGNMENT, 1);
            glReadPixels(0, 0, W, H, GL_RGB, GL_UNSIGNED_BYTE, px.data());
            return px;
        }
    };
    // Renders one picture of any size, averaged over several frames.
    bool save(const std::string& file, int W, int H, bool withUi,
              bool now = false) {  // `now`: with everybody where he is
        Canvas canvas(W, H);
        const int ow = std::exchange(fbW, W), oh = std::exchange(fbH, H);
        const float ou = std::exchange(ui, std::max(1.f, float(H) / 900.f));
        canvas.begin();
        r.restart();
        if (wasSeated) {  // the map in the car has to know how dark it is
            r.draw(world, cam, env, W, H, timeS, 0, !now);
            mapped = 0;
            accompany();
            r.restart();
        }
        for (int k = 0; k < (live > 0 ? 1 : samples); k++) r.draw(world, cam, env, W, H, timeS, now ? 0 : .016f, !now);
        for (int k = 0; k < int(live * 60); k++) r.draw(world, cam, env, W, H, timeS += 1 / 60.f, 1 / 60.f, false);
        posing = true;
        if (withUi) hud(0);
        posing = false;
        r.flushUi(W, H);
        fbW = ow;
        fbH = oh;
        ui = ou;
        stbi_flip_vertically_on_write(1);
        return stbi_write_png(file.c_str(), W, H, 3, canvas.read().data(), W * 3) != 0;
    }
    // Draws places at the corners of houses, on foot and from the air, twice each: with and without what houses hide.
    // Not a dot may differ.
    int checkHidden(int count, int W, int H) {
        Canvas canvas(W, H);
        Rng g{uint64_t(count)};             // other places for another number
        r.q.shadow = 0, r.q.probe = false;  // the same in both pictures, and most of the work
        env.traffic = false;                // nobody comes back to quite the same place
        std::vector<int> near;
        for (size_t k = 0; k < world.buildings.size(); k++)
            if (length(world.buildings[k].c) < 700) near.push_back(int(k));
        int done = 0, wrong = 0, grains = 0;
        size_t with = 0, without = 0;
        for (int t = 0; t < count * 20 && done < count; t++) {
            const Building& b =
                world.buildings[g.chance(.7f) ? size_t(near[size_t(g.range(0, float(near.size()) - .5f))])
                                              : size_t(g.range(0, float(world.buildings.size()) - .5f))];
            const size_t n = b.fp.size(), c = size_t(g.range(0, float(n) - .01f));
            const vec2 to = normalize(b.fp[(c + 1) % n] - b.fp[c]), from = normalize(b.fp[c] - b.fp[(c + n - 1) % n]),
                       out = normalize(perpR(to) + perpR(from) + vec2(1e-4f, 0)),
                       p = b.fp[c] + out * (g.chance(.5f) ? g.range(.4f, 1.6f) : g.range(1.6f, 12.f));
            if (!world.in(p, 4) || world.buildingAt(p, .3f)) continue;
            world.solid.prepare(p, 20);
            if (!world.solid.room(p, .3f)) continue;
            const float up = g.chance(.65f) ? OnFoot::EYES : g.chance(.6f) ? g.range(2, 12) : g.range(12, 58);
            const vec2 look = g.chance(.5f) ? to : from;
            cam.eye = toWorld(p, world.footAt(p) + up);
            cam.yaw = std::atan2(look.x, look.y) + (g.chance(.5f) ? PI : 0) + g.range(-.6f, .6f);
            cam.pitch = up < 3 ? g.range(-.1f, .1f) : -g.range(0, .5f);
            cam.fov = 62;
            std::vector<uint8_t> px[2];
            for (int k = 0; k < 2; k++) {
                r.hidden.on = !k;
                canvas.begin();
                r.restart();
                r.draw(world, cam, env, W, H, timeS, .016f, true);
                px[k] = canvas.read();
                (k ? without : with) += r.trisDrawn;
            }
            int differ = 0, most = 0;
            for (size_t i = 0; i < px[0].size(); i += 3) {
                int d = 0;
                for (size_t q = 0; q < 3; q++) d = std::max(d, std::abs(int(px[0][i + q]) - int(px[1][i + q])));
                differ += d > 2;  // the light of the picture as a whole may turn a dot by one step
                most = std::max(most, d);
            }
            if (++done % 25 == 0) logf("  %d views\n", done);
            // Far away a dot of a wall's foot may show through the ground above it. A house that is missing is more
            // than that.
            if (differ && differ < 40) grains++;
            else if (differ) {
                wrong++;
                logf("  %d dots differ by up to %d: --cam %.2f,%.2f,%.2f,%.2f,%.2f\n", differ, most, double(p.x),
                     double(p.y), double(cam.eye.y - world.groundAt(p)), double(cam.yaw * 180 / PI),
                     double(cam.pitch * 180 / PI));
            }
        }
        r.hidden.on = true;
        logf(
            "Hidden houses\n  %d views, %d of them differ, %d more by single dots; %.1f instead of %.1f million triangles a picture\n",
            done, wrong, grains, double(with) / done * 1e-6, double(without) / done * 1e-6);
        return wrong ? 1 : 0;
    }
    // Films a walk: every picture in turn as raw RGB, the upper row first, into a file or a pipe. With `every` above 1
    // only some of the pictures are drawn, to look at the walk before it is filmed.
    bool film(const Route& way, const std::string& file, int W, int H, int rate, int every) {
        std::FILE* out = std::fopen(file.c_str(), "wb");
        if (!out) return false;
        Canvas canvas(W, H);
        const auto ground = [&](vec2 p) { return world.footAt(p); };
        const float dt = way.step / float(rate);
        env.onFoot = true;
        r.patient = true;
        r.q.post.shutter = way.shutter;
        world.solid.prepare(way.at(0, ground).p, 60);
        float feet = ground(way.at(0, ground).p), swing = 0, phase = 0;
        vec2 aside;
        const int before = 4 * rate, count = int(std::lround(way.seconds() * float(rate)));
        const double began = clockTime();
        bool ok = true, wasMet = false, wasHit = false;
        for (int k = -before; k < count && ok; k++) {  // the town has been going on for a while when the film begins
            const Route::Moment m = way.at(std::max(0.f, float(k) / float(rate)), ground);
            world.solid.prepare(m.p, 40);
            const vec2 room = r.around(m.p, .8f) - m.p;  // somebody stands there: past him
            aside = aside + (room - aside) * (1 - std::exp(-5 * dt));
            const vec2 p = m.p + aside;
            const bool met = length(room) > .01f, hit = !world.solid.room(p, OnFoot::R);
            if (k >= 0 && (k % rate == 0 || (met && !wasMet) || (hit && !wasHit))) {
                std::string more = hit ? "  THROUGH SOMETHING" : "";
                if (met) more += fmt("  somebody in the way, %.1f %.1f makes room", double(room.x), double(room.y));
                logf("%5.2f s  %.1f %.1f  %.1f m/s  heading %.0f%s\n", double(k) / rate, double(p.x), double(p.y),
                     double(m.speed), double(m.yaw * 180 / PI), more.c_str());
            }
            wasMet = met, wasHit = hit;
            feet += (ground(p) - feet) * (1 - std::exp(-12 * dt));
            const float speed = k < 0 ? 0 : m.speed;
            swing += (std::min(speed / OnFoot::WALK, 1.5f) - swing) * (1 - std::exp(-6 * dt));
            phase = std::fmod(phase + speed * dt * 2 * PI / (1.7f + .33f * speed), 2 * PI);
            const vec2 right(std::cos(m.yaw), -std::sin(m.yaw));
            cam.eye = toWorld(p + right * (std::sin(phase) * .009f * swing),
                              feet + OnFoot::EYES - std::cos(phase * 2) * .013f * swing);
            cam.yaw = m.yaw;
            cam.pitch = m.pitch;
            cam.fov = m.fov;
            timeS += dt;
            const float now = float(k) / float(rate);  // a few pictures before the first one, for the blending
            if (now >= way.part.y || now < way.part.x - (every > 1 ? 0.f : .3f) ||
                (every > 1 ? k < 0 || k % every : k < -12)) {
                r.pass(world, cam, env, timeS, dt);
                continue;
            }
            canvas.begin();
            if (every > 1) r.restart();
            r.draw(world, cam, env, W, H, timeS, dt, false);
            if (k < 0 || now < way.part.x) continue;
            const std::vector<uint8_t>& px = canvas.read();
            for (int y = H - 1; y >= 0 && ok; y--)
                ok = std::fwrite(px.data() + size_t(y) * size_t(W) * 3, 3, size_t(W), out) == size_t(W);
            if (k % 10 == 0) logf("picture %d of %d, %.0f s\n", k + 1, count, clockTime() - began);
        }
        std::fclose(out);
        return ok;
    }
#endif
};
static App app;

// Compares model distances with geodesic distances on the WGS84 ellipsoid: the proof of the 1:1 scale.
// The numbers that the README and the pages about the model tell. tools/uptodate.py asks for them.
// Looks for the ground that is left over between a street and the wall beside it, for tools/gaps.py: a line for each piece
// with its kind and its corners in millimetres.
static int seekGaps(const std::string& to) {
    World& w = app.world;
    if (std::string e; !w.load(e)) {
        logf("%s\n", e.c_str());
        return 1;
    }
    for (auto& s : w.steps()) s.run();
    std::string o;
    for (const World::Gap& g : w.gaps) {
        o += std::to_string(g.kind);
        for (auto& q : g.p) o += " " + std::to_string(q.x) + " " + std::to_string(q.y);
        o += "\n";
    }
    FILE* f = std::fopen(to.c_str(), "wb");
    if (!f) return 1;
    std::fwrite(o.data(), 1, o.size(), f);
    return std::fclose(f) ? 1 : 0;
}

static int facts() {
    World& w = app.world;
    if (std::string e; !w.load(e)) {
        logf("%s\n", e.c_str());
        return 1;
    }
    int outlines = 0, fronts = 0, trees = 0, points = 0;
    for (auto& [id, k] : w.osm.nodes) points += length(k.p) <= MODEL_RADIUS && length(k.p) >= 1;
    for (auto& s : w.steps()) s.run();
    for (auto& b : w.buildings) outlines += b.traced, fronts += b.seen;
    for (auto& d : w.drawn) trees += d.kind == "tree";
    logf(
        "{\n  \"buildings\": %zu,\n  \"outlines\": %d,\n  \"fronts\": %d,\n  \"streets_km\": %.1f,\n  \"trees\": %d,\n"
        "  \"trees_drawn\": %d,\n  \"map_points\": %d,\n  \"heights\": %zu\n}\n",
        w.buildings.size(), outlines, fronts, w.stats.roadKm, w.stats.trees, trees, points, w.measured.size());
    return 0;
}

// What the search finds for each of some words, parted by commas: for tests, and to look through all the names of the model.
static int seekWords(const std::string& asked) {
    World& w = app.world;
    if (std::string e; !w.load(e)) {
        logf("%s\n", e.c_str());
        return 1;
    }
    for (auto& s : w.steps()) s.run();
    app.stories.load();
    int missed = 0;
    if (asked == "*")
        for (auto& e : app.search.every(w, app.stories))
            logf("%s | %s | %.0f,%.0f%s\n", e.name.c_str(), Search::word(e).c_str(), e.at.x, e.at.y,
                 e.kind == Search::STORY || e.story < 0 ? "" : (" | " + app.stories.all[size_t(e.story)].name[lang == Lang::Portuguese]).c_str());
    std::istringstream each(asked == "*" ? "" : asked);
    for (std::string a; std::getline(each, a, ',');) {
        const auto hits = app.search.find(w, app.stories, a, {}, 400);
        logf("%s: %zu\n", a.c_str(), hits.size());
        for (auto& h : hits)
            logf("  %s | %s, %s | %.0f,%.0f\n", h.what->name.c_str(), Search::word(*h.what).c_str(), Search::far(h.away).c_str(),
                 h.what->at.x, h.what->at.y);
        if (!hits.empty() && hits[0].what->kind != Search::STORY) {  // what one sees on arriving at the first
            vec2 at, to;
            float up;
            app.standpoint(*hits[0].what, at, to, up);
            const Camera c = app.onFootAt(at, to, up);
            const vec2 p = toMap(c.eye);
            logf("  arrives at %.2f,%.2f,%.2f,%.1f,%.1f,%.0f\n", p.x, p.y, c.eye.y - w.groundAt(p), c.yaw * 180 / PI,
                 c.pitch * 180 / PI, c.fov);
        }
        missed += hits.empty();
    }
    return missed ? 1 : 0;
}

static int check() {
    std::string e;
    if (!app.world.load(e)) {
        logf("%s\n", e.c_str());
        return 1;
    }
    auto& w = app.world;
    double worst = 0, worstPct = 0;
    int n = 0;
    for (auto& [id, k] : w.osm.nodes) {
        double d = length(k.p);
        if (d > MODEL_RADIUS || d < 1) continue;
        double g = geodesicMetres(w.proj.lat0, w.proj.lon0, k.lat, k.lon);
        worst = std::max(worst, std::fabs(g - d));
        worstPct = std::max(worstPct, std::fabs(g - d) / g * 100);
        n++;
    }
    logf(
        "Scale check over %d map points up to %.0f m from the library\n  largest error against the WGS84 geodesic: %.1f cm (%.4f %%)\n",
        n, MODEL_RADIUS, worst * 100, worstPct);
    struct P {
        const char* n;
        double la, lo;
    };
    P p[] = {{"Library", 41.64925280, -8.43605065},
             {"Town hall", 41.6485621, -8.4363736},
             {"New church", 41.6478752, -8.4360151},
             {"Fire station", 41.6517650, -8.4385957},
             {"Secondary school", 41.6462367, -8.4340699}};
    for (int i = 1; i < 5; i++) {
        vec2 a = w.proj.toMap(p[0].la, p[0].lo), b = w.proj.toMap(p[i].la, p[i].lo);
        logf("  Library to %-24s model %8.2f m   geodesic %8.2f m\n", p[i].n, double(length(b - a)),
             geodesicMetres(p[0].la, p[0].lo, p[i].la, p[i].lo));
    }
    // the finished ground against the heights that surveyors measured
    const auto steps = w.steps();
    steps[0].run();
    steps[1].run();
    std::vector<double> off;
    double sum = 0, squares = 0;
    for (auto& q : w.measured)
        if (w.in(q.p)) {
            const double d = double(w.ter.at(q.p) - q.h);
            sum += d, squares += d * d;
            off.push_back(std::fabs(d));
        }
    double rms = 0;
    if (!off.empty()) {
        std::sort(off.begin(), off.end());
        rms = std::sqrt(squares / double(off.size()));
        logf(
            "Height check over %zu points of the 1:1000 survey\n  mean difference %+.2f m, root mean square %.2f m, half within %.2f m, nine in ten within %.2f m, largest %.2f m\n",
            off.size(), sum / double(off.size()), rms, off[off.size() / 2], off[off.size() * 9 / 10], off.back());
    }
    // nobody gets into a house, neither on foot nor from the air, and neither do the people of the town
    for (size_t k = 2; k < steps.size(); k++) steps[k].run();
    w.solid.prepare({0, 0}, 2 * EDGE);
    Rng g(7);
    const vec2 lo(-EDGE, -EDGE), hi(EDGE, EDGE);
    auto within = [&](vec2 p, float z) {
        const Building* b = w.buildingAt(p, 0);
        return b && b->kind != BK::Ruin && z < std::max(w.solid.roof(p), b->base + 2);
    };
    double km[3] = {0, 0, 0};
    int inside_ = 0, walls = 0;
    for (int t = 0; t < 6000; t++) {
        const bool air = t % 3 == 2;
        vec2 p(g.range(lo.x, hi.x), g.range(lo.y, hi.y));
        if (!w.in(p, 4) || w.buildingAt(p, 1)) continue;
        if (!air) p = w.solid.nearest(p, App::ROOM, 4);
        if (!air && !w.solid.room(p, App::ROOM - .03f)) continue;
        float a = g.range(0, 2 * PI);
        vec3 eye = toWorld(p, w.footAt(p) + (air ? g.range(1, 14) : OnFoot::EYES));
        if (air && within(p, eye.y)) continue;
        OnFoot body;
        OnFoot::Wish wish;
        if (!air) body.stand(w, p);
        vec2 since = p;
        for (int k = 0; k < (air ? 400 : 1200); k++) {
            if (k % 40 == 0) a += g.range(-1.2f, 1.2f);
            const vec2 q = toMap(eye);
            if (air) eye = app.aloft(eye, eye + vec3(std::cos(a) * .5f, g.range(-.12f, .12f), -std::sin(a) * .5f));
            else {  // runs, walks and jumps about
                if (k % 90 == 0) {
                    wish.go = {g.range(-1, 1), g.range(-.3f, 1)};
                    wish.run = g.chance(.5f);
                    since = body.p;
                }
                wish.yaw = a;
                wish.jump = g.chance(.02f);
                body.step(w, wish, 1 / 60.f, nullptr);
                eye = toWorld(body.p, body.feet + OnFoot::EYES);
                if (k % 90 == 89 && length(body.p - since) < .3f) {  // is there a way out at all?
                    float far = 0;
                    for (int s = 0; s < 8; s++) {
                        OnFoot other = body;
                        OnFoot::Wish away;
                        away.go = {0, 1};
                        away.yaw = float(s) * PI / 4;
                        for (int z = 0; z < 90; z++) {
                            away.jump = z == 20;
                            other.step(w, away, 1 / 60.f, nullptr);
                            far = std::max(far, length(other.p - body.p));
                        }
                    }
                    if (far < .6f) {
                        if (walls++ < 5) logf("  stuck at %.1f east, %.1f north\n", double(body.p.x), double(body.p.y));
                        break;
                    }
                }
            }
            if (!w.in(toMap(eye), air ? 2.f : -1.f)) break;
            km[air] += double(length(toMap(eye) - q)) / 1000;
            if (within(toMap(eye), eye.y)) {
                if (inside_++ < 5)
                    logf("  inside a building at %.1f east, %.1f north, %.1f m up%s\n", double(eye.x), double(-eye.z),
                         double(eye.y - w.floorAt(toMap(eye))), air ? ", flying" : "");
                break;
            }
        }
    }
    // along the fronts of the houses, pressed against them at an angle: the eyes must not shake
    std::vector<float> shakes;
    for (auto& b : w.buildings) {
        if (b.kind == BK::Canopy || b.kind == BK::Ruin) continue;
        for (size_t i = 0; i < b.fp.size(); i++) {
            const vec2 p = b.fp[i], q = b.fp[(i + 1) % b.fp.size()], d = normalize(q - p), out = perpR(d);
            const float L = length(q - p);
            const vec2 at = p + d * 1.2f + out * .6f;
            if (L < 8 || !w.in(at, 4) || !w.solid.room(at, App::ROOM)) continue;
            OnFoot body;
            body.sway = false;
            body.stand(w, at);
            OnFoot::Wish wish;
            wish.go = {0, 1};
            const vec2 go = d * std::cos(.44f) - out * std::sin(.44f);
            wish.yaw = std::atan2(go.x, go.y);
            float least = 1e9f, most = -1e9f;
            for (int k = 0; k < 400 && dot(body.p - p, d) < L - 1; k++) {
                body.step(w, wish, 1 / 60.f, nullptr);
                if (k < 30) continue;
                const float o = dot(toMap(body.eyes()) - p, out);
                least = std::min(least, o);
                most = std::max(most, o);
            }
            if (most > least) shakes.push_back(most - least);
        }
    }
    std::sort(shakes.begin(), shakes.end());
    const float shake = shakes.empty() ? 1 : shakes[shakes.size() * 9 / 10];
    logf(
        "Gliding check\n  along %zu fronts of houses: nine in ten times the eyes stay within %.0f mm of a straight line\n",
        shakes.size(), double(shake) * 1000);
    if (!app.r.people.load(e)) {
        logf("%s\n", e.c_str());
        return 1;
    }
    Traffic cars;
    Walkers people;
    cars.build(w);
    people.build(w, app.r.people);
    std::map<float, vec2> last;
    int wet = 0;
    for (vec2 at : {vec2(0, -30), vec2(40, 230), vec2(-60, -170), vec2(925, 185)}) {  // the last beside large pools
        const float up = at.x > 500 ? 35.f : 1.7f;
        Walkers::Scene s{toWorld(at, w.floorAt(at) + up), up, 11, 0, .05f, 6, 1, nullptr, false};
        for (int k = 0; k < (up > 2 ? 2400 : 900); k++, s.time += s.dt) {
            cars.step(w, s.eye, s.height, s.hours, s.dt, false, people.crossing);
            people.step(w, s, cars.bodies);
            for (auto& f : people.shown)
                for (auto& o : f) {
                    const vec2 p = toMap(o.p);
                    auto i = last.find(o.seed);
                    if (i != last.end() && length(i->second - p) < 1) km[2] += double(length(i->second - p)) / 1000;
                    last[o.seed] = p;
                    if (within(p, o.p.y + 1) && inside_++ < 5)
                        logf("  somebody walks into a building at %.1f east, %.1f north\n", double(p.x), double(p.y));
                    for (auto& a : w.areas)
                        if (World::still(a) && inside(a.p.outer, p) && wet++ < 5)
                            logf("  somebody walks on water at %.1f east, %.1f north\n", double(p.x), double(p.y));
                }
        }
    }
    logf(
        "Collision check\n  %.1f km on foot, %.1f km in the air and %.1f km walked by the people of the town: %d times inside a building, %d times stuck in something\n",
        km[0], km[1], km[2], inside_, walls);
    // nobody stands on water, neither on that of pools and ponds nor on that of basins; a river one wades through
    int waters = 0, open = 0;
    auto water = [&](const std::vector<vec2>& at, const Ring* edge) {
        bool dry = false;
        vec2 where = at.empty() ? vec2(0, 0) : at[0];
        for (vec2 p : at)
            if (w.solid.room(p, .24f)) dry = true, where = p;
        for (size_t k = 0; edge && k < edge->size() && !dry; k++) {  // somebody runs towards it, and jumps
            const vec2 a = (*edge)[k], b = (*edge)[(k + 1) % edge->size()], u = normalize(b - a);
            const vec2 in = inside(*edge, (a + b) / 2 + perpL(u) * .05f) ? perpL(u) : perpR(u),
                       from = (a + b) / 2 - in * 2;
            if (!w.solid.room(from, App::ROOM)) continue;
            OnFoot body;
            body.stand(w, from);
            OnFoot::Wish wish;
            wish.go = {0, 1};
            wish.run = true;
            wish.yaw = std::atan2(in.x, in.y);
            for (int z = 0; z < 90 && !dry; z++) {
                wish.jump = z % 12 == 0;
                body.step(w, wish, 1 / 60.f, nullptr);
                dry = inside(*edge, body.p);
            }
            where = body.p;
        }
        waters++;
        if (dry && open++ < 5)
            logf("  one can walk on water at %.1f east, %.1f north\n", double(where.x), double(where.y));
    };
    for (auto& a : w.areas) {
        if (!World::still(a) || !w.in(a.c, 20)) continue;
        std::vector<vec2> at;
        vec2 a0, a1;
        bounds(a.p.outer, a0, a1);
        for (float y = a0.y; y < a1.y; y += .7f)
            for (float x = a0.x; x < a1.x; x += .7f)
                if (const vec2 p(x, y); inside(a.p.outer, p) && distToRing(a.p.outer, p) > .5f) at.push_back(p);
        water(at, &a.p.outer);
    }
    for (auto& m : w.kept)
        for (size_t t = 0; t + 2 < m.i.size(); t += 3) {
            const Vertex &a = m.v[m.i[t]], &b = m.v[m.i[t + 1]], &c = m.v[m.i[t + 2]];
            const vec2 p = toMap((a.p + b.p + c.p) / 3);
            if (a.mat != M_WATER || length(cross(b.p - a.p, c.p - a.p)) < .1f || a.p.y > w.footAt(p) + 1.5f) continue;
            water({p}, nullptr);
        }
    logf("Water check\n  %d pieces of still water: one can walk on %d of them, and %d times somebody did\n", waters,
         open, wet);
    int parked = 0, close = 0, steep = 0;  // cars that stand in one another or in a house; on a bank where no street is
    float wheel = 0;                       // how far a wheel is from the ground it should stand on
    std::vector<Berth> berths;
    for (int t = 0; t < CAR_TYPES; t++)
        for (auto& c : w.chunks)
            for (uint32_t i = c.inst[size_t(I_CARS + t)].first, k = 0; k < c.inst[size_t(I_CARS + t)].count; k++) {
                const Inst& o = w.inst[i + k];
                const Berth s = berthOf(CarType(t), toMap(o.p), o.yaw);
                bool clear = true;
                for (auto& q : berths) clear &= !s.meets(q, 0);
                for (auto& b : w.buildings)
                    clear &= b.kind == BK::Canopy || b.kind == BK::Frame ||
                             b.notes.count("over") ||  // a storey up in the air
                             length(b.c - s.c) > b.rad + 9 || !s.stands(b.fp);
                if (!clear && close < 12)
                    logf("  a car has no room at %.1f east, %.1f north\n", double(s.c.x), double(s.c.y));
                berths.push_back(s);
                parked++, close += !clear;
                if (const float lean = std::asin(std::min(1.f, std::sqrt(o.a * o.a + o.b * o.b))) * 180 / PI;
                    lean > 9 && steep++ < 30)
                    logf("  a car stands askew, %.0f degrees, at %.1f east, %.1f north\n", double(lean), double(s.c.x),
                         double(s.c.y));
                const CarFacts& f = carFacts(CarType(t));
                const vec2 v = perpL(s.u);
                const float up = std::sqrt(std::max(.1f, 1 - o.a * o.a - o.b * o.b));
                for (float x : {f.front, f.rear})
                    for (float y : {.12f - s.w, s.w - .12f}) {
                        const vec2 d = s.u * x + v * y;
                        wheel = std::max(wheel, std::fabs(w.paveAt(s.c + d) - o.p.y + (o.a * d.x - o.b * d.y) / up));
                    }
            }
    logf(
        "Parked cars\n  %d, of which %d stand in another one or in a house and %d on a bank; every wheel is within %.0f cm of the "
        "ground\n",
        parked, close, steep, wheel * 100);
    int things = 0, inLane = 0, inHouse = 0;  // trees, lamps, benches and signs: in the way of cars, or in a wall
    for (int k = 0; k < I_COUNT; k++) {
        if (k == I_SHRUB || k == I_TOWER || k == I_MAST || k == I_TOMB || k == I_HEDGE || isCar(IT(k))) continue;
        for (auto& c : w.chunks)
            for (uint32_t i = c.inst[size_t(k)].first, e = i + c.inst[size_t(k)].count; i < e; i++) {
                const vec2 p = toMap(w.inst[i].p);
                const Building* b = w.buildingAt(p, -.2f);
                const bool street = w.lanes.at(p), wall = b && b->kind != BK::Canopy && b->kind != BK::Frame &&
                                                          !b->notes.count("over") && !b->notes.count("arcade") &&
                                                          !openBelow(*b) && w.inst[i].p.y < b->base + 2;
                if ((street && inLane < 40) || (wall && inHouse < 40))
                    logf("  %s %d stands in a %s at %.1f east, %.1f north\n", k < I_TREES ? "tree" : "object", k,
                         street ? "street" : "house", double(p.x), double(p.y));
                things++, inLane += street, inHouse += wall;
            }
    }
    logf("Trees, lamps, benches and signs\n  %d, of which %d stand in a street and %d in a house\n", things, inLane,
         inHouse);
    const auto peaks = w.highPoints(1.2f);
    logf("Ground\n  %d points up to 900 m from the library stand out by more than 1.2 m\n", int(peaks.size()));
    for (size_t i = 0; i < std::min<size_t>(peaks.size(), 20); i++)
        logf("  at %.1f east, %.1f north\n", double(peaks[i].first.x), double(peaks[i].first.y));
    float across = 0, streets = 0;  // metres of street that run through houses, and of all streets
    for (const Road& r : w.roads) {
        if (r.bridge || r.closed) continue;
        const size_t n = r.v.size();
        float in = 0;
        vec2 where;
        for (size_t i = 0; i + 1 < n; i++) {
            const vec2 a = w.rv[size_t(r.v[i])].p, b = w.rv[size_t(r.v[i + 1])].p;
            const float L = length(b - a);
            streets += L;
            for (float s = .5f; s < L; s += 1) {
                const vec2 p = mix(a, b, s / L);
                const Building* h = w.in(p, 4) ? w.buildingAt(p, -.3f) : nullptr;
                if (!h || h->kind == BK::Canopy || h->kind == BK::Frame || h->notes.count("over") ||
                    h->notes.count("arcade") || openBelow(*h))
                    continue;
                if (in == 0) where = p;
                in++;
            }
        }
        if (in >= 2)
            logf("  %.0f m of %s run through a house, first at %.1f east, %.1f north\n", double(in),
                 r.name.empty() ? "a lane" : r.name.c_str(), double(where.x), double(where.y));
        across += in;
    }
    logf("Streets\n  %.1f km, of which %.0f m run through a house\n", double(streets / 1000), double(across));
    Traffic roads;
    roads.build(w);
    int seen = 0, touch = 0, knots = 0;
    for (vec2 eye : {vec2(0, 0), vec2(-150, 330), vec2(-150, -230)}) {
        Traffic t = roads;
        std::map<float, float> waits;     // seconds that each has stood
        for (int k = 0; k < 1800; k++) {  // a minute each
            t.step(w, toWorld(eye, 90), 5, 11, .0334f, k == 0, {});
            for (auto& o : t.bodies) {
                float& s = waits[o.who];
                if (const float was = s; (s = o.v < .3f ? s + .0334f : 0) > 40 && was <= 40) knots++;
            }
            if (k % 15) continue;
            std::vector<Berth> now;
            for (auto& o : t.bodies) now.push_back({o.p, o.d, o.half, o.wide});
            for (auto& o : now) {
                bool in = false;
                for (auto& q : now) in |= &q != &o && length(q.c - o.c) < q.l + o.l + 3 && o.meets(q, -.03f);
                for (auto& q : berths) in |= length(q.c - o.c) < q.l + o.l + 3 && o.meets(q, -.03f);
                seen++, touch += in;
            }
        }
    }
    const float often = 100.f * float(touch) / float(std::max(seen, 1));
    logf("Driving cars\n  looked at %d times: %.2f %% of them touch another car; %d cannot drive on\n", seen, often,
         knots);
    // somebody who drives anyhow, over kerbs and against walls
    double driven = 0;
    int into = 0, stuck = 0;
    for (int t = 0; t < 60; t++) {
        const float a = g.range(0, 2 * PI), far = EDGE * .95f * std::sqrt(g.f());
        Driving c;
        if (!c.start(w, {far * std::cos(a), far * std::sin(a)}, g.range(-PI, PI), nullptr)) continue;
        const CarFacts& f = carFacts(c.type);
        Driving::Wish k;
        vec2 seen = c.p;
        for (int i = 0; i < 60 * 45; i++) {
            if (i % 50 == 0) {
                k.gas = g.chance(.72f) ? g.range(.3f, 1) : g.range(-1, 0);
                k.wheel = g.chance(.4f) ? 0 : g.range(-1, 1);
                k.hand = g.chance(.05f);
                k.hurry = g.chance(.3f);
            }
            const vec2 was = c.p;
            c.step(w, k, 1 / 60.f, nullptr);
            driven += double(length(c.p - was)) / 1000;
            for (float x : {-.48f, 0.f, .48f})
                for (float y : {-.45f, .45f})
                    if (const vec2 q = c.p + c.d * (x * f.length) + perpR(c.d) * (y * f.width);
                        within(q, c.z + 1) && into++ < 5)
                        logf("  drives into a building at %.1f east, %.1f north\n", double(q.x), double(q.y));
            if (i % 480 != 479) continue;
            float out = length(c.p - seen);  // else it tries every way out
            for (int z = 0; z < 6 && out < 1.2f; z++) {
                Driving other = c;
                Driving::Wish away;
                for (int q = 0; q < 240; q++) {
                    away.gas = (z & 1) == (q < 120) ? 1.f : -1.f;
                    away.wheel = (float(z / 2) - 1) * (q < 120 ? 1.f : -1.f);
                    other.step(w, away, 1 / 60.f, nullptr);
                    out = std::max(out, length(other.p - c.p));
                }
            }
            if (out < 1) {
                if (stuck++ < 5) logf("  the car is stuck at %.1f east, %.1f north\n", double(c.p.x), double(c.p.y));
                break;
            }
            seen = c.p;
        }
    }
    logf("The visitor's car\n  %.1f km driven anyhow: %d times inside a building, %d times stuck in something\n",
         driven, into, stuck);
    return worst < .25 && rms < .75 && !inside_ && !open && !wet && walls < 5 && shake < .02f && !close &&
                   wheel < .1f && often < .3f && !knots && !into && stuck < 3
               ? 0
               : 2;
}

static void onKey(GLFWwindow*, int k, int, int a, int m) {
    const bool again = k == GLFW_KEY_T || k == GLFW_KEY_Y || (app.looking() && (k == GLFW_KEY_BACKSPACE || k == GLFW_KEY_DOWN || k == GLFW_KEY_UP));
    if (a == GLFW_PRESS || (a == GLFW_REPEAT && again)) app.key(k, m);
}
static bool pointing = false;  // the mouse has the shape of a hand
static void onButton(GLFWwindow* w, int b, int a, int) {
    if (b > 1) return;
    double x, y;
    glfwGetCursorPos(w, &x, &y);
    if (app.start.choosing) {
        const auto on = app.start.under(app.mouse);
        if (a != GLFW_RELEASE || b != GLFW_MOUSE_BUTTON_LEFT) return;
        if (on == StartScreen::TO_PORTUGUESE) app.speak(Lang::Portuguese);
        else if (on == StartScreen::TO_ENGLISH) app.speak(Lang::English);
        else if (on != StartScreen::NOTHING) app.enter(), glfwSetCursor(w, nullptr), pointing = false;
        return;
    }
    if (app.touch) return;  // the page tells where a finger tapped
    if (app.held) {
        if (b == GLFW_MOUSE_BUTTON_RIGHT) app.near = a == GLFW_PRESS;
        else if (a == GLFW_PRESS) app.click(app.mouse);
        return;
    }
    if (a == GLFW_PRESS) {
        app.drag = true;
        app.lifting = b == GLFW_MOUSE_BUTTON_LEFT ? app.onLift(app.mouse) : 0;
        app.onCard = app.lifting || app.onNow(app.mouse) ||
                     (app.uiOn && (app.stories.covers(app.mouse) || app.tools.covers(app.mouse)));
        app.sliding =
            b == GLFW_MOUSE_BUTTON_LEFT && app.uiOn && !app.stories.covers(app.mouse) && app.tools.grab(app.mouse);
        if (app.sliding) app.slide(app.tools.hourAt(app.mouse));
        app.mx = x;
        app.my = y;
        app.still = 0;
    } else {
        if (app.lifting) app.drag = false;
        if (app.drag && app.still < 5) {
            int ww, wh;
            windowSize(w, ww, wh);
            const vec2 at(float(x * app.fbW / std::max(1, ww)), float(y * app.fbH / std::max(1, wh)));
            // a click into the town takes the mouse again
            if (b == GLFW_MOUSE_BUTTON_LEFT && !app.measure && !app.stories.reading() && !app.onNow(at) &&
                !(app.uiOn && (app.stories.covers(at) || app.tools.covers(at))))
                app.hold(true);
            else app.click(at);
        }
        app.drag = app.sliding = false;
        app.lifting = 0;
    }
}
static void onMove(GLFWwindow* w, double x, double y) {
    if (app.held) {
#ifndef __EMSCRIPTEN__
        app.turn(float(x - app.mx), float(y - app.my), glfwRawMouseMotionSupported());
        app.mx = x;
        app.my = y;
#endif
        return;  // in a browser the page tells how far the mouse moved
    }
    int ww, wh;
    windowSize(w, ww, wh);
    app.mouse = {float(x * app.fbW / std::max(1, ww)), float(y * app.fbH / std::max(1, wh))};
#ifdef __EMSCRIPTEN__
    const bool on = !app.drag && (app.onNow(app.mouse) || (app.uiOn && app.stories.links(app.mouse)));
    if (pointing != on) pageCursor(pointing = on);
#else
    static GLFWcursor* const hand = glfwCreateStandardCursor(GLFW_HAND_CURSOR);
    app.start.point(app.mouse);
    const bool on = app.start.choosing
                        ? app.start.under(app.mouse) != StartScreen::NOTHING
                        : (!app.drag && (app.onNow(app.mouse) || app.onLift(app.mouse) ||
                                         (app.uiOn && (app.stories.links(app.mouse) || app.tools.links(app.mouse)))));
    if (pointing != on) glfwSetCursor(w, (pointing = on) ? hand : nullptr);
#endif
    if (app.sliding) app.slide(app.tools.hourAt(app.mouse));
    if (app.drag && app.ready && !app.onCard) {
        app.look(float(x - app.mx), float(y - app.my));
        app.still += float(std::fabs(x - app.mx) + std::fabs(y - app.my));
    }
    app.mx = x;
    app.my = y;
}
static void onWheel(GLFWwindow*, double, double y) {
    if (!app.ready || (app.uiOn && app.stories.wheel(app.mouse, y))) return;
    if (app.rides()) {
        app.chase.reach = clampv(app.chase.reach * std::pow(.92f, float(clampv(y, -3., 3.))), .75f, 2.4f);
        return;
    }
    if (app.near && !app.walks()) {
        app.close = clampv(app.close - float(y) * 2.5f, 9.f, 45.f);
        return;
    }
    if (app.walks()) {
        if (app.near) app.close = clampv(app.close - float(y) * 2.5f, 9.f, 45.f);
        else if (!app.held) app.lens = clampv(app.lens - float(y) * 3, 22.f, 80.f);
        return;
    }
    app.fly = false;
    vec2 m = toMap(app.cam.eye);
    float g = app.world.land(m);
    float s = clampv((app.cam.eye.y - g) * .14f, 1.5f, 160.f) * float(clampv(y, -3., 3.));
    vec3 e = app.cam.eye + app.cam.dir() * s;
    vec2 q = toMap(e);
    if (length(q) < FAR_OUT && e.y > app.world.dry(q) + 1.5f && e.y < FAR_OUT) app.cam.eye = app.aloft(app.cam.eye, e);
}

static void onChar(GLFWwindow*, unsigned c) {
    if (app.looking()) return app.type(c);
    if (app.ready && (c == '+' || c == '-')) app.faster(c == '+' ? 1.15f : 1 / 1.15f);
}

#ifdef __EMSCRIPTEN__
extern "C" {  // called by the page around the canvas
EMSCRIPTEN_KEEPALIVE void vv_go(int k) { app.go(k); }
EMSCRIPTEN_KEEPALIVE void vv_key(int k, int shift) { app.key(k, shift ? GLFW_MOD_SHIFT : 0); }
// The search of the page: it hands over what somebody types, one letter after the other, 0 before the first one. Then it asks what
// there is of that name, and gets it through Module.found(). The last call takes one there.
static std::string typed;
EMSCRIPTEN_KEEPALIVE void vv_type(int c) {
    if (!c) typed.clear();
    else if (c < 0x80) typed += char(c);
    else if (c < 0x800) typed += char(0xC0 | c >> 6), typed += char(0x80 | (c & 63));
}
EMSCRIPTEN_KEEPALIVE void vv_find() {
    if (!app.ready) return;
    app.ask(typed);
    for (auto& h : app.hits) pageFound(int(h.what->kind), h.what->name.c_str(), app.about(h).c_str(), h.from, h.to);
}
EMSCRIPTEN_KEEPALIVE void vv_choose(int k) { app.choose(k); }
EMSCRIPTEN_KEEPALIVE void vv_asks(int on) { app.pageAsks = on; }
// A photo of the inside: the page asks for room, writes the file there and hands it over.
static std::vector<uint8_t> parcel;
EMSCRIPTEN_KEEPALIVE uint8_t* vv_room(int n) {
    parcel.resize(size_t(std::max(1, n)));
    return parcel.data();
}
EMSCRIPTEN_KEEPALIVE void vv_photo(int story, int photo) {
    app.stories.picture(story, photo, parcel.data(), parcel.size());
    std::vector<uint8_t>().swap(parcel);
}
EMSCRIPTEN_KEEPALIVE void vv_hours(float h) { app.slide(h); }
EMSCRIPTEN_KEEPALIVE void vv_now() { app.present(); }
EMSCRIPTEN_KEEPALIVE float vv_getHours() { return app.env.hours; }
EMSCRIPTEN_KEEPALIVE void vv_axis(int i, float v) {
    if (i >= 0 && i < 3) app.axes[i] = v;
}
EMSCRIPTEN_KEEPALIVE void vv_look(float x, float y) {
    if (app.ready) app.look(x, y);
}
EMSCRIPTEN_KEEPALIVE void vv_held(int on) {
    if (app.held != bool(on)) app.gotMouse(on);
}
EMSCRIPTEN_KEEPALIVE void vv_turn(float x, float y, int raw) {
    if (app.ready && app.held) app.turn(x, y, raw);
}
EMSCRIPTEN_KEEPALIVE void vv_jump() {  // the upper button for the other thumb
    app.leap = app.walks();
    if (app.rides()) app.key(GLFW_KEY_C, 0);
}
EMSCRIPTEN_KEEPALIVE void vv_first(int letter) {
    app.first += char(letter);
}  // the place where one begins, letter by letter
EMSCRIPTEN_KEEPALIVE void vv_way(int k) { app.take(Way(clampv(k, 0, 2))); }
// The story beside which one stands, from 1, and 256 more when it has been read; 0 for none.
EMSCRIPTEN_KEEPALIVE int vv_near() {
    if (!app.ready || app.stories.reading() || !app.nearTheGround()) return 0;
    const int k = app.stories.beside();
    return k < 0 ? 0 : (k + 1) | (app.stories.all[size_t(k)].read ? 256 : 0);
}
EMSCRIPTEN_KEEPALIVE void vv_read(int k) {
    if (app.ready && k > 0 && k <= int(app.stories.all.size())) app.stories.open(k - 1);
}
// Where one is: east, north, height above the ground, the way one looks along and up, how one goes about. And back
// there, for a page that has to begin again; before the start.
EMSCRIPTEN_KEEPALIVE float vv_where(int k) {
    const vec2 p = app.rides() ? app.car.p : toMap(app.cam.eye);
    return k == 0   ? p.x
           : k == 1 ? p.y
           : k == 2 ? app.cam.eye.y - app.world.land(p)
           : k == 3 ? app.cam.yaw
           : k == 4 ? app.cam.pitch
                    : float(int(app.going()));
}
EMSCRIPTEN_KEEPALIVE void vv_back(float x, float y, float high, float yaw, float pitch, int way) {
    app.back = {true, {x, y}, high, yaw, pitch, Way(clampv(way, 0, 2))};
}
EMSCRIPTEN_KEEPALIVE int vv_drawn() { return app.drawn; }  // pictures so far: the page sees whether they go on
EMSCRIPTEN_KEEPALIVE void vv_settings(float mouse, int still, int fps) {
    app.mouseSpeed = clampv(mouse, .15f, 8.f);
    app.foot.sway = !still;
    app.pace.limit = clampv(fps, 0, Pace::MOST);
}
EMSCRIPTEN_KEEPALIVE void vv_fps(int limit) {
    if (app.ready) app.limitTo(limit);
}
EMSCRIPTEN_KEEPALIVE int vv_limit() { return app.pace.limit; }
EMSCRIPTEN_KEEPALIVE void vv_wanted(int level) { app.wanted = clampv(level, -1, 2); }  // before the start
EMSCRIPTEN_KEEPALIVE void vv_level(int level) {
    if (app.ready) app.levelTo(level);
}
EMSCRIPTEN_KEEPALIVE int vv_graphics() { return app.wanted; }
EMSCRIPTEN_KEEPALIVE void vv_loud() { app.loud = true; }         // before the start
EMSCRIPTEN_KEEPALIVE int vv_quality() { return app.r.q.level; }  // the one that is drawn
EMSCRIPTEN_KEEPALIVE float vv_night() { return app.r.dark(); }
EMSCRIPTEN_KEEPALIVE int vv_choice(int k) {  // the limits one can choose from, 0 for none; -1 after the last one
    const std::vector<int> all = app.pace.choices();
    return k >= 0 && k < int(all.size()) ? all[size_t(k)] : -1;
}
EMSCRIPTEN_KEEPALIVE void vv_dolly(float s) { onWheel(nullptr, 0, s); }
EMSCRIPTEN_KEEPALIVE void vv_tap(float x, float y) {
    if (app.ready) app.click({x, y});
}
// The share of the window's dots across that the town is drawn with: fewer on small screens with many dots. `most` is
// for phones whose graphics have time to spare.
EMSCRIPTEN_KEEPALIVE void vv_sharp(float share, float most) {
    app.base = clampv(share, .3f, 1.f);
    app.dots.most = std::max(1.f, clampv(most, .3f, 1.f) / app.base);
}
EMSCRIPTEN_KEEPALIVE void vv_wish(
    int k) {  // on phones: 0 the best of both, 1 rather sharp, 2 rather many pictures a second
    k = clampv(k, 0, 2);
    app.dots.want(Dots::Wish(k));
    app.weighAt = 0;
    if (!app.ready) return;
    static const char* const WORDS[3][2] = {
        {"As sharp as this phone can manage smoothly", "Tão nítida quanto o telemóvel consegue"},
        {"Always sharp, uses more battery", "Sempre nítida, gasta mais bateria"},
        {"More pictures a second, less battery", "Mais imagens por segundo, menos bateria"}};
    app.say(tr(WORDS[k][0], WORDS[k][1]));
}
EMSCRIPTEN_KEEPALIVE void vv_touch(int on) { app.touch = on; }
EMSCRIPTEN_KEEPALIVE void vv_shown() { app.shown = true; }
EMSCRIPTEN_KEEPALIVE void vv_bar(float high, float left, float right) {
    app.barHigh = high, app.barLeft = left, app.barRight = right;
}  // it can have two rows
EMSCRIPTEN_KEEPALIVE void vv_language(int portuguese) {  // the page asked for it, and keeps it
    lang = portuguese ? Lang::Portuguese : Lang::English;
    app.enter();
}
// How full the memory of the page is, in kilobytes: 0 what is in use, 1 as far as it was ever used. For the diary of
// the page and for tests; a phone that has to enlarge it holds the old and the new for a moment.
EMSCRIPTEN_KEEPALIVE int vv_memory(int k) {
    return int((k ? size_t(sbrk(0)) : size_t(unsigned(mallinfo().uordblks))) >> 10);
}
EMSCRIPTEN_KEEPALIVE int vv_state() {
    return app.failed() ? -1
           : app.ready && !app.r.warming()
               ? 1 | (app.env.source ? 4 : 0) | (app.measure ? 8 : 0) | (app.labelMode << 4) |
                     (app.stories.reading() ? 64 : 0) | (int(app.going()) << 7) | (app.today.live ? 512 : 0) |
                     (app.sound.on() ? 1024 : 0)
               : 0;
}
}
EM_JS(int, pageHidden, (), { return document.hidden; });
static void tick() {
    if (app.ready && !app.pace.wants(pageTime())) return;
    app.frame();
    static int how = EM_TIMING_RAF;
    int now = EM_TIMING_RAF;
    if (app.ready) app.keepPace(clockTime());
    else if (app.next == App::Next::Later) now = EM_TIMING_SETTIMEOUT;
    else if (app.next == App::Next::Now || pageHidden()) now = EM_TIMING_SETIMMEDIATE;
    if (now != how) emscripten_set_main_loop_timing(now, now == EM_TIMING_SETTIMEOUT ? 5 : 1);
    how = now;
}
#endif

#ifdef __EMSCRIPTEN__
static int run(int argc, char** argv);
extern "C" {
// The page decides when to begin and how large the picture is, in device pixels.
EMSCRIPTEN_KEEPALIVE void vv_start(int level, int w, int h, float scale) {
    app.r.q = Quality::of(level);
    if (level < -1) app.env.traffic = false;
    pageW = w;
    pageH = h;
    app.page = scale;
    if (run(0, nullptr)) app.cardFailed = true;  // so that the page says so instead of waiting
}
EMSCRIPTEN_KEEPALIVE void vv_resize(int w, int h, float scale) {
    app.page = scale;
    pageW = w;
    pageH = h;
    emscripten_set_canvas_element_size("#canvas", w, h);
}
}
static int run(int argc, char** argv) {
#else
int main(int argc, char** argv) {
#endif
    std::string shot, view, camArg, gapsTo;
    int W = 1440, H = 860, fps = -1;
    bool doCheck = false, doFacts = false, dated = false, noUi = false, full = false, sized = false, picked = false,
         spoken = false, mouse = false;
#ifndef __EMSCRIPTEN__
    lang = systemLang();
#endif
    useConsole();
    std::vector<std::string> batch;
    std::string route, reel, finding;
    int every = 1, views = 0;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        auto next = [&] { return i + 1 < argc ? std::string(argv[++i]) : std::string(); };
        if (a == "--check") doCheck = true;
        else if (a == "--facts") doFacts = true;
        else if (a == "--find") finding = next();
#ifndef __EMSCRIPTEN__
        else if (a == "--gaps") app.world.seeking = true, gapsTo = next();
#endif
        else if (a == "--shot") shot = next();
        else if (a == "--view") view = next();
        else if (a == "--story") view = "s" + next();
        else if (a == "--place") app.first = next();
        else if (a == "--cam") camArg = next();
        else if (a == "--size") sized = std::sscanf(next().c_str(), "%dx%d", &W, &H) == 2;
        else if (a == "--time") {
            int h = 12, m = 0;
            std::sscanf(next().c_str(), "%d:%d", &h, &m);
            app.env.hours = h + m / 60.f;
            dated = true;
        } else if (a == "--date") std::sscanf(next().c_str(), "%d-%d", &app.env.month, &app.env.day), dated = true;
        else if (a == "--source") app.env.source = true;
        else if (a == "--draw-all") app.r.hidden.on = false;  // also what houses hide, to compare
        else if (a == "--check-hidden") views = std::max(1, std::atoi(next().c_str()));
        else if (a == "--no-ui") noUi = true, app.env.streetNames = false;
        else if (a == "--fullscreen") full = true;
        else if (a == "--mouse") app.mouseSpeed = clampv(float(std::atof(next().c_str())), .15f, 8.f), mouse = true;
        else if (a == "--fps") fps = clampv(std::atoi(next().c_str()), 0, Pace::MOST);
        else if (a == "--quality") app.r.q = Quality::of(std::atoi(next().c_str())), picked = true;
        else if (a == "--lang") spoken = readLang(next(), lang);
        else if (a == "--batch") batch.push_back(next());
        else if (a == "--samples") app.samples = clampv(std::atoi(next().c_str()), 1, 1024);
        else if (a == "--live") app.live = float(std::atof(next().c_str()));
        else if (a == "--film") route = next(), reel = next();
        else if (a == "--every") every = std::max(1, std::atoi(next().c_str()));
        else if (a == "--version") {
            logf("%s\n", VERSION);
            return 0;
        } else if (a == "--licences") {
            for (const std::string name : {"LICENSE", "LICENSE-DATA.md"}) {
                const std::string p = findData(name);
                logf("%s\n\n", readFile(p.empty() ? findData("../" + name) : p).c_str());
            }
            return 0;
        } else {
            logf(
                "Vila Verde 3D, the town at real size\n  (no arguments)        open the model\n  --check               compare distances and heights with geodesy and survey\n  --check-hidden N      draw N places with and without what houses hide and compare\n  --facts               the numbers of the model: buildings, fronts, streets, trees\n  --find WORDS          what the search finds for some words, parted by commas; * for all its names\n  --shot FILE.png       render one picture and quit, with:\n      --view N          a numbered place, 0 to 9\n      --story N         a story of a place, 1 and up; 0 for the list of all\n      --cam E,N,H,YAW,PITCH[,FOV]   metres east and north of the library, metres above ground, degrees\n      --cam car:E,N,YAW[,SECONDS[,1]]   behind a car in the street there, after so many seconds of gas; 1: inside\n      --size 1920x1080  --time 18:30  --date 6-13  --source  --no-ui\n  --quality 0|1|2       0 for modest hardware, 2 for fast graphics cards; chosen by the card if left out\n  --lang en|pt          language of the screen, without asking\n  --place NAME          begin at the place of a story, such as biblioteca or santuario-do-alivio\n  --samples N           frames averaged into a saved picture (24)\n  --live SECONDS        let the town move for so long before the picture is taken, instead of averaging\n  --film ROUTE.txt OUT  film a walk: raw RGB pictures one after another, 30 a second or as many as --fps says\n      --every N         draw only every Nth of them\n  --fullscreen          fill the screen, like F11\n  --fps 144             the most pictures a second, 60 if left out, 0 for no limit\n  --mouse 1.5           speed of the mouse on foot, 1 if left out\n  --licences            whose work is in here, and under which licences\n  --version\n");
            return a == "--help" || a == "-h" ? 0 : 1;
        }
    }
    if (doCheck) return check();
    if (!gapsTo.empty()) return seekGaps(gapsTo);
    if (doFacts) return facts();
    if (!finding.empty()) return seekWords(finding);
    glfwSetErrorCallback([](int, const char* m) { std::fprintf(stderr, "window system: %s\n", m); });
    if (!glfwInit()) {
        complain(tr("Could not start the window system.", "Não foi possível abrir uma janela."));
        return 1;
    }
#ifdef __EMSCRIPTEN__
    glfwWindowHint(GLFW_CLIENT_API, GLFW_OPENGL_ES_API);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
    glfwWindowHint(GLFW_DEPTH_BITS, 0);  // everything is drawn into pictures of its own first
    glfwWindowHint(GLFW_STENCIL_BITS, 0);
#else
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, 1);
#endif
    glfwWindowHint(GLFW_DEPTH_BITS, 24);
#ifdef __EMSCRIPTEN__
    W = pageW;
    H = pageH;
#endif
    bool offscreen = !shot.empty() || !batch.empty() || !route.empty() || views;
    if (offscreen) glfwWindowHint(GLFW_VISIBLE, 0);
    GLFWmonitor* mon = full ? glfwGetPrimaryMonitor() : nullptr;
    if (mon) {
        auto* m = glfwGetVideoMode(mon);
        W = m->width;
        H = m->height;
    }
#ifndef __EMSCRIPTEN__
    int deskX = 0, deskY = 0, deskW = 0, deskH = 0;
    if (!mon && !offscreen && glfwGetPrimaryMonitor())
        glfwGetMonitorWorkarea(glfwGetPrimaryMonitor(), &deskX, &deskY, &deskW, &deskH);
    if (deskW > 0 && deskH > 0 && !sized) {  // most of the screen, whatever its size
        W = std::max(640, deskW * 8 / 10);
        H = std::max(400, deskH * 84 / 100);
    }
#endif
    app.win = glfwCreateWindow(offscreen ? 64 : W, offscreen ? 64 : H, "Vila Verde 3D", mon, nullptr);
    if (!app.win) {
        complain(tr(
            "This program needs a graphics card with OpenGL 3.3 or newer. Updating its driver may help.",
            "Este programa precisa de uma placa gráfica com OpenGL 3.3 ou mais recente. Atualizar o controlador da placa pode ajudar."));
        return 1;
    }
    glfwMakeContextCurrent(app.win);
#ifdef _WIN32
    if (deskW > 0) glfwSetWindowPos(app.win, deskX + std::max(0, deskW - W) / 2, deskY + std::max(60, deskH - H) / 2);
#endif
#ifndef __EMSCRIPTEN__
    if (!gladLoadGL((GLADloadfunc)glfwGetProcAddress)) {
        complain(tr("Could not load OpenGL. Updating the driver of the graphics card may help.",
                    "Não foi possível usar o OpenGL. Atualizar o controlador da placa gráfica pode ajudar."));
        return 1;
    }
    const std::string card = (const char*)glGetString(GL_RENDERER);
    logf("OpenGL %s, %s\n", (const char*)glGetString(GL_VERSION), card.c_str());
    if (!picked && !offscreen) {
        app.wanted = clampv(int(kept("level", -1)), -1, 2);
        app.r.q = Quality::of(app.wanted >= 0 ? app.wanted : int(kept("fits", Quality::suits(card))));
    } else app.wanted = app.r.q.level;
#endif
    std::string err;
    if (!app.r.init(err)) {
        complain(err);
        return 1;
    }
    glfwSetKeyCallback(app.win, onKey);
    glfwSetMouseButtonCallback(app.win, onButton);
    glfwSetCursorPosCallback(app.win, onMove);
    glfwSetScrollCallback(app.win, onWheel);
    glfwSetCharCallback(app.win, onChar);
#ifdef __EMSCRIPTEN__
    app.today.arrive(app.env);
    emscripten_set_main_loop(tick, 0, 1);
#else
    if (offscreen) {
        if (!app.loadAll()) {
            logf("%s\n", (app.badMap ? app.mapError : app.cardError).c_str());
            return 1;
        }
        auto one = [&](const std::string& file, const std::string& v, const std::string& c) {
            app.stories.close();
            app.tools.open = Toolbar::NONE;
            app.way = Way::Drone;
            app.car.on = app.fly = false;
            const bool keys = c.rfind("keys:", 0) == 0;
            if (keys) app.welcome(), app.toast = 0, app.play(c.substr(5));
            else if (c.rfind("car:", 0) == 0) {
                float q[5] = {0, 0, 0, 0, 0};
                std::sscanf(c.c_str() + 4, "%f,%f,%f,%f,%f", q, q + 1, q + 2, q + 3, q + 4);
                app.pose({q[0], q[1]}, q[2] * PI / 180, q[3], q[4] > 0);
            } else if (v[0] == 's') {  // the story of a place, its card open
                app.fbW = W, app.fbH = H, app.ui = std::max(1.f, float(H) / 900.f);
                app.stories.open(std::atoi(v.c_str() + 1) - 1);
                app.stories.settle();
                if (app.stories.reading()) app.visit(std::atoi(v.c_str() + 1) - 1), app.cam = app.to, app.fly = false;
                else app.stories.list();
            } else if (v[0] == 'p') {  // the place of a story, without its card
                if (const int k = app.stories.find(v.substr(1)); k >= 0) app.cam = app.storyCam(k);
                else complain("There is no place " + v.substr(1));
            } else if (v[0] == 'w') {  // the same as a visitor sees it who comes there on foot
                app.fbW = W, app.fbH = H, app.ui = std::max(1.f, float(H) / 900.f);
                if (const int k = app.stories.find(v.substr(1)); k >= 0) {
                    app.arrive(k);
                    if (app.fly) app.cam = app.to, app.fly = false;
                    else app.cam.eye = toWorld(app.foot.p, app.foot.feet + OnFoot::EYES);
                } else complain("There is no place " + v.substr(1));
            } else if (v[0] == 'f') {  // where the search leads to, on foot, for some words
                app.fbW = W, app.fbH = H, app.ui = std::max(1.f, float(H) / 900.f);
                app.cam = app.footCam(1);
                app.way = Way::Foot;
                app.ask(v.substr(1));
                if (app.hits.empty()) complain("Nothing has the name " + v.substr(1));
                app.choose(0);
                if (app.fly) app.cam = app.to, app.fly = false;
            } else if (v[0] ==
                       'q') {  // the last one again, after a change of the level of quality while the town is in use
                app.r.change(Quality::of(clampv(std::atoi(v.c_str() + 1), 0, 2)));
                double all = clockTime(), most = 0;
                int steps = 0;
                for (; app.r.changing(); steps++) {
                    const double from = clockTime();
                    app.r.changeStep();
                    glFinish();
                    most = std::max(most, clockTime() - from);
                }
                logf("level %d after %d steps, %.1f s in all and %.3f s the longest\n", app.r.q.level, steps,
                     clockTime() - all, most);
            } else if (!v.empty()) app.cam = app.placeCam(clampv(std::atoi(v.c_str()), 0, NPLACES - 1));
            if (!v.empty() && std::strchr("swf", v[0])) {  // as wide as a phone held upright shows it
                app.afoot = app.going() == Way::Foot;
                app.cam = app.lensed();
            }
            if (!c.empty() && !keys && !app.rides()) {
                float q[6] = {0, 0, 50, 0, 0, 62};
                std::sscanf(c.c_str(), "%f,%f,%f,%f,%f,%f", q, q + 1, q + 2, q + 3, q + 4, q + 5);
                app.cam.eye = toWorld({q[0], q[1]},
                                      (length(vec2(q[0], q[1])) < EDGE ? app.world.groundAt({q[0], q[1]}) : 80) + q[2]);
                app.cam.yaw = q[3] * PI / 180;
                app.cam.pitch = q[4] * PI / 180;
                app.cam.fov = q[5];
            }
            app.accompany();
            double t = clockTime();
            if (!app.save(file, W, H, !noUi, keys)) complain("Could not write " + file);
            logf("%s  %.1f s, %d draws, %zu triangles\n", file.c_str(), clockTime() - t, app.r.drawn, app.r.trisDrawn);
        };
        if (views) return app.checkHidden(views, W, H);
        if (!shot.empty()) one(shot, view, camArg);
        for (auto& b : batch) {
            char f[256], c[256];
            float h = -1;
            if (std::sscanf(b.c_str(), "%255[^;];%255[^;];%f", f, c, &h) >= 2) {
                if (h >= 0) app.env.hours = h;
                const bool cam = std::strpbrk(c, ",:");
                one(f, cam ? "" : c, cam ? c : "");
            }
        }
        if (!route.empty()) {
            bool read;
            std::string wrong;
            Route way;
            if (!way.read(readFile(route, &read), wrong) || !read) {
                complain(read ? wrong : "Could not read " + route);
                return 1;
            }
            logf("A walk of %.0f m in %.1f s\n", double(way.metres()), double(way.seconds()));
            if (!app.film(way, reel, W, H, fps > 0 ? fps : 30, every)) complain("Could not write " + reel);
        }
        glfwTerminate();
        return 0;
    }
    if (!dated) app.today.arrive(app.env);
    app.asked = fps >= 0 ? fps : clampv(int(kept("fps", Pace::USUAL)), 0, Pace::MOST);
    if (!mouse) app.mouseSpeed = clampv(float(kept("mouse", 1)), .15f, 8.f);
    app.loud = kept("sound", 0) > 0;
    app.follow();
    glfwSetWindowPosCallback(app.win, [](GLFWwindow*, int, int) { app.moved(); });
    glfwSetWindowIconifyCallback(app.win, [](GLFWwindow*, int away) { app.sound.hush(away); });
    app.start.choosing = !spoken;
    if (!spoken)  // the one that somebody chose here before, else that of the computer
        if (const double l = kept("language", -1); l >= 0) lang = l > 0 ? Lang::Portuguese : Lang::English;
    app.start.open(app.r.text, uint64_t(std::time(nullptr)));
    while (!glfwWindowShouldClose(app.win)) {
        app.frame();
        glfwSwapBuffers(app.win);
        if (app.ready) app.keepPace(clockTime());
        else app.load();
        rest(app.pace.wait(clockTime()));
        glfwPollEvents();
    }
    if (app.builder.joinable()) {  // closed while the town was still being built: nothing to keep
        std::fflush(nullptr);
        std::_Exit(0);
    }
    glfwTerminate();
#endif
    return 0;
}
