// Where `new` gets its room in the browser. The store that comes with the compiler has one lock for everything, and a
// town is made of millions of small pieces: with eight threads they stood in line for it most of the time. Here each
// thread keeps pieces of its own, sorted by size, and only swaps whole bundles of them with the others.
#ifdef __EMSCRIPTEN__
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <new>
#ifdef __EMSCRIPTEN_PTHREADS__
#include <mutex>
#endif

namespace {
constexpr unsigned PAGE = 65536;  // bytes with pieces of one size
constexpr unsigned MOST = 8192;   // larger ones come from malloc
constexpr int KINDS = 32;         // of sizes: 16, 32, 48 … 128, then four for each doubling
constexpr unsigned sizeOf(int k) {
    return k < 8 ? 16u * unsigned(k + 1) : unsigned(5 + (k - 8) % 4) << (5 + (k - 8) / 4);
}
inline int kindOf(size_t n) {
    if (n <= 128) return n ? int(n - 1) >> 4 : 0;
    const unsigned m = unsigned(n - 1), top = 31u - unsigned(__builtin_clz(m));
    return int(8 + 4 * (top - 7) + (m >> (top - 2) & 3));
}
struct Table {
    unsigned short size[KINDS] = {}, bundle[KINDS] = {};  // of a piece; how many travel together
    constexpr Table() {
        for (int k = 0; k < KINDS; k++) {
            size[k] = (unsigned short)(sizeOf(k));
            const unsigned n = 16384 / sizeOf(k);
            bundle[k] = (unsigned short)(n > 256 ? 256 : n < 4 ? 4 : n);
        }
    }
};
constexpr Table T;
static_assert(sizeOf(KINDS - 1) == MOST, "the last size");

struct Piece {
    Piece *next, *more;  // in its bundle; the next bundle
};
struct Own {
    Piece *now[KINDS], *spare[KINDS];  // the bundle in use, and a whole one
    int have[KINDS];                   // about so many are in the first
    char *at[KINDS], *end[KINDS];      // the part of a page that nobody has used yet
};
#ifdef __EMSCRIPTEN_PTHREADS__
thread_local Own own;
std::mutex lock;  // for what follows
struct Hold {
    Hold() { lock.lock(); }
    ~Hold() { lock.unlock(); }
};
#else
Own own;
struct Hold {
    Hold() {}
};
#endif
Piece* bundles[KINDS];
char *fresh, *freshEnd;
unsigned char kinds[65536];  // of each page, plus 1. 0: not from here

void give(int k, Piece* p) {
    const Hold hold;
    p->more = bundles[k];
    bundles[k] = p;
}
#ifdef __EMSCRIPTEN_PTHREADS__
struct Leaving {  // a thread that ends leaves everything to the others
    bool here = false;
    ~Leaving() {
        Own& o = own;
        for (int k = 0; k < KINDS; k++) {
            for (; o.at[k] < o.end[k]; o.at[k] += T.size[k]) {
                Piece* p = reinterpret_cast<Piece*>(o.at[k]);
                p->next = o.now[k];
                o.now[k] = p;
            }
            if (o.now[k]) give(k, o.now[k]);
            if (o.spare[k]) give(k, o.spare[k]);
            o.now[k] = o.spare[k] = nullptr;
        }
    }
};
thread_local Leaving leaving;
#endif

__attribute__((noinline)) void* another(Own& o, int k) {
    Piece* p = o.spare[k];
    o.spare[k] = nullptr;
    if (!p && o.at[k] < o.end[k]) {
        void* a = o.at[k];
        o.at[k] += T.size[k];
        return a;
    }
    if (!p) {
#ifdef __EMSCRIPTEN_PTHREADS__
        leaving.here = true;
#endif
        const Hold hold;
        p = bundles[k];
        if (p) {
            bundles[k] = p->more;
        } else {
            if (fresh == freshEnd) {
                fresh = static_cast<char*>(aligned_alloc(PAGE, 16 * PAGE));
                if (!fresh) std::abort();
                freshEnd = fresh + 16 * PAGE;
            }
            kinds[reinterpret_cast<uintptr_t>(fresh) / PAGE] = (unsigned char)(k + 1);
            o.at[k] = fresh + T.size[k];
            o.end[k] = fresh + PAGE / T.size[k] * T.size[k];
            fresh += PAGE;
            return o.at[k] - T.size[k];
        }
    }
    o.now[k] = p->next;
    o.have[k] = T.bundle[k] - 1;
    return p;
}
__attribute__((noinline)) void whole(Own& o, int k) {
    if (o.spare[k]) give(k, o.spare[k]);
    o.spare[k] = o.now[k];
    o.now[k] = nullptr;
    o.have[k] = 0;
}
}  // namespace

void* operator new(size_t n) {
    if (n > MOST) {
        void* p = std::malloc(n);
        if (!p) std::abort();
        return p;
    }
    const int k = kindOf(n);
    Own& o = own;
    Piece* p = o.now[k];
    if (!p) return another(o, k);
    o.now[k] = p->next;
    o.have[k]--;
    return p;
}
void operator delete(void* a) noexcept {
    const int k = int(kinds[reinterpret_cast<uintptr_t>(a) / PAGE]) - 1;
    if (k < 0) {
        std::free(a);
        return;
    }
    Own& o = own;
    Piece* p = static_cast<Piece*>(a);
    p->next = o.now[k];
    o.now[k] = p;
    if (++o.have[k] >= T.bundle[k]) whole(o, k);
}
#endif
