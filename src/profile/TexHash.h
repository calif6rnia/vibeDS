// Content hash shared by the core (CapTexture::hash), the pack builder and profile rules.
#pragma once
#include <cstdint>
#include <cstddef>
#include <cstring>
namespace duo {
// FNV-1a style 64-bit over (w, h, 32-bit RGBA words) + final avalanche. RGBA: R low byte, A high byte, 8 bits/channel, straight alpha.
// Texels with a==0 hash as 0 (their colour is meaningless), so ROM-decoded and VRAM-decoded copies always agree.
inline uint64_t texHash(int w, int h, const uint32_t* rgba)
{
    uint64_t x = 0xcbf29ce484222325ull; const uint64_t P = 0x100000001b3ull;
    x = (x ^ (uint32_t)w) * P; x = (x ^ (uint32_t)h) * P;
    const size_t n = (size_t)w * (size_t)h;
    for (size_t i = 0; i < n; i++) { uint32_t c = rgba[i]; if (!(c >> 24)) c = 0; x = (x ^ c) * P; x ^= x >> 29; }
    x ^= x >> 33; x *= 0xff51afd7ed558ccdull; x ^= x >> 33;
    return x ? x : 1;
}
}
