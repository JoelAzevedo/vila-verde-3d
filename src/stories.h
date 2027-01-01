// The stories of the places: numbered markers in the town, a card that tells what happened there, and where to go next.
// They come from data/stories.json, the most important place first.
#pragma once
#include <utility>

#include "text.h"
#include "world.h"

namespace vv {

class Stories {
public:
    struct Event {
        std::string when[2], text[2];  // in English and in Portuguese
    };
    // Of the inside. The file lies in data/photos; a page fetches it from its own folder when the card opens.
    struct Photo {
        std::string file, by, text[2];  // by whom, and under which licence
        GLuint tex = 0;
        bool asked = false;
        double since = 0;  // when it arrived
    };
    struct Story {
        std::string id, was, name[2], line[2], source[2];  // id: in the address of the page, ?place=; was: the one before
        std::vector<Photo> photos;
        vec2 at, eye, target;                         // the place; where the camera stands and what it looks at
        float up = 3, h = 2, th = 3;                  // of the three, above the ground there
        std::vector<Event> events;
        bool read = false, asked = false;
        float clear = 0;   // 1 while nothing stands before its marker, 0 behind a house, in between while it changes
        double drawn = 0;  // when the marker was last in the picture
    };
    struct Box {
        float x0, y0, x1, y1;
        bool has(vec2 p) const { return p.x >= x0 && p.x <= x1 && p.y >= y0 && p.y <= y1; }
    };
    struct View {
        const World& world;
        const Text& font;
        const struct Look& look;
        mat4 seen;  // from the town to the picture
        vec3 eye;
        float W, H, S;      // the picture and the size of the interface, in pixels
        float top, bottom;  // between which the card may stand
        float word;         // where the word on what one passes stands
        vec2 mouse;
        float dt;
        bool low;   // near the ground, where one passes by the places
        bool held;  // the mouse belongs to the view, so there is no pointer: a key opens what is beside one
        bool fingers;  // on a phone or a tablet, where the page has a button for what one passes
    };
    std::vector<Story> all;

    void load();
    bool reading() const { return card != NONE; }
    bool covers(vec2 p) const { return over(p) >= 0; }
    bool links(vec2 p) const;         // a click there does something
    bool wheel(vec2 p, double turn);  // leafs through the card; false when the mouse is elsewhere
    bool named(vec3 p) const;         // a marker already tells the name of that landmark
    int beside() const;               // the story one is passing, or the closest within 40 m, or -1
    // The card, the list or a word on what one passes; then the markers, where nothing else stands. `used` receives
    // both.
    void panel(Ui& u, const View& v, std::vector<Box>& used);
    void markers(Ui& u, const View& v, std::vector<Box>& used);
    void onMap(Ui& u, vec2 centre, float metres, float heading, float cx, float cy, float r, float S) const;
    // True when the click was for the stories. `go` receives the place to fly to, or -1.
    bool click(vec2 p, int& go);
    void open(int k);
    void picture(int story, int photo, const void* file, size_t n);  // a photo has arrived, as a .jpg
    void settle();  // all photos of the open card at once, for a picture of it
    int find(const std::string& id) const;  // -1 when there is none, or the light edition does not reach it
    void list() { show(card == LIST ? NONE : LIST); }
    void close() { show(NONE); }
    int next() const;                                    // the most important one that is still unread, or -1
    std::string spoken() const;                          // what the card says
    bool news() { return std::exchange(fresh, false); }  // a card has just opened

private:
    enum { NONE = -1, LIST = -2 };
    enum What { MARKER, CARD, CLOSE, ALL, OPEN, TURN, PHOTO };
    struct Spot {
        Box b;
        What what;
        int which;
        bool go;  // too far away or hidden: the camera goes there
    };
    std::vector<Spot> spots;  // what was drawn last, the topmost at the end
    int card = NONE, page = 0, pages = 1, passing = -1, photo = 0;
    bool fresh = false;
    float shown = 0, passed = 0;
    vec2 here;

    void show(int what);
    void fetch(Story& s);  // one of its photos that is still missing
    void photos(Ui& u, const View& v, float x, float y, float w, float high, float small);
    int over(vec2 p) const;
    int closest() const;  // unread
    bool button(Ui& u, const View& v, Box b, What what, int which, bool go = false);
    void heart(Ui& u, const Text& f, float x, float y, float r, int k, float alpha) const;
    void head(Ui& u, const View& v, float x, float y, float w, const std::string& small, bool back);
    void place(Ui& u, const View& v, float x, float y, float w, const char* what, int k);
    void turner(Ui& u, const View& v, float x, float y, float w);
};

}  // namespace vv
