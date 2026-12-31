// When the shops are open, and so whether their lamps are on. The hours are written like those of OpenStreetMap:
// "Mo-Fr 09:00-12:30,14:00-19:00; Sa 09:00-13:00", with PH for public holidays. Shops with the same hours share a
// number; the shader gets one bit for each number.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace vv {

struct Env;

class OpeningHours {
public:
    OpeningHours() = default;
    explicit OpeningHours(const std::string& rule);
    // `day`: 0 is a Monday. On a holiday a shop keeps the hours of a Sunday, if nothing is said about holidays.
    bool open(int day, bool holiday, bool holidayBefore, float hours) const;

private:
    struct Span {
        int from, till;  // minutes; after midnight they go on beyond 24 hours
    };
    std::vector<Span> days[8];  // Monday to Sunday, public holidays
    bool told = false;          // about public holidays
    const std::vector<Span>& of(int day, bool holiday) const { return days[holiday ? told ? 7 : 6 : day]; }
};

struct Calendar {
    int day = 0;  // 0 is a Monday
    bool holiday = false, holidayBefore = false;
};
Calendar calendarOf(int year, int month, int day);  // with the holidays of Portugal and the one of Vila Verde, 13 June

namespace hours {
// What the numbers mean: first the usual hours of every trade, four versions of each, then those of single shops.
constexpr int NUMBERS = 128;
int numberOf(const std::string& rule);  // of one shop; to be asked for before the town is built, not by its threads
int usual(const std::string& trade, uint32_t seed);  // where nobody has told
// A window that the shader paints tells its number by its texture coordinates, which begin so far up; see M_SHOP.
inline float mark(int number) { return 16.f * float(number + 1) + 4; }
// The bits for the shader: 256 for the shop fronts it paints itself (by their code, see M_SHOP), then those of the
// numbers.
void lamps(const Env& e, uint32_t bits[8 + NUMBERS / 32]);
float awake(float hours);  // in how many homes the lamps are on, once it is dark
}  // namespace hours

}  // namespace vv
