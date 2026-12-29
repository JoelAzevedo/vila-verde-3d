// The screens before the town is there: first the choice of a language, then the progress, with a piece of local
// history to read meanwhile. They look like needlework, for Vila Verde is known for its lovers' handkerchiefs: on a
// table with a cloth of linen lie a large one with the map of the town and a small one for each language, with a dove
// that brings a letter. While the town is being built, its streets are sewn, from the library outwards. The page of the
// browser version draws the same by itself (web/index.html).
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
    bool choosing = false;
    int marked = 0;  // the language that Enter takes: 0 for English, 1 for Portuguese

    void open(const Text& t, uint64_t seed);  // the seed picks the fact that comes first
    void close();                             // the pictures are not needed any more
    void chosen(double now) { leftAt = now; }
    int under(vec2 mouse) const;  // the language whose handkerchief is there, or -1
    void choice(Ui& u, float w, float h, float scale, double now);
    // done: 0 to 1; left: seconds that the rest may take; now: seconds on any clock
    void loading(Ui& u, float w, float h, float scale, const char* stage, float done, float left, double now);

private:
    enum Part { TABLE, MAP, STREETS, PLAN, SHEET, WORD, FIRST, SECOND, EN, PT, ARMS, PARTS };
    struct Thing {
        vec2 at;                // its middle, in dots of the window
        float w = 0, h = 0;     // with the rim around it
        float s = 1, turn = 0;  // dots to a unit of the design; radians
        GLuint tex = 0;
    };
    void place(float w, float h, float scale, double now);
    void sew(Part part, std::initializer_list<int> pieces, bool linen);
    void show(Ui& u, const Thing& t, float alpha = 1, vec2 aside = {}, float larger = 1) const;
    void shadow(Ui& u, const Thing& t, float alpha, vec2 aside, float lift) const;
    void head(Ui& u) const;   // the table, the name and the arms
    void grow(int stitches);  // sews the streets up to this one
    void needle(Ui& u, vec2 tip, float g, double now, float alpha) const;
    void drop(Part part);

    const Text* font = nullptr;
    Sewing art;
    Thing things[PARTS];
    float S = 0, W = 0, H = 0, k = 0;  // the window, and dots to a unit of the design
    float made = 0;                    // the k that the pictures were made for
    int fine = 1;                      // dots of a picture to one of the window
    bool tall = false;                 // the window stands
    double sizedAt = 0;
    Picture streets;                  // as far as they are sewn
    int done = -1;                    // stitches of them; -1 before the first
    float lift[2] = {0, 0};           // of the two languages
    double leftAt = -1e9, seen = -1;  // when the language was chosen, when the last picture was drawn
    float bar = 0;
    std::vector<Fact> facts;
    std::vector<std::string> lines;  // the fact on the screen, broken to the width of the column
    float size = 20;                 // of its letters
    size_t fact = 0;
    bool leaving = false;           // it fades out, to make room for the next one
    double since = -1, before = 0;  // when it came or began to leave; time of the last picture
};

}  // namespace vv
