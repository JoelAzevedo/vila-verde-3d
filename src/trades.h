// What a shop or a service is, in the words of the map (amenity=cafe, shop=bakery ...), and the words by which people look for one.
#pragma once
#include "osm.h"

namespace vv {

struct Trade {
    const char* key;    // as in the map, and in data/names.txt
    const char *en, *pt;
    const char* also;  // further words that find it, in both languages
    static const Trade* of(const std::string& key);
    static const Trade* of(const Tags& t);
    static const Trade* named(const std::string& plain);  // by the first words of a name, in small letters without accents
};

}  // namespace vv
