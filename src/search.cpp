#include "search.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <map>

#include "words.h"

namespace vv {

// Small letters without accents. An apostrophe goes, so that whoever types mcdonalds finds McDonald's; everything else that is
// neither a letter nor a number becomes one space.
static std::string plain(const std::string& s, std::vector<int>* from = nullptr) {
    static const char LATIN[] = "aaaaaaaceeeeiiii nooooo ouuuuy saaaaaaaceeeeiiii nooooo ouuuuy y";  // from U+00C0 on
    std::string out;
    for (size_t i = 0; i < s.size();) {
        const size_t at = i;
        const unsigned c = (unsigned char)s[i];
        const int n = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
        unsigned v = n == 1 ? c : n == 2 ? c & 31 : n == 3 ? c & 15 : c & 7;
        for (int k = 1; k < n && i + size_t(k) < s.size(); k++) v = v << 6 | ((unsigned char)s[i + size_t(k)] & 63);
        i += size_t(n);
        if (v == '\'' || v == '`' || v == 0xB4 || v == 0x2018 || v == 0x2019) continue;
        char l = ' ';
        if (v < 0x80) l = std::isalnum(int(v)) ? char(std::tolower(int(v))) : ' ';
        else if (v >= 0xC0 && v < 0x100) l = LATIN[v - 0xC0];
        else if (v == 0xAA) l = 'a';
        else if (v == 0xBA) l = 'o';
        if (l == ' ' && (out.empty() || out.back() == ' ')) continue;
        out += l;
        if (from) from->push_back(int(at));
    }
    while (!out.empty() && out.back() == ' ') {
        out.pop_back();
        if (from) from->pop_back();
    }
    if (from) from->push_back(int(s.size()));
    return out;
}

std::string Search::simple(const std::string& s) { return plain(s); }

void Search::gather(const World& w, const Stories& s) {
    spoken = int(lang);
    all.clear();
    auto add = [&](const std::string& name, Kind kind, vec2 at, float up, vec2 along = {}, int story = -1, const Trade* trade = nullptr) {
        Entry e;
        e.name = name;
        e.plain = plain(name, &e.from);
        if (e.plain.empty()) return;
        if (kind == BUILDING || kind == SHOP)  // the name often says it better than the map does
            if (const Trade* by = Trade::named(e.plain); by && (!trade || trade == Trade::of("attraction"))) trade = by;
        if (trade) e.more = plain(std::string(trade->en) + " " + trade->pt + " " + trade->also);
        for (auto& o : all)  // a square may be a street, a building and a story at once: the first one stays
            if (o.plain == e.plain && length(o.at - at) < 400 && (!trade || !o.trade || o.trade == trade)) {
                if (o.more.empty()) o.more = e.more;
                return;
            }
        e.kind = kind, e.at = at, e.up = up, e.along = along, e.story = story, e.trade = trade;
        all.push_back(std::move(e));
    };
    for (size_t k = 0; k < s.all.size(); k++)
        if (w.in(s.all[k].at)) {
            add(s.all[k].name[lang == Lang::Portuguese], STORY, s.all[k].at, s.all[k].up, {}, int(k));
            if (!all.empty() && all.back().story == int(k))  // what a building used to be finds it as well
                all.back().more = plain(s.all[k].line[lang == Lang::Portuguese]);
        }
    for (int kind : {0, 2, 1, 3})
        for (auto& l : w.labels)
            if (l.kind == kind) {
                add(l.text, kind == 0 ? BUILDING : kind == 2 ? SHOP : HAMLET, toMap(l.p), l.p.y - w.land(toMap(l.p)), {}, -1, l.trade);
                if (!l.also.empty())
                    for (auto& e : all)
                        if (e.plain == plain(l.text) && length(e.at - toMap(l.p)) < 400) e.own = plain(l.also);
            }
    for (auto& d : w.doors)
        for (auto& e : all)
            if (length(e.at - d.p) < 150 && e.plain == plain(d.name)) e.door = d.p, e.look = d.look;
    // A house that has a story opens it, by whichever name one finds the house.
    for (auto& e : all) {
        if (e.kind != BUILDING && e.kind != SHOP) continue;
        e.house = w.buildingAt(e.at, 1);
        for (auto& b : w.buildings)  // the middle of one with wings may lie outside of it
            if (!e.house && length(b.c - e.at) < .5f) e.house = &b;
        if (e.kind == BUILDING && e.house)
            for (size_t k = 0; k < s.all.size(); k++)
                if (w.buildingAt(s.all[k].target, 1) == e.house) e.story = int(k);
    }
    // Of a long street its name lies on the ground more than once. One gets to the part that is nearest to the middle of the town.
    std::map<std::string, std::vector<const StreetLabel*>> streets;
    for (auto& l : w.streetLabels) streets[l.text].push_back(&l);
    for (auto& [name, on] : streets) {
        const auto* best = *std::min_element(on.begin(), on.end(),
                                             [](const StreetLabel* a, const StreetLabel* b) { return length(a->p) < length(b->p); });
        add(name, STREET, best->p, 0, best->dir);
    }
}

// How well a word fits one of several others: 9 where none of them begins with it.
static float among(const std::string& words, const std::string& x) {
    float best = 9;
    for (size_t at = words.find(x); at != std::string::npos; at = words.find(x, at + 1))
        if (at == 0 || words[at - 1] == ' ')
            best = std::min(best, at + x.size() == words.size() || words[at + x.size()] == ' ' ? 1.6f : 2.2f);
    return best;
}

std::vector<Search::Hit> Search::find(const World& w, const Stories& s, const std::string& asked, vec2 here, size_t most) {
    const std::string q = plain(asked);
    if (q.empty()) return {};
    if (spoken != int(lang)) gather(w, s);
    std::vector<std::string> words;
    for (size_t i = 0; i < q.size();) {
        const size_t e = std::min(q.find(' ', i), q.size());
        words.push_back(q.substr(i, e - i));
        i = e + 1;
    }
    // Rua de, Avenida do, Largo...: whoever types "machado" means the avenue as much as whoever types "avenida machado"
    static const char* const LEAD[] = {"rua ",     "avenida ", "praca ", "largo ",     "travessa ", "beco ",     "viela ", "capela ",
                                       "igreja ",  "casa ",    "cafe ",  "restaurante ", "loja ",   "santuario ", "de ",   "da ",
                                       "do ",      "dos ",     "das ",   "o ",         "a ",       "the "};
    static const Trade *const fuel = Trade::of(std::string("fuel")), *const cash = Trade::of(std::string("atm"));
    std::vector<std::pair<float, Hit>> found;
    for (auto& e : all) {
        const std::string& n = e.plain;
        float score = 0;
        int from = -1, to = -1;
        const bool called = !e.own.empty() && q.size() > 1 && among(e.own, q) < 9;  // what people call it, in one piece
        for (auto& x : words) {
            size_t best = std::string::npos;
            float cost = 9;
            for (size_t at = n.find(x); at != std::string::npos; at = n.find(x, at + 1)) {
                const bool begins = at == 0 || n[at - 1] == ' ', ends = at + x.size() == n.size() || n[at + x.size()] == ' ';
                const float c = begins ? ends ? 0.f : 1.f : 5.f;
                if (c < cost) cost = c, best = at;
            }
            const float other = cost < 2       ? 9.f
                                : called       ? .6f
                                : x.size() < 3 ? 9.f
                                               : among(e.more, x);  // by what it is: supermarket, bank...
            if ((best == std::string::npos || (cost > 4 && x.size() < 3)) && other > 4) {
                score = -1;
                break;
            }
            score += std::min(cost, other);
            if (from < 0 && cost <= other) from = int(best), to = int(best + x.size());
        }
        if (score < 0) continue;
        if (const size_t whole = n.find(q); whole != std::string::npos && (whole == 0 || n[whole - 1] == ' ')) {
            from = int(whole), to = int(whole + q.size());
            size_t lead = 0;
            for (bool on = true; on && lead < whole;) {
                on = false;
                for (const char* l : LEAD)
                    if (n.compare(lead, std::string(l).size(), l) == 0) lead += std::string(l).size(), on = true;
            }
            score -= whole == 0 ? 1.5f : lead >= whole ? 1.f : .4f;
        }
        const float away = length(e.at - here);
        static const float KIND[] = {0, .3f, .4f, .45f, .8f};
        score += KIND[e.kind] + std::min(away, 3000.f) / 4000;
        if (from >= 0 && e.trade && (e.trade == fuel || e.trade == cash)) score += .3f;  // first the supermarket, then its pumps
        found.push_back({score, from < 0 ? Hit{&e, away, 0, 0} : Hit{&e, away, e.from[size_t(from)], e.from[size_t(to)]}});
    }
    std::stable_sort(found.begin(), found.end(), [](auto& a, auto& b) { return a.first < b.first; });
    std::vector<Hit> out;
    for (size_t k = 0; k < std::min(most, found.size()); k++) out.push_back(found[k].second);
    return out;
}

const std::vector<Search::Entry>& Search::every(const World& w, const Stories& s) {
    if (spoken != int(lang)) gather(w, s);
    return all;
}

std::string Search::word(const Entry& e) {
    if (e.kind == STORY) return tr("story", "história");
    if (e.trade) return tr(e.trade->en, e.trade->pt);
    if (e.kind == SHOP) return tr("shop or service", "loja ou serviço");
    static const char* const WATER[][3] = {{"rio ", "river", "rio"}, {"ribeir", "stream", "ribeira"}, {"regato ", "stream", "regato"}};
    for (auto& s : WATER)
        if (e.kind == HAMLET && e.plain.rfind(s[0], 0) == 0) return tr(s[1], s[2]);
    if (e.kind == HAMLET) return tr("place", "lugar");
    static const char* const STREETS[][3] = {{"rua ", "street", "rua"},          {"avenida ", "avenue", "avenida"},
                                             {"praca ", "square", "praça"},      {"largo ", "square", "largo"},
                                             {"travessa ", "side street", "travessa"}, {"beco ", "alley", "beco"},
                                             {"rotunda ", "roundabout", "rotunda"},    {"caminho ", "lane", "caminho"}};
    for (auto& s : STREETS)
        if (e.plain.rfind(s[0], 0) == 0) return tr(s[1], s[2]);
    if (e.kind == BUILDING) return tr("building", "edifício");
    return tr("street", "rua");
}
std::string Search::far(float m) {
    char t[24];
    if (m < 995) std::snprintf(t, sizeof t, "%d m", std::max(5, int(std::lround(m / 5)) * 5));
    else std::snprintf(t, sizeof t, "%.1f km", double(m / 1000));
    std::string s = t;
    if (lang == Lang::Portuguese) std::replace(s.begin(), s.end(), '.', ',');
    return s;
}

}  // namespace vv
