// Makes things in their order on other threads, a few ahead of the one who will need them. In a page that has one
// thread only each is made when it is asked for.
#pragma once
#include "core.h"
#if !VV_ALONE
#include <condition_variable>
#include <map>
#include <mutex>
#include <thread>
#endif

namespace vv {

template <class T>
class Ahead {
public:
    Ahead() = default;
    Ahead(const Ahead&) = delete;
    Ahead& operator=(const Ahead&) = delete;
#if VV_ALONE
    bool has(int) const { return true; }
    void open(int, int, int, const std::function<T(int)>&) {}
    T take(int k, const std::function<T(int)>& make) { return make(k); }
#else
    ~Ahead() { close(); }
    // `threads` of them make the things 0 to n - 1, never more than `lead` before the one that was taken last.
    void open(int n, int threads, int lead, const std::function<T(int)>& make) {
        if (!hands.empty()) return;
        count = n;
        most = lead;
        for (int t = 0; t < threads; t++)
            hands.emplace_back([this, make] {
                std::unique_lock<std::mutex> hold(lock);
                for (;;) {
                    room.wait(hold, [&] { return closed || next >= count || next < taken + most; });
                    if (closed || next >= count) return;
                    const int k = next++;
                    hold.unlock();
                    T t = make(k);
                    hold.lock();
                    made.emplace(k, std::move(t));
                    there.notify_all();
                }
            });
    }
    bool has(int k) {  // it is ready, or nobody makes it ahead
        const std::lock_guard<std::mutex> hold(lock);
        return hands.empty() || k >= count || made.count(k);
    }
    T take(int k, const std::function<T(int)>& make) {
        std::unique_lock<std::mutex> hold(lock);
        if (hands.empty() || k >= count) {
            hold.unlock();
            return make(k);
        }
        there.wait(hold, [&] { return made.count(k) > 0; });
        T t = std::move(made[k]);
        made.erase(k);
        taken = k + 1;
        const bool last = taken >= count;
        hold.unlock();
        room.notify_all();
        if (last) close();
        return t;
    }

private:
    void close() {
        {
            const std::lock_guard<std::mutex> hold(lock);
            closed = true;
        }
        room.notify_all();
        for (auto& t : hands) t.join();
        hands.clear();
    }
    std::mutex lock;
    std::condition_variable room, there;
    std::map<int, T> made;
    std::vector<std::thread> hands;
    int next = 0, taken = 0, count = 0, most = 0;
    bool closed = false;
#endif
};

}  // namespace vv
