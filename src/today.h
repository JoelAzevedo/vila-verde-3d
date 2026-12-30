// The clock of the model. It opens on today's date in Vila Verde. By day it shows the hour that it is there and goes on with it.
// In the dark it opens in the last warm light of the same day, so that nobody's first look is a black town; "Now" shows the night.
#pragma once

namespace vv {

struct Env;

struct Moment {
    int year = 2026, month = 6, day = 13;
    float hours = 10.6f;
};
Moment momentAt(long long utc);  // what the clocks of Portugal show, so many seconds after the beginning of 1970
Moment moment();                 // what they show now

class Today {
public:
    void arrive(Env& e);            // the model opens
    void now(Env& e);               // the present day and hour, from here on
    void step(Env& e) const;        // with every picture: the hour moves on
    void leave() { live = false; }  // somebody has chosen another hour
    bool live = false;
};

}  // namespace vv
