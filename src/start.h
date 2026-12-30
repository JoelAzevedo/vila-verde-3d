// The screens before the town is there: first the start page with the language, the map and the button that opens the
// model, then the progress, with a piece of local history to read meanwhile. They look like needlework, for Vila Verde
// is known for its lovers' handkerchiefs: on a table with a cloth of linen lies one with the map of the town and a
// verse, and two doves bring letters. While the town is being built, its streets are sewn, from the library outwards.
// The page of the browser version draws the same by itself (web/index.html).
#pragma once
#include "needle.h"
#include "text.h"

namespace vv {

struct Fact {
    std::string when[2], text[2];  // in English and in Portuguese
};
std::vector<Fact> readHistory();  // data/history.json

class StartScreen {
public:
    enum Hit { NOTHING, BUTTON, CLOTH, TO_PORTUGUESE, TO_ENGLISH };  // what lies under the mouse; the first two open the model
    bool choosing = false;

    void open(const Text& t, uint64_t seed);  // the seed picks the fact that comes first
    void close();                             // the pictures are not needed any more
    void chosen(double now) { leftAt = now; }
    Hit under(vec2 mouse) const;
    void point(vec2 mouse) { over = under(mouse); }
    void choice(Ui& u, float w, float h, float scale, double now);
    // done: 0 to 1; left: seconds that the rest may take; now: seconds on any clock
    void loading(Ui& u, float w, float h, float scale, const char* stage, float done, float left, double now);

private:
    enum Part { TABLE, MAP, STREETS, PLAN, SHEET, WORD, NAME, TAG, LEFT, RIGHT, PARTS };
    struct Thing {
        vec2 at;             // its middle, in dots of the window
        float w = 0, h = 0;  // with the rim around it
        float s = 0;         // dots to a unit of the design
        float turn = 0;
        GLuint tex = 0;
        float made = 0;  // the s that its picture was made for
    };
    struct Box {
        vec2 at, size;  // the corner at the upper left
        vec2 mid() const { return at + size * .5f; }
        bool has(vec2 p) const { return p.x >= at.x && p.y >= at.y && p.x < at.x + size.x && p.y < at.y + size.y; }
    };
    struct Words {  // lines of text below one another, in the middle of a column
        std::vector<std::string> lines;
        float x = 0, top = 0;         // the middle, and where the first line begins
        float letter = 0, lead = 1.5f;  // the size of a letter in dots, and from line to line, in letters
        int face = 0;
        Color c;
    };
    void place(float w, float h, float scale, double now);
    Words words(const std::string& s, float x, float top, float letter, float lead, float room, int face, Color c) const;
    void write(Ui& u, const Words& t, float alpha, vec2 aside = {}) const;
    void sew(Part part, std::initializer_list<int> pieces, bool linen);
    void show(Ui& u, const Thing& t, float alpha = 1) const;
    void shadow(Ui& u, const Thing& t, float alpha) const;
    void seam(Ui& u, Box b, float in, float round, float stitch, float gap, float wide, Color c) const;
    Thing sized(Part p, float larger, vec2 aside) const;
    void head(Ui& u, float text) const;  // the table, the name and the line below it
    void languages(Ui& u, float alpha) const;
    void button(Ui& u, float alpha) const;
    void badge(Ui& u, float alpha) const;
    void grow(int stitches);  // sews the streets up to this one
    void needle(Ui& u, vec2 tip, float g, double now, float alpha) const;
    void drop(Part part);

    const Text* font = nullptr;
    Sewing art;
    Thing things[PARTS];
    float S = 0, W = 0, H = 0;  // the window, and dots to a pixel of the design
    int spoken = -1;            // the language that everything has been placed for
    int fine = 1;               // dots of a picture to one of the window
    bool tall = false;          // the window stands: one column
    int stories = 0;
    Words subtitle, about, translation;
    Box go, tongue[2];         // the button; Portuguese and English
    float big = 16;            // letters of the button
    float later = 1;           // how large the map is while the town is being built, against now
    vec2 moved;                // ... and how far it goes
    double sizedAt = 0;
    Picture streets;           // as far as they are sewn
    int done = -1;             // stitches of them; -1 before the first
    Hit over = NOTHING;
    float lift[2] = {0, 0};    // of the map and of the button, when the mouse is over them
    double leftAt = -1e9, seen = -1;  // when the model was opened, when the last picture was drawn
    float bar = 0;
    std::vector<Fact> facts;
    std::vector<std::string> lines;  // the fact on the screen, broken to the width of the column
    size_t fact = 0;
    bool leaving = false;           // it fades out, to make room for the next one
    double since = -1, before = 0;  // when it came or began to leave; time of the last picture
};

}  // namespace vv
