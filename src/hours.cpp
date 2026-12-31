#include "hours.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <iterator>

#include "renderer.h"
#include "today.h"

namespace vv {

OpeningHours::OpeningHours(const std::string& rule) {
    static const char* NAMES[] = {"Mo", "Tu", "We", "Th", "Fr", "Sa", "Su", "PH"};
    auto named = [&](size_t i) {
        for (int k = 0; k < 8; k++)
            if (rule.compare(i, 2, NAMES[k]) == 0) return k;
        return -1;
    };
    auto minutes = [&](size_t& i) {
        int h = 0, m = 0, n = 0;
        if (std::sscanf(rule.c_str() + i, "%d:%d%n", &h, &m, &n) != 2) return -1;
        i += size_t(n);
        return h * 60 + m;
    };
    unsigned which = 0x7f, fresh = 0xff;  // the days that are being told of; those whose hours this rule has not begun
    bool ended = true;                    // the last thing was a time: a day after it begins another list
    if (rule == "24/7") {
        for (auto& d : days) d = {{0, 1440}};
        return;
    }
    for (size_t i = 0; i < rule.size();) {
        if (rule[i] == ';') {  // the next rule takes the place of what was said about its days
            which = 0x7f, fresh = 0xff, ended = true, i++;
        } else if (const int a = named(i); a >= 0) {
            i += 2;
            int b = a;
            if (i + 2 < rule.size() && rule[i] == '-' && named(i + 1) >= 0) b = named(i + 1), i += 3;
            if (ended) which = 0, ended = false;
            for (int k = a;; k = (k + 1) % 7) {
                which |= 1u << k;
                if (k == b || a == 7) break;
            }
            if (which & 0x80) told = true;
        } else if (rule.compare(i, 3, "off") == 0) {
            for (int k = 0; k < 8; k++)
                if (which >> k & 1) days[k].clear();
            ended = true, i += 3;
        } else if (rule[i] >= '0' && rule[i] <= '9') {
            Span s{minutes(i), 0};
            if (s.from < 0) break;
            if (i < rule.size() && rule[i] == '-') i++;
            s.till = i < rule.size() && rule[i] >= '0' && rule[i] <= '9' ? minutes(i) : 1440;
            if (s.till <= s.from) s.till += 1440;
            for (int k = 0; k < 8; k++)
                if (which >> k & 1) {
                    if (fresh >> k & 1) days[k].clear(), fresh &= ~(1u << k);
                    days[k].push_back(s);
                }
            ended = true;
        } else if (std::isalpha(uint8_t(rule[i]))) i = std::min(rule.find(';', i), rule.size());  // days of a month
        else i++;
    }
}
bool OpeningHours::open(int day, bool holiday, bool holidayBefore, float hours) const {
    const float t = hours * 60;
    for (const Span& s : of(day, holiday))
        if (t >= float(s.from) && t < float(s.till)) return true;
    for (const Span& s : of((day + 6) % 7, holidayBefore))  // last night's guests
        if (t + 1440 < float(s.till)) return true;
    return false;
}

static int daysSince(int y, int m, int d) {  // 1 January 1970, a Thursday
    y -= m <= 2;
    const int era = y / 400, yoe = y - era * 400, doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    return era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
}
static bool isHoliday(int y, int day) {
    static const int FIXED[][2] = {{1, 1},  {4, 25}, {5, 1},  {6, 10}, {6, 13}, {8, 15},
                                   {10, 5}, {11, 1}, {12, 1}, {12, 8}, {12, 25}};
    for (auto& f : FIXED)
        if (daysSince(y, f[0], f[1]) == day) return true;
    // Easter Sunday; Good Friday and Corpus Christi move with it
    const int a = y % 19, b = y / 100, c = y % 100, h = (19 * a + b - b / 4 - (b - (b + 8) / 25 + 1) / 3 + 15) % 30,
              l = (32 + 2 * (b % 4) + 2 * (c / 4) - h - c % 4) % 7, k = h + l - 7 * ((a + 11 * h + 22 * l) / 451) + 114;
    const int easter = daysSince(y, k / 31, k % 31 + 1);
    return day == easter - 2 || day == easter || day == easter + 60;
}
Calendar calendarOf(int year, int month, int day) {
    const int n = daysSince(year, month, day);
    Calendar c;
    c.day = ((n + 3) % 7 + 7) % 7;
    c.holiday = isHoliday(year, n);
    c.holidayBefore = isHoliday(year, n - 1);
    return c;
}

namespace hours {
namespace {
constexpr int VERSIONS = 4;
struct Usual {
    const char *trade, *rule[VERSIONS];
};
// what is usual in a town of the Minho: a long pause at noon, Saturdays until one
const Usual USUAL[] = {
    {"goods",
     {"Mo-Fr 09:00-12:30,14:00-19:00; Sa 09:00-13:00", "Mo-Fr 09:30-12:30,14:30-19:00; Sa 09:30-13:00",
      "Mo-Sa 09:00-19:00", "Mo-Fr 09:00-13:00,14:30-19:30; Sa 09:00-13:00"}},
    {"clothes",
     {"Mo-Fr 09:30-12:30,14:30-19:00; Sa 09:30-13:00", "Mo-Sa 09:30-13:00,14:30-19:00",
      "Mo-Fr 10:00-13:00,14:30-19:30; Sa 10:00-13:00", "Mo-Sa 10:00-19:00"}},
    {"bank",
     {"Mo-Fr 08:30-15:00; PH off", "Mo-Fr 08:30-15:00; PH off", "Mo-Fr 08:30-15:00; PH off",
      "Mo-Fr 08:30-15:00; PH off"}},
    {"pharmacy",
     {"Mo-Fr 09:00-19:30; Sa 09:00-13:00", "Mo-Fr 09:00-20:00; Sa 09:00-19:00", "Mo-Sa 09:00-19:00",
      "Mo-Fr 08:30-19:30; Sa 09:00-13:00"}},
    {"butcher",
     {"Tu-Fr 08:00-13:00,15:00-19:00; Sa 08:00-13:00", "Mo-Sa 08:00-13:00,15:00-19:30", "Tu-Sa 08:30-13:00,15:00-19:00",
      "Mo-Fr 08:30-19:00; Sa 08:30-13:00"}},
    {"hair",
     {"Tu-Sa 09:00-12:30,14:00-19:00", "Mo-Sa 09:00-19:00", "Tu-Fr 09:30-19:30; Sa 09:00-18:00",
      "Mo-Fr 09:00-12:30,14:00-19:00; Sa 09:00-13:00"}},
    {"office",
     {"Mo-Fr 09:00-12:30,14:00-18:00; PH off", "Mo-Fr 09:00-13:00,14:00-18:30; PH off",
      "Mo-Fr 09:00-12:30,14:00-18:30; PH off", "Mo-Fr 09:30-12:30,14:00-18:00; PH off"}},
    {"cafe", {"Mo-Su 07:00-20:00", "Mo-Su 07:30-23:00", "Mo-Sa 07:00-20:00; Su 08:00-13:00", "Mo-Su 07:00-00:00"}},
    {"restaurant",
     {"Tu-Su 12:00-15:00,19:00-22:30", "Mo-Sa 12:00-15:00,19:00-22:30", "Mo-Su 12:00-15:00,19:00-23:00",
      "Th-Tu 12:00-15:00,19:00-22:30"}},
    {"bar", {"Mo-Su 12:00-02:00", "Mo-Sa 09:00-00:00", "Tu-Su 17:00-02:00", "Mo-Su 10:00-01:00"}},
    {"flowers",
     {"Mo-Sa 09:00-13:00,14:30-19:00; Su 09:00-13:00", "Mo-Sa 09:00-19:00", "Mo-Sa 09:00-12:30,14:00-19:00",
      "Mo-Sa 09:00-19:00; Su 09:00-13:00"}},
    {"empty", {"off", "off", "off", "off"}},
};
constexpr int TRADES = int(std::size(USUAL));
static_assert(TRADES * VERSIONS < NUMBERS - 32, "no numbers are left for single shops");
struct Table {
    std::vector<OpeningHours> list;
    std::vector<std::string> own;
    Table() {
        for (auto& u : USUAL)
            for (auto* r : u.rule) list.emplace_back(r);
    }
};
Table& table() {
    static Table t;
    return t;
}
int tradeOf(const std::string& trade) {
    const std::string t =
        trade == "bridal" || trade == "children" || trade == "optician" || trade == "jewels" || trade == "photo"
            ? "clothes"
        : trade.empty() ? "office"
                        : trade;
    for (int k = 0; k < TRADES; k++)
        if (t == USUAL[k].trade) return k;
    return 0;
}
}  // namespace

int numberOf(const std::string& rule) {
    Table& t = table();
    const auto i = std::find(t.own.begin(), t.own.end(), rule);
    if (i != t.own.end()) return TRADES * VERSIONS + int(i - t.own.begin());
    if (int(t.list.size()) >= NUMBERS) {
        std::fprintf(stderr, "too many different opening hours: %s\n", rule.c_str());
        return NUMBERS - 1;
    }
    t.own.push_back(rule);
    t.list.emplace_back(rule);
    return int(t.list.size()) - 1;
}
int usual(const std::string& trade, uint32_t seed) {
    return tradeOf(trade) * VERSIONS + int((seed * 2654435761u) >> 30);
}

void lamps(const Env& e, uint32_t bits[8 + NUMBERS / 32]) {
    static const int year = moment().year;
    const Calendar c = calendarOf(year, e.month, e.day);
    const Table& t = table();
    std::fill(bits, bits + 8 + NUMBERS / 32, 0u);
    auto set = [&](int k, bool on) {
        if (on) bits[k >> 5] |= 1u << (k & 31);
    };
    for (int k = 0; k < int(t.list.size()); k++)
        set(256 + k, t.list[size_t(k)].open(c.day, c.holiday, c.holidayBefore, e.hours));
    for (int code = 0; code < 256; code++) {
        // the upper three bits tell what the window shows, see shopCode() and M_SHOP
        static const char* SELLS[] = {"goods", "goods", "clothes", "clothes", "cafe", "office", "office", "empty"};
        const uint32_t dice = uint32_t(code) * 2654435761u;
        const int number = tradeOf(code / 32 == 4 && (dice >> 8 & 7) > 5 ? "restaurant" : SELLS[code / 32]) * VERSIONS +
                           int(dice >> 30);
        // not all of them turn the key at the same minute
        const float late = (float(dice >> 16 & 15) - 7) / 60;
        set(code, t.list[size_t(number)].open(c.day, c.holiday, c.holidayBefore, std::max(0.f, e.hours - late)));
    }
}
float awake(float hours) {
    static const float AT[][2] = {{0, .15f}, {1, .06f},  {2, .025f}, {5, .025f}, {6.5f, .15f}, {7.5f, .28f},
                                  {17, .3f}, {19, .42f}, {22, .42f}, {23, .3f},  {24, .15f}};
    for (size_t k = 1; k < std::size(AT); k++)
        if (hours <= AT[k][0]) return lerp(AT[k - 1][1], AT[k][1], (hours - AT[k - 1][0]) / (AT[k][0] - AT[k - 1][0]));
    return AT[0][1];
}
}  // namespace hours

}  // namespace vv
