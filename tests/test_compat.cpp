// LINK: core shared
// Same scenario on unmodified melonDS (-DSTOCK, linked to build-stock/src/libcore.a) and on Duolume's core. Outputs must match line by line.
// usage: test_compat <rom copy> <frames> <state out> [state to load first]      Build of the stock variant: tests/build_stock_compat.sh
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <vector>
#include "core/EmuSession.h"
#include "core/FirmwareSetup.h"
#include "core/StateCanon.h"
using namespace duo;
static uint64_t fnv(const void* p, size_t n, uint64_t h = 0xcbf29ce484222325ull) { auto b = (const uint8_t*)p; for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 0x100000001b3ull; return h; }
static std::vector<uint8_t> rd(const char* p) { std::vector<uint8_t> b; if (FILE* f = fopen(p, "rb")) { fseek(f, 0, SEEK_END); b.resize(ftell(f)); fseek(f, 0, SEEK_SET); if (fread(b.data(), 1, b.size(), f) != b.size()) b.clear(); fclose(f); } return b; }
static void in(int f, uint32_t& k, bool& t) { int s = f % 120; k = 0xFFF; t = false; if (f > 300 && s < 8) k &= ~1u; else if (f > 300 && s >= 40 && s < 48) k &= ~8u; else if (f > 300 && s >= 80 && s < 88) t = true; }
#ifdef STOCK
#include "Args.h"
#include "GPU_Soft.h"
#include "NDS.h"
#include "NDSCart.h"
#include "Savestate.h"
using namespace melonDS;
void EmuSession::onStop() {}
void EmuSession::onSaveWrite(const uint8_t*, uint32_t) {}
void EmuSession::onGbaSaveWrite(const uint8_t*, uint32_t, uint32_t, uint32_t) {}
void EmuSession::onRumblePak() {}
bool EmuSession::micSample(int16_t*, int) { return false; }
#endif
int main(int argc, char** argv) {
    if (argc < 4) return 2;
    const int N = atoi(argv[2]); std::vector<uint8_t> st = argc > 4 ? rd(argv[4]) : std::vector<uint8_t>();
#ifdef STOCK
    auto rom = rd(argv[1]); NDSArgs a; a.Firmware = makeFirmware(); a.OutputSampleRate = 48000; a.Interpolation = AudioInterpolation::Cosine; a.JIT = JITArgs();
    auto n = std::make_unique<NDS>(std::move(a), nullptr); { auto r = std::make_unique<SoftRenderer>(*n); RendererSettings rs{}; rs.ScaleFactor = 1; rs.Threaded = true; r->SetRenderSettings(rs); n->SetRenderer(std::move(r)); }
    n->SetNDSCart(NDSCart::ParseROM(rom.data(), (u32)rom.size(), nullptr, NDSCart::NDSCartArgs{})); n->Reset(); n->SetupDirectBoot("ww.nds"); n->RTC.SetDateTime(2006, 6, 15, 10, 0, 0); n->Start();
    if (!st.empty()) { Savestate s(st.data(), (u32)st.size(), false); if (!n->DoSavestate(&s) || s.Error) { printf("state load failed\n"); return 1; } printf("state loaded\n"); }
#else
    EmuSession e; e.setPersistSaves(false); e.setRtc(2006, 6, 15, 10, 0, 0); std::string err; if (!e.load(argv[1], "", nullptr, &err)) { printf("%s\n", err.c_str()); return 1; }
    if (!st.empty()) { if (!e.loadState(st.data(), st.size(), &err)) { printf("state load failed\n"); return 1; } printf("state loaded\n"); }
#endif
    uint64_t pic = 0; std::vector<uint32_t> px(256 * 384);
    for (int f = 0; f < N; f++) {
        uint32_t k; bool t; in(f + (st.empty() ? 0 : 1000), k, t);
#ifdef STOCK
        n->SetKeyMask(k); if (t) n->TouchScreen(128, 96); else n->ReleaseScreen(); n->RunFrame(); static int16_t junk[8192]; n->SPU.ReadOutput(junk, 4096);
        void *a, *b; n->GPU.GetFramebuffers(&a, &b); memcpy(px.data(), a, 196608); memcpy(px.data() + 49152, b, 196608);
        for (auto& v : px) v = 0xFF000000 | ((v & 255) << 16) | (v & 0xFF00) | ((v >> 16) & 255);
#else
        InputFrame i; i.keys = k; i.touching = t; i.x = 128; i.y = 96; auto p = e.runFrame(i); memcpy(px.data(), p->top.final.data(), 196608); memcpy(px.data() + 49152, p->bottom.final.data(), 196608);
#endif
        pic = fnv(px.data(), px.size() * 4, pic ^ 0x9E3779B97F4A7C15ull);
        if (f % 200 == 199) printf("frame %d pictures %016llx\n", f + 1, (unsigned long long)pic);
    }
    std::vector<uint8_t> out;
#ifdef STOCK
    Savestate s; n->DoSavestate(&s); out.assign((uint8_t*)s.Buffer(), (uint8_t*)s.Buffer() + s.Length());
#else
    e.saveState(out);
    if (out.size() > 128 && !memcmp(&out[out.size() - 112], "DUOX", 4)) { // compare the melonDS part; argv[3].duo keeps the complete file
        FILE* q = fopen((std::string(argv[3]) + ".duo").c_str(), "wb"); if (q) { fwrite(out.data(), 1, out.size(), q); fclose(q); }
        out.resize(out.size() - 112); uint32_t n = (uint32_t)out.size(); memcpy(&out[8], &n, 4); }
#endif
    canonicalizeState(out.data(), out.size()); // uninitialised FIFO padding differs between two runs of stock melonDS as well
    printf("state %zu bytes %016llx\n", out.size(), (unsigned long long)fnv(out.data(), out.size()));
    FILE* f = fopen(argv[3], "wb"); if (f) { fwrite(out.data(), 1, out.size(), f); fclose(f); }
    return 0;
}
