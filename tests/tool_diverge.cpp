// LINK: core shared
// Finds the first IO/memory access that differs between two loads of the same state with different histories (interpreter).
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <memory>
#include <vector>
#include "Args.h"
#include "GPU_Soft.h"
#include "NDS.h"
#include "NDSCart.h"
#include "Savestate.h"
#include "core/EmuSession.h"
#include "core/FirmwareSetup.h"
using namespace melonDS;
struct Ev { uint32_t kind, addr, val, pc; uint64_t ts; };
struct Spy : NDS { using NDS::NDS; std::vector<Ev> ev; std::vector<Ev> w; bool on = false; uint32_t wlo = 0x021FC700, whi = 0x021FC720;
    template<class T> T io(int k, u32 a, T v) { if (on && (a >> 24) == 4) ev.push_back({(uint32_t)k, a, (uint32_t)v, k < 3 ? ARM9.R[15] : ARM7.R[15], k < 3 ? ARM9Timestamp : ARM7Timestamp}); return v; }
    void ww(int k, u32 a, u32 v) { u32 m = 0x02000000 | (a & 0x3FFFFF); if (on && (a >> 24) == 2 && m >= wlo && m < whi) w.push_back({(uint32_t)k, a, v, k < 3 ? ARM9.R[15] : ARM7.R[15], k < 3 ? ARM9Timestamp : ARM7Timestamp}); }
    u8 ARM9Read8(u32 a) override { return io(0, a, NDS::ARM9Read8(a)); } u16 ARM9Read16(u32 a) override { return io(1, a, NDS::ARM9Read16(a)); } u32 ARM9Read32(u32 a) override { return io(2, a, NDS::ARM9Read32(a)); }
    u8 ARM7Read8(u32 a) override { return io(3, a, NDS::ARM7Read8(a)); } u16 ARM7Read16(u32 a) override { return io(4, a, NDS::ARM7Read16(a)); } u32 ARM7Read32(u32 a) override { return io(5, a, NDS::ARM7Read32(a)); }
    void ARM9Write8(u32 a, u8 v) override { ww(0, a, v); NDS::ARM9Write8(a, v); } void ARM9Write16(u32 a, u16 v) override { ww(1, a, v); NDS::ARM9Write16(a, v); } void ARM9Write32(u32 a, u32 v) override { ww(2, a, v); NDS::ARM9Write32(a, v); }
    void ARM7Write8(u32 a, u8 v) override { ww(3, a, v); NDS::ARM7Write8(a, v); } void ARM7Write16(u32 a, u16 v) override { ww(4, a, v); NDS::ARM7Write16(a, v); } void ARM7Write32(u32 a, u32 v) override { ww(5, a, v); NDS::ARM7Write32(a, v); } };
static std::vector<uint8_t> rd(const char* p) { std::ifstream f(p, std::ios::binary); return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), {}); }
int main(int c, char** v) {
    setvbuf(stdout, nullptr, _IONBF, 0); auto rom = rd(v[1]), st = rd(v[2]); NDSArgs a; a.Firmware = duo::makeFirmware(); a.JIT = std::nullopt; auto n = std::make_unique<Spy>(std::move(a), nullptr); { duo::EmuSession keep; }
    n->SetNDSCart(NDSCart::ParseROM(rom.data(), (u32)rom.size(), nullptr, NDSCart::NDSCartArgs{})); n->Reset(); n->SetupDirectBoot("ww.nds"); n->Start(); static s16 j[8192];
    auto run = [&](int k) { for (int i = 0; i < k; i++) { n->SetKeyMask(0xFFF); n->ReleaseScreen(); n->RunFrame(); n->SPU.ReadOutput(j, 4096); } };
    std::vector<Ev> E[4], W[4]; int H[4] = {0, 1, 24, 61}, F = c > 3 ? atoi(v[3]) : 1;
    for (int i = 0; i < 4; i++) { run(H[i]); auto b = st; Savestate s(b.data(), (u32)b.size(), false); n->DoSavestate(&s); n->ev.clear(); n->w.clear(); n->on = true; run(F); n->on = false; E[i] = n->ev; W[i] = n->w; }
    for (int i = 1; i < 4; i++) { size_t k = 0; auto &A = E[0], &B = E[i]; int shown = 0; for (; k < std::min(A.size(), B.size()) && shown < 6; k++) if (A[k].addr != B[k].addr || A[k].val != B[k].val || A[k].ts != B[k].ts) { printf("history %d: access %zu/%zu kind %u addr %08x/%08x val %08x/%08x pc %08x/%08x ts %llu/%llu\n", H[i], k, A.size(), A[k].kind, A[k].addr, B[k].addr, A[k].val, B[k].val, A[k].pc, B[k].pc, (unsigned long long)A[k].ts, (unsigned long long)B[k].ts); shown++; } if (!shown) printf("history %d: %zu io reads identical (%zu)\n", H[i], A.size(), B.size()); }
    for (int i = 0; i < 4; i++) { printf("writes, history %d: %zu\n", H[i], W[i].size()); for (size_t k = 0; k < std::min<size_t>(W[i].size(), 14); k++) printf("   k%u %08x=%08x pc %08x\n", W[i][k].kind, W[i][k].addr, W[i][k].val, W[i][k].pc); }
}
