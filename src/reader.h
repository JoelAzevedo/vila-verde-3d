// Takes the numbers out of the files that the tools in tools/ write.
#pragma once
#include "osm.h"

namespace vv {

struct Reader {
    const std::string& s;
    size_t at = 0;
    bool ok = true;
    template <class T>
    T one() {
        T v{};
        some(&v, sizeof v);
        return v;
    }
    void some(void* to, size_t n) {
        if (at + n > s.size()) ok = false;
        if (!ok) return;
        std::memcpy(to, s.data() + at, n);
        at += n;
    }
    // Columns of whole numbers, kept as the steps from row to row: all low bytes, then all high ones.
    template <class T>
    void columns(size_t rows, size_t n, size_t bytes, T put) {
        const size_t all = rows * n;
        if (at + all * bytes > s.size()) ok = false;
        if (!ok) return;
        const uint8_t* q = reinterpret_cast<const uint8_t*>(s.data()) + at;
        for (size_t c = 0; c < n; c++) {
            uint32_t v = 0;
            for (size_t r = 0; r < rows; r++) {
                const size_t k = c * rows + r;
                v += q[k] + (bytes > 1 ? uint32_t(q[all + k]) << 8 : 0);
                put(r, c, v);
            }
        }
        at += all * bytes;
    }
};

}  // namespace vv
