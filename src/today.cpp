#include "today.h"

#include <ctime>

#include "renderer.h"
#include "sun.h"

namespace vv {

const double LAT = 41.65, LON = -8.436;

static Moment civil(long long t) {  // the calendar, by days counted from 1 March of the year 0
    const long long days = t / 86400, z = days + 719468, era = z / 146097, doe = z - era * 146097,
                    yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365, doy = doe - (365 * yoe + yoe / 4 - yoe / 100),
                    mp = (5 * doy + 2) / 153;
    Moment m;
    m.day = int(doy - (153 * mp + 2) / 5 + 1);
    m.month = int(mp < 10 ? mp + 3 : mp - 9);
    m.year = int(yoe + era * 400 + (m.month <= 2));
    m.hours = float(t - days * 86400) / 3600;
    return m;
}
Moment momentAt(long long utc) {
    // summer time: from one o'clock on the last Sunday of March to one o'clock on the last Sunday of October
    const Moment m = civil(utc);
    const long long day = utc / 86400;
    const int week = int((day + 4) % 7),                                     // 0 on a Sunday
        next = m.day + 7 - week;                                             // the Sunday after this day
    const bool past = next > 31 && !(week == 0 && m.hours < 1);              // the last Sunday of a month of 31 days is over
    const bool summer = (m.month > 3 && m.month < 10) || (m.month == 3 && past) || (m.month == 10 && !past);
    return summer ? civil(utc + 3600) : m;
}
Moment moment() { return momentAt((long long)std::time(nullptr)); }

static void set(Env& e, const Moment& m) { e.month = m.month, e.day = m.day, e.hours = m.hours; }

void Today::arrive(Env& e) {
    const Moment m = moment();
    float rise, down;
    riseSet(m.month, m.day, LAT, LON, rise, down);
    set(e, m);
    live = m.hours > rise + .3f && m.hours < down - .3f;
    if (!live) e.hours = m.hours < rise + 1 ? rise + 1.25f : down - 1.25f;
}
void Today::now(Env& e) {
    set(e, moment());
    live = true;
}
void Today::step(Env& e) const {
    if (!live) return;
    const Moment m = moment();
    if (int(m.hours * 60) != int(e.hours * 60) || m.day != e.day) set(e, m);  // a minute is as far as anyone can see the sun move
}

}  // namespace vv
