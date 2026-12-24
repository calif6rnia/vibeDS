// LINK: core shared
// Which code reads the town's 64x64 item grid, and which window of tiles? Interpreter with observed bus reads. usage: tool_trace <rom> <state> <sav> [frames]
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <set>
#include <vector>
#include "Args.h"
#include "GPU_Soft.h"
#include "NDS.h"
#include "NDSCart.h"
#include "Savestate.h"
#include "core/EmuSession.h"
#include "core/FirmwareSetup.h"
using namespace melonDS;
struct Acc { std::set<uint32_t> t; long n = 0; };
struct Spy : NDS { using NDS::NDS; uint32_t lo = 0, hi = 0; std::map<uint32_t, Acc> m; bool on = false;
    void note(u32 a) { a = 0x02000000 | (a & 0x3FFFFF); if (on && a >= lo && a < hi && (a, true)) { auto& x = m[ARM9.R[15]]; x.n++; x.t.insert((a - lo) / 2); auto& y = m[0x80000000 | ARM9.R[14]]; y.n++; y.t.insert((a - lo) / 2); } }
    u16 ARM9Read16(u32 a) override { if ((a >> 24) == 2) note(a); return NDS::ARM9Read16(a); }
    u32 ARM9Read32(u32 a) override { if ((a >> 24) == 2) note(a); return NDS::ARM9Read32(a); } };
static std::vector<uint8_t> rd(const char* p) { std::ifstream f(p, std::ios::binary); return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), {}); }
int main(int c, char** v) {
    auto rom = rd(v[1]), st = rd(v[2]), sv = rd(v[3]); NDSArgs a; a.Firmware = duo::makeFirmware(); a.JIT = std::nullopt; auto n = std::make_unique<Spy>(std::move(a), nullptr);
    { duo::EmuSession keep; } // links the platform layer
    { auto r = std::make_unique<SoftRenderer>(*n); RendererSettings rs{}; rs.ScaleFactor = 1; rs.Threaded = true; r->SetRenderSettings(rs); n->SetRenderer(std::move(r)); }
    n->SetNDSCart(NDSCart::ParseROM(rom.data(), (u32)rom.size(), nullptr, NDSCart::NDSCartArgs{})); n->Reset(); n->SetupDirectBoot("ww.nds"); n->Start();
    Savestate s(st.data(), (u32)st.size(), false); if (!n->DoSavestate(&s) || s.Error) return printf("state\n"), 1;
    // locate the RAM copy of the save's item grid: score 0x2000 byte windows by matching 64-byte pieces
    uint32_t best = 0; int bs = 0; const uint8_t* R = n->MainRAM; const uint32_t G = 0xC354;
    for (uint32_t o = 0; o + 0x2000 <= 0x400000; o += 2) { int k = 0; for (int i = 0; i < 0x2000 && k * 4 >= i / 512 - 4; i += 128) k += !memcmp(R + o + i, sv.data() + G + i, 32); if (k > bs) { bs = k; best = o; } }
    printf("item grid in RAM at 0x%08x, %d of 64 pieces match\n", 0x02000000 + best, bs);
    if (c > 5) { best = strtoul(v[5], 0, 16) & 0x3FFFFF; } n->lo = 0x02000000 + best; n->hi = n->lo + 0x2000; n->on = true;
    int N = c > 4 ? atoi(v[4]) : 3; for (int i = 0; i < N; i++) { n->SetKeyMask(0xFFF); n->RunFrame(); static s16 j[8192]; n->SPU.ReadOutput(j, 4096); }
    for (auto& [pc, x] : n->m) { int x0 = 99, x1 = -1, y0 = 99, y1 = -1; for (auto t : x.t) { int ac = t / 256, tx = (ac % 4) * 16 + t % 16, ty = (ac / 4) * 16 + (t / 16) % 16; x0 = std::min(x0, tx); x1 = std::max(x1, tx); y0 = std::min(y0, ty); y1 = std::max(y1, ty); } printf("%s %08x reads %ld tiles %zu x %d..%d y %d..%d\n", pc >> 31 ? "LR" : "PC", pc & 0x7FFFFFFF, x.n, x.t.size(), x0, x1, y0, y1); }
    FILE* f = fopen("build-core/dis/ram.bin", "wb"); fwrite(R, 1, 0x400000, f); fclose(f); f = fopen("build-core/dis/itcm.bin", "wb"); fwrite(n->ARM9.ITCM, 1, 0x8000, f); fclose(f);
}
