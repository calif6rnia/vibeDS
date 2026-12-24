// LINK: core shared
// Is load + N frames independent of what ran before the load? Prints differing savestate sections. usage: tool_reload <rom copy> <state>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include "core/EmuSession.h"
using namespace duo;
int main(int c, char** v) {
    EmuSession e; if (getenv("NOJIT")) { Settings q; q.emu_jit = false; q.emu_wide_cull = false; e.setSettings(q); } e.setPersistSaves(false); e.setRtc(2006, 6, 15, 10, 0, 0); std::string err; if (!e.load(v[1], "", nullptr, &err)) return 1;
    std::ifstream f(v[2], std::ios::binary); std::vector<char> b((std::istreambuf_iterator<char>(f)), {}); int bad = 0;
    for (int n : {0, 1, 2, 30}) for (int pre : {0, 1, 7, 24, 61}) { static std::vector<uint8_t> ref; for (int i = 0; i < pre; i++) { InputFrame k; k.keys = 0xFFF & ~(pre * 37u + i * 11u); k.touching = i & 4; k.x = i * 7; k.y = 90; e.runFrame(k); }
        e.loadState((uint8_t*)b.data(), b.size(), &err); for (int i = 0; i < n; i++) e.runFrame({}); std::vector<uint8_t> s; e.saveState(s); if (pre == 0) { ref = s; continue; }
        if (s != ref) { bad++; printf("after load + %d frames, history of %d frames:", n, pre); for (size_t o = 16; o + 16 <= s.size();) { uint32_t l; memcpy(&l, &s[o + 4], 4); if (l < 16 || l > s.size() - o) break; int d = 0; size_t first = 0; for (size_t i = 0; i < l; i++) if (s[o + i] != ref[o + i]) { if (!d) first = i; d++; if (getenv("V")) printf(" [%x]%02x/%02x", (unsigned)(i - 20 + 0x02000000), ref[o + i], s[o + i]); } if (d) printf(" %.4s %d bytes from +%zu", (char*)&s[o], d, first); o += l; } printf("\n"); } }
    // a state taken in the middle of play must continue exactly like the original run
    for (int cut : {1, 13, 50, 111, 222}) { auto in = [](int i) { InputFrame k; if (i % 60 < 30) k.keys &= ~(1u << (4 + i / 60 % 4)); return k; }; e.loadState((uint8_t*)b.data(), b.size(), &err); for (int i = 0; i < cut; i++) e.runFrame(in(i)); std::vector<uint8_t> m; e.saveState(m); for (int i = cut; i < cut + 200; i++) e.runFrame(in(i), i % 3); uint64_t h = e.stateHash();
        e.runFrame({}); e.runFrame({}); e.loadState(m.data(), m.size(), &err); for (int i = cut; i < cut + 200; i++) e.runFrame(in(i)); bool ok = h == e.stateHash(); printf("cut at %d: original == reloaded after 200 frames: %s\n", cut, ok ? "yes" : "NO"); bad += !ok; }
    printf("%s\n", bad ? "FAILED" : "PASS load is independent of history"); return bad != 0;
}
