// LINK: replay core render fx scene profile input shared library
// Runs a clip several times in fresh sessions and reports the first differing savestate section. usage: tool_replaydiff <clip> <rom> [jit 0/1] [runs]
#include <cstdio>
#include <cstring>
#include "replay/ReplayPlayer.h"
#include "NDS.h"
#include "Savestate.h"
#include "core/StateCanon.h"
using namespace duo;
int main(int c, char** v) {
    ReplayClip clip; QString e; if (c < 3 || !ReplayFile::load(v[1], clip, &e)) { printf("%s\n", qPrintable(e)); return 2; }
    if (c > 3) clip.flags.jit = atoi(v[3]); int runs = c > 4 ? atoi(v[4]) : 4; Settings s; std::vector<uint64_t> ref; std::vector<std::vector<uint8_t>> st;
    for (int r = 0; r < runs; r++) {
        if (r == runs - 1) {      // random jumps like the player, compared with the reference states
            auto emu = openReplaySession(clip, v[2], s, &e); KeyframeCache keys; int n = 0, bad = 0; unsigned seed = 5; auto rnd = [&] { seed = seed * 1103515245 + 12345; return (seed >> 16) & 0x7fff; };
            for (int i = 0; i < 60; i++) {
                int to = i % 2 ? int(rnd() % clip.frameCount) + 1 : int(rnd() % (clip.frameCount / 60) + 1) * 60, at, was = n, from = std::max(0, to - 9); auto* k = keys.best(from, &at); bool load = to < n || at > n;
                if (load) { std::string x; auto& q = k ? *k : clip.state; replayLoad(*emu, q, at, &x); n = at; }
                while (n < to) { emu->runFrame(clip.inputs[size_t(n)], n >= from); n++; replaySync(*emu, n); if (keys.wants(n)) { std::vector<uint8_t> q; replaySave(*emu, q); keys.add(n, std::move(q)); } }
                if (to % 60) { emu->stateHash(); continue; }
                std::vector<uint8_t> b; { melonDS::Savestate q; emu->nds()->DoSavestate(&q); auto* x = (const uint8_t*)q.Buffer(); b.assign(x, x + q.Length()); duo::canonicalizeState(b.data(), b.size()); }
                auto& a = st[size_t(to / 60 - 1)]; if (a == b) { printf("jump %d: %d -> %d ok (load %d)\n", i, was, to, load); continue; } bad++; if (bad <= 6) { size_t o = 16 + 2082589 - 32; printf("  ref"); for (int q = 0; q < 64; q++) printf(" %02x", a[o + q]); printf("\n  got"); for (int q = 0; q < 64; q++) printf(" %02x", b[o + q]); puts(""); } printf("jump %d: %d -> %d (loaded %d at %d)\n", i, was, to, load, load ? at : -1);
                size_t p = 16; while (p + 16 <= a.size()) { uint32_t len; memcpy(&len, &a[p + 4], 4); size_t d = 0, f = 0; for (size_t j = p + 16; j < std::min(p + len, a.size()); j++) if (a[j] != b[j]) { if (!d) f = j - p; d++; } if (d) printf("   %.4s len %u: %zu bytes differ, first at %zu (%02x %02x)\n", (char*)&a[p], len, d, f, a[p + f], b[p + f]); if (!len) break; p += len; }
            }
            printf("jumps: %d of 30 differ\n", bad); return bad != 0;
        }
        auto emu = openReplaySession(clip, v[2], s, &e); if (!emu) { printf("%s\n", qPrintable(e)); return 2; } int bad = 0; if (r == 1) { std::string x; emu->reset(); for (int i = 0; i < 900; i++) emu->runFrame(clip.inputs[size_t(i % clip.frameCount)], false); replayLoad(*emu, clip.state, 0, &x); }
        for (int n = 1; n <= clip.frameCount; n++) {
            emu->runFrame(clip.inputs[size_t(n - 1)], r == 1 || (r == 3 && n % 60 > 50) || (r == 6 && n % 60 > 50)); replaySync(*emu, n);
            if ((r == 2 || r == 6) && n % 37 == 5) emu->stateHash();
            if ((r == 5 || r == 6) && n % 120 == 0) { std::vector<uint8_t> q; emu->saveState(q); if (n % 240 == 0) { std::string x; emu->loadState(q.data(), q.size(), &x); } }
            if (n % 60) continue;
            std::vector<uint8_t> b; { melonDS::Savestate q; emu->nds()->DoSavestate(&q); auto* x = (const uint8_t*)q.Buffer(); b.assign(x, x + q.Length()); duo::canonicalizeState(b.data(), b.size()); }
            uint64_t h = emu->stateHash(); if (h != clip.hashes[size_t(n / 60 - 1)]) printf("run %d frame %d: hash differs from the recording\n", r, n); size_t k = size_t(n / 60 - 1); if (r == 0) { st.push_back(b); continue; }
            auto& a = st[k]; if (a == b) continue;
            if (++bad > 3) continue; printf("run %d frame %d: size %zu/%zu\n", r, n, a.size(), b.size());
            size_t p = 16; while (p + 16 <= a.size()) { uint32_t len; memcpy(&len, &a[p + 4], 4); size_t d = 0, f = 0; for (size_t i = p + 16; i < std::min(p + len, a.size()); i++) if (a[i] != b[i]) { if (!d) f = i - p; d++; } if (d) printf("   %.4s len %u: %zu bytes differ, first at %zu (%02x %02x)\n", (char*)&a[p], len, d, f, a[p + f], b[p + f]); if (!len) break; p += len; }
        }
        printf("run %d: %d differences\n", r, bad);
    }
}
