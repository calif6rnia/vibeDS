#include "TextureDecode.h"
#include <cstring>
#include "NDS.h"
#include "GPU.h"
#include "profile/TexHash.h"
using namespace melonDS;
namespace duo {
uint64_t hashBytes(const void* data, size_t n, uint64_t h) {
    auto mix = [](uint64_t x) { x ^= x >> 32; x *= 0xd6e8feb86659fd93ull; x ^= x >> 29; return x; };
    const uint8_t* p = (const uint8_t*)data; h ^= 0x9E3779B97F4A7C15ull + n * 0xff51afd7ed558ccdull;
    uint64_t a = h, b = h ^ 0x1234567890abcdefull, v[2];
    while (n >= 16) { memcpy(v, p, 16); a = (a ^ v[0]) * 0x9FB21C651E98DF25ull; a ^= a >> 35; b = (b ^ v[1]) * 0xA24BAED4963EE407ull; b ^= b >> 33; p += 16; n -= 16; }
    v[0] = v[1] = 0; memcpy(v, p, n);
    return mix((a ^ v[0]) * 0x9FB21C651E98DF25ull ^ mix(b ^ v[1]));
}
static inline uint32_t col(uint16_t c, uint32_t a) {
    auto e = [](uint32_t v) { v = v ? v * 2 + 1 : 0; return (v << 2) | (v >> 4); };
    return e(c & 31) | (e((c >> 5) & 31) << 8) | (e((c >> 10) & 31) << 16) | (a << 24);
}
void TextureDecoder::decodeScene(CapScene& s, GPU& gpu) {
    tick_++;
    std::unordered_map<uint64_t, int> local;
    const uint8_t* V = gpu.VRAMFlat_Texture; const uint8_t* P = gpu.VRAMFlat_TexPal;
    constexpr uint32_t VM = 0x7FFFF, PM = 0x1FFFF;
    auto rd = [&](uint32_t a, size_t n, uint64_t h) { a &= VM; size_t k = std::min<size_t>(n, VM + 1 - a); h = hashBytes(V + a, k, h); return k < n ? hashBytes(V, n - k, h) : h; };
    auto rdp = [&](uint32_t a, size_t n, uint64_t h) { a &= PM; size_t k = std::min<size_t>(n, PM + 1 - a); h = hashBytes(P + a, k, h); return k < n ? hashBytes(P, n - k, h) : h; };
    auto pal = [&](uint32_t a) { uint16_t v; memcpy(&v, P + (a & PM & ~1u), 2); return v; };
    for (auto& poly : s.polygons) {
        const uint32_t tp = poly.texParam, fmt = (tp >> 26) & 7;
        if (!fmt) { poly.texture = -1; continue; }
        const uint64_t lk = ((uint64_t)(tp & 0x3FF0FFFF) << 32) | (poly.texPalette & 0x1FFF);
        if (auto it = local.find(lk); it != local.end()) { poly.texture = it->second; continue; }
        const int w = 8 << ((tp >> 20) & 7), h = 8 << ((tp >> 23) & 7); const uint32_t n = w * h;
        const uint32_t addr = (tp & 0xFFFF) << 3, pb = (poly.texPalette & 0x1FFF) << (fmt == 2 ? 3 : 4); const bool c0 = tp & (1u << 29);
        uint32_t aux = 0x20000 + ((addr & 0x1FFFC) >> 1); if (addr >= 0x40000) aux += 0x10000;
        static const int bpp[8] = {0, 8, 2, 4, 8, 2, 8, 16}, pc[8] = {0, 32, 4, 16, 256, 0, 8, 0};
        uint64_t key = rd(addr, n * bpp[fmt] / 8, fmt | (c0 && fmt >= 2 && fmt <= 4 ? 8 : 0) | (uint64_t)w << 8 | (uint64_t)h << 24);
        if (pc[fmt]) key = rdp(pb, pc[fmt] * 2, key);
        if (fmt == 5) { key = rd(aux, n / 8, key);
            for (uint32_t b = 0; b < n / 16; b++) { uint16_t ax; memcpy(&ax, V + ((aux + b * 2) & VM), 2); uint64_t q = 0; uint32_t pa = pb + (ax & 0x3FFF) * 4; for (int k = 0; k < 4; k++) q |= (uint64_t)pal(pa + k * 2) << (k * 16); key = (key ^ q) * 0x9FB21C651E98DF25ull; key ^= key >> 31; } }
        auto& e = cache_[key];
        if (!e.tex) {
            auto t = std::make_shared<CapTexture>(); t->w = w; t->h = h; t->rgba.resize(n); uint32_t* o = t->rgba.data();
            switch (fmt) {
            case 1: for (uint32_t i = 0; i < n; i++) { uint8_t v = V[(addr + i) & VM]; uint32_t a = v >> 5; a = a * 4 + a / 2; o[i] = col(pal(pb + (v & 31) * 2), a * 255 / 31); } break;
            case 6: for (uint32_t i = 0; i < n; i++) { uint8_t v = V[(addr + i) & VM]; uint32_t a = v >> 3; o[i] = col(pal(pb + (v & 7) * 2), a * 255 / 31); } break;
            case 2: case 3: case 4: { int b = bpp[fmt], per = 8 / b, m = (1 << b) - 1;
                for (uint32_t i = 0; i < n; i++) { uint32_t v = (V[(addr + i / per) & VM] >> ((i % per) * b)) & m; o[i] = col(pal(pb + v * 2), (c0 && !v) ? 0 : 255); } } break;
            case 5: for (int by = 0; by < h / 4; by++) for (int bx = 0; bx < w / 4; bx++) {
                uint32_t bi = bx + by * (w / 4), data; uint16_t ax; memcpy(&data, V + ((addr + bi * 4) & VM & ~3u), 4); memcpy(&ax, V + ((aux + bi * 2) & VM & ~1u), 2);
                uint32_t pa = pb + (ax & 0x3FFF) * 4; uint16_t c[4] = {pal(pa), pal(pa + 2), pal(pa + 4), pal(pa + 6)}; uint32_t al[4] = {255, 255, 255, 255};
                auto lerp = [&](int x, int y, int sh) { uint32_t r = ((c[0] & 31) * x + (c[1] & 31) * y) >> sh, g = (((c[0] >> 5) & 31) * x + ((c[1] >> 5) & 31) * y) >> sh, b = (((c[0] >> 10) & 31) * x + ((c[1] >> 10) & 31) * y) >> sh; return (uint16_t)(r | g << 5 | b << 10); };
                switch (ax >> 14) { case 0: al[3] = 0; break; case 1: c[2] = lerp(1, 1, 1); al[3] = 0; break; case 2: break; case 3: { uint16_t c2 = lerp(5, 3, 3), c3 = lerp(3, 5, 3); c[2] = c2; c[3] = c3; } break; }
                if (!al[3]) c[3] = 0;
                for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) { int v = (data >> (2 * (i + j * 4))) & 3; o[(by * 4 + j) * w + bx * 4 + i] = col(c[v], al[v]); } } break;
            case 7: for (uint32_t i = 0; i < n; i++) { uint16_t v; memcpy(&v, V + ((addr + i * 2) & VM), 2); o[i] = col(v, v & 0x8000 ? 255 : 0); } break;
            }
            for (uint32_t i = 0; i < n; i++) { uint32_t a = o[i] >> 24; if (a < 255) { t->hasAlpha = true; if (a) t->translucent = true; } }
            t->hash = texHash(w, h, o);
            e.tex = t;
        }
        e.used = tick_;
        int idx = -1; for (size_t k = 0; k < s.textures.size(); k++) if (s.textures[k] == e.tex) { idx = (int)k; break; }
        if (idx < 0) { idx = (int)s.textures.size(); s.textures.push_back(e.tex); }
        local[lk] = idx; poly.texture = idx;
    }
    if (cache_.size() > 3000) for (auto it = cache_.begin(); it != cache_.end();) it = it->second.used + 600 < tick_ ? cache_.erase(it) : std::next(it);
}
}
