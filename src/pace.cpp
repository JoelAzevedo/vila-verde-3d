#include "pace.h"
#include <algorithm>
#include <cmath>

namespace vv {

// True when a whole number of pictures of the screen, give or take 3 %, makes one of ours.
static bool whole(double n) { return std::fabs(n - std::max(1., std::round(n))) < .03 * n; }

int Pace::named(double rate) {
    int best = int(std::lround(rate));
    double off = .017;
    for (int k : {60, 72, 75, 85, 90, 100, 120, 144, 160, 165, 170, 175, 180, 200, 240, 280, 300, 360, 480, 500, 540})
        if (const double d = std::fabs(rate / k - 1); d < off) best = k, off = d;
    return best;
}

std::vector<int> Pace::choices() const {
    std::vector<int> all = {60, 90, 120, 144, 240};
    for (int more : {shows > USUAL ? shows : 0, limit})
        if (more && std::none_of(all.begin(), all.end(), [&](int k) { return std::abs(k - more) <= k / 50; }))
            all.push_back(more);
    std::sort(all.begin(), all.end());
    all.push_back(0);
    return all;
}
int Pace::next(int way) const {
    const std::vector<int> all = choices();
    const int n = int(all.size());
    int at = 0;
    while (at < n - 1 && (!limit || all[size_t(at)] < limit)) at++;
    return all[size_t((at + way + n) % n)];
}

int Pace::interval(double rate) {
    shows = rate > 0 ? named(rate) : 0;
    due = 0;
    run = 0;
    fits = byScreen = false;
    if (!limit) return 0;
    if (!(rate > 0)) return 1;
    if (limit > rate * 1.03) return 0;  // more than the screen shows: do not wait for it
    const double n = rate / limit;
    fits = byScreen = whole(n) && n < 4.2;
    return fits ? int(std::lround(n)) : 1;
}

double Pace::wait(double now) {
    if (!limit) return 0;
    const double step = 1. / limit, left = due - now;
    run = left > step * .1 && left <= step ? std::max(run, 0) + 1 : std::min(run, 0) - 1;
    // Where the screen keeps the pace there is nothing to wait for. But the driver of the card may have been told not
    // to wait for the screen, and for a window that nobody sees it does not either.
    if (fits && (run >= 12 || run <= -30)) byScreen = run < 0;
    due = byScreen || left > step || left < -step / 2 ? now + step : due + step;  // a little lateness is made up for
    return !byScreen && left <= step ? std::max(left, 0.) : 0;
}

bool Pace::wants(double now) {
    learn(now);
    if (!limit) return true;
    const double step = 1. / limit, one = beat > 0 ? beat : 1. / USUAL;
    const double left = due - now;
    // A later call will be closer to the right time. Where the screen shows no more than is allowed none is left out:
    // this call only seems early because the one before was late.
    if (one < step * .93 && left > one / 2 && left < step * 1.01) return false;
    // Counted from this picture where the screen keeps the pace by itself, after a pause and for a new limit.
    due = whole(step / one) || step < one || std::fabs(left) > step ? now + step : due + step;
    return true;
}
void Pace::learn(double now) {
    const double gap = now - called;
    called = now;
    if (gap < .0015 || gap > .07) return;
    gaps[calls++ % gaps.size()] = gap;
    if (calls < gaps.size() || calls % 8) return;
    // While the computer is at work some calls come late. The short gaps are those of the screen, though some browsers
    // tell the time in whole thousandths of a second.
    auto g = gaps;
    std::sort(g.begin(), g.end());
    const double low = g[g.size() / 8];
    double sum = 0;
    size_t n = 0;
    for (double v : g)
        if (v - low <= std::max(low * .3, .0021)) sum += v, n++;
    beat = sum / double(n);
    if (n >= g.size() / 4 && beat < .02) shows = std::max(shows, named(1 / beat));
}

void Dots::want(Wish w) {
    wish = w;
    n = 0;
    if (wish == SHARP) share = std::max(share, std::min(most, 1.f));  // it can be seen at once
}
float Dots::next(double card, double one) {
    // Shares of the time for one picture: what is aimed at, and what is too much. The rest is left for the browser, for
    // views with more to draw, and to keep the phone cool.
    struct Aim {
        double good, much;
        float least;
    };
    static constexpr Aim AIMS[] = {{.68, .84, .72f}, {1.15, 1.4, 1}, {.46, .58, .5f}};
    const Aim& a = AIMS[wish];
    seen[size_t(n++) % seen.size()] = card;
    hot = card > a.much * one && share > a.least;
    if (n < 3) return share;
    double took = card;  // one or two of three may have been late by chance
    for (int k = 2; k < 4; k++) took = std::min(took, seen[size_t(n - k) % seen.size()]);
    // About half of the work with the usual dots does not depend on them.
    const auto with = [](float s) { return 1 + double(s) * s; };
    const double half = took / with(share);
    float least = std::min(a.least, most), to = share;
    // where even these leave few pictures a second there may be fewer still
    if (wish == EVEN && half * with(least) > (share < least ? 1.4 : 1.7) * one) least = .5f;
    if (took > a.much * one && share > least)
        to = std::max(least, std::min(float(std::sqrt(std::max(a.good * one / half - 1, 0.))), share / 1.1f));
    else if (n >= int(seen.size()) && share < most) {
        const float more = std::max(least, std::min(most, share * 1.15f));
        auto s = seen;
        std::sort(s.begin(), s.end());
        if (share < least || s[2] * with(more) / with(share) < a.good * one) to = more;
    }
    to = std::min(to, most);
    if (to != share) n = 0;
    return share = to;
}

}  // namespace vv
