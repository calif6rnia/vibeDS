// melonDS writes its geometry FIFOs as raw structs whose 3 padding bytes per entry are uninitialised, so two identical runs produce
// different state files. Zeroing the padding (never read back as data) makes states and hashes reproducible across processes.
#pragma once
#include <cstdint>
#include <cstring>
namespace duo {
inline void canonicalizeState(uint8_t* b, size_t n) {
    for (size_t o = 16; o + 16 <= n;) {
        uint32_t len; memcpy(&len, b + o + 4, 4); if (len < 16 || len > n - o) return;
        if (!memcmp(b + o, "GP3D", 4)) {
            size_t p = o + 16;
            for (int cnt : {256, 4}) { p += 12; for (int i = 0; i < cnt; i++, p += 8) if (p + 8 <= n) memset(b + p + 5, 0, 3); }
            return;
        }
        o += len;
    }
}
}
