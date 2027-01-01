// Finds streets, shops, buildings and the places with a story by a few letters of their names. The list of names is made when
// somebody asks for the first time: until then it costs nothing, and after that only while somebody types.
#pragma once
#include <string>
#include <vector>

#include "stories.h"
#include "trades.h"
#include "world.h"

namespace vv {

class Search {
public:
    enum Kind { STORY, BUILDING, STREET, SHOP, HAMLET };
    struct Entry {
        std::string name, plain;  // as it is written, and as it is looked for: small letters without accents
        Kind kind = BUILDING;
        vec2 at, along;  // where it is; for a street also which way it runs
        float up = 0;    // how high its name stands above the ground
        int story = -1;
        const Trade* trade = nullptr;
        const Building* house = nullptr;  // that it is, or is in
        std::string more;       // other words that find it, such as "gasolina" for a fuel station
        std::string own;        // what people call this one place, such as "eb 2,3" for a school
        vec2 door = {},
             look = {};  // where one arrives and looks, such as at the gate; 0,0 where the best spot has to be found
        std::vector<int> from;  // where each letter of `plain` begins in `name`
    };
    struct Hit {
        const Entry* what;
        float away;    // metres from the visitor
        int from, to;  // the letters of the name that were asked for; none where one of the other words was
    };
    // The best ones first, at most `most`.
    std::vector<Hit> find(const World& w, const Stories& s, const std::string& asked, vec2 here, size_t most);
    const std::vector<Entry>& every(const World& w, const Stories& s);
    static std::string simple(const std::string& s);  // small letters without accents, as in Entry::plain
    static std::string word(const Entry& e);  // what it is: rua, avenida, loja, edifício...
    static std::string far(float metres);     // 149 m, 1,3 km

private:
    std::vector<Entry> all;
    int spoken = -1;  // the language of the names of the stories
    void gather(const World& w, const Stories& s);
};

}  // namespace vv
