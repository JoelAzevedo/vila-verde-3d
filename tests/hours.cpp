// The hours of the shops: what the rules mean, and on which days nobody works.
#include "../src/hours.h"

#include <cstdio>

using namespace vv;

static int wrong = 0;
static void is(bool got, bool want, const char* what) {
    if (got != want) std::printf("wrong: %s\n", what), wrong++;
}
// `day`: 0 is a Monday
static bool open(const char* rule, int day, float h, bool holiday = false, bool before = false) {
    return OpeningHours(rule).open(day, holiday, before, h);
}

int main() {
    const char* shop = "Mo-Fr 09:00-12:30,14:00-19:00; Sa 09:00-13:00";
    is(open(shop, 0, 9), true, "a shop on Monday at nine");
    is(open(shop, 0, 13), false, "a shop at noon");
    is(open(shop, 4, 18.9f), true, "a shop on Friday evening");
    is(open(shop, 4, 19), false, "a shop after seven");
    is(open(shop, 5, 12), true, "a shop on Saturday morning");
    is(open(shop, 5, 15), false, "a shop on Saturday afternoon");
    is(open(shop, 6, 11), false, "a shop on Sunday");
    is(open(shop, 2, 11, true), false, "a shop on a holiday");
    const char* cafe = "Mo-Tu, Th-Sa 08:00-02:00; Su 15:00-02:00";
    is(open(cafe, 3, 1), false, "a café in the night after its day of rest");
    is(open(cafe, 4, 1), true, "a café after midnight");
    is(open(cafe, 2, 12), false, "a café on its day of rest");
    is(open(cafe, 6, 10), false, "a café on Sunday morning");
    is(open(cafe, 0, 1.5f), true, "a café in the night to Monday");
    is(open(cafe, 1, 16, true), true, "a café on a holiday, as on Sundays");
    is(open("Mo-Fr 08:30-15:00; Sa,Su,PH off", 1, 10), true, "a bank");
    is(open("Mo-Fr 08:30-15:00; Sa,Su,PH off", 1, 10, true), false, "a bank on a holiday");
    is(open("Mo-Fr 8:30-12:00, 14:00-19:00, Sa 8:40-13:00", 5, 9), true, "a list with commas on Saturday");
    is(open("Mo-Fr 8:30-12:00, 14:00-19:00, Sa 8:40-13:00", 0, 15), true, "a list with commas on Monday");
    is(open("Th-Tu 12:00-15:00", 2, 13), false, "a week that begins on Thursday");
    is(open("Th-Tu 12:00-15:00", 1, 13), true, "a week that begins on Thursday, its last day");
    is(open("09:00-00:00", 3, 23.9f), true, "until midnight");
    is(open("Mo-Fr 08:30-15:00; Sa-Su off; Jan 01,Apr 25 off", 0, 9), true, "days of the month are left out");
    is(open("24/7", 6, 3), true, "always");
    is(open("off", 0, 10), false, "never");

    is(calendarOf(2026, 12, 31).day == 3, true, "31 December 2026 is a Thursday");
    is(calendarOf(2027, 1, 1).holiday, true, "New Year's Day");
    is(calendarOf(2027, 1, 2).holidayBefore, true, "the day after it");
    is(calendarOf(2026, 6, 13).holiday, true, "the feast of Saint Anthony");
    is(calendarOf(2026, 6, 12).holiday, false, "the day before it");
    is(calendarOf(2026, 4, 3).holiday, true, "Good Friday 2026");
    is(calendarOf(2026, 6, 4).holiday, true, "Corpus Christi 2026");
    is(calendarOf(2027, 3, 26).holiday, true, "Good Friday 2027");
    is(calendarOf(2027, 5, 27).holiday, true, "Corpus Christi 2027");
    std::printf("%d wrong\n", wrong);
    return wrong > 0;
}
