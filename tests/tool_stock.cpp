// Headless play tool on UNMODIFIED melonDS (libcore.a of build-stock, no Duolume emulation code). Build line: tests/e2e/f/E10.check.py
// usage: tool_stock ROM SAV_IN|- STATE_IN|- OUTPREFIX "cmd;cmd"   cmds: w N | k KEYS N | t X Y N | s NAME (picture .ppm) | v NAME (state .mln) | b NAME (.sav, the bytes melonDS writes to disk) | r NAME (main memory)
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <sstream>
#include <string>
#include <vector>
#include "Args.h"
#include "GPU_Soft.h"
#include "NDS.h"
#include "NDSCart.h"
#include "Savestate.h"
#include "core/EmuSession.h"
#include "core/FirmwareSetup.h"
using namespace melonDS;
void duo::EmuSession::onStop() {}
void duo::EmuSession::onSaveWrite(const uint8_t*, uint32_t) {}
bool duo::EmuSession::micSample(int16_t*, int) { return false; }
static std::vector<u8> rd(const char* p) { std::vector<u8> b; if (FILE* f = fopen(p, "rb")) { fseek(f, 0, SEEK_END); b.resize(ftell(f)); fseek(f, 0, SEEK_SET); if (fread(b.data(), 1, b.size(), f) != b.size()) b.clear(); fclose(f); } return b; }
static bool wr(const std::string& p, const void* d, size_t n) { FILE* f = fopen(p.c_str(), "wb"); if (!f) return false; bool ok = fwrite(d, 1, n, f) == n; fclose(f); return ok; }
int main(int c, char** v) {
    if (c < 6) return 2; auto rom = rd(v[1]); if (rom.empty()) return 3;
    NDSArgs a; a.Firmware = duo::makeFirmware(); a.OutputSampleRate = 48000; a.Interpolation = AudioInterpolation::Cosine; if (getenv("NOJIT")) a.JIT = std::nullopt; else a.JIT = JITArgs(); /* devkitPro programs abort under the recompiler */
    auto n = std::make_unique<NDS>(std::move(a), nullptr); { auto r = std::make_unique<SoftRenderer>(*n); RendererSettings s{}; s.ScaleFactor = 1; s.Threaded = true; r->SetRenderSettings(s); n->SetRenderer(std::move(r)); }
    NDSCart::NDSCartArgs ca; if (strcmp(v[2], "-")) { auto s = rd(v[2]); if (s.empty()) return 4; ca.SRAM = std::make_unique<u8[]>(s.size()); memcpy(ca.SRAM.get(), s.data(), s.size()); ca.SRAMLength = (u32)s.size(); }
    n->SetNDSCart(NDSCart::ParseROM(rom.data(), (u32)rom.size(), nullptr, std::move(ca))); n->Reset(); n->SetupDirectBoot("ww.nds"); n->RTC.SetDateTime(2026, 10, 24, 19, 30, 0); n->Start();
    if (strcmp(v[3], "-")) { auto st = rd(v[3]); Savestate s(st.data(), (u32)st.size(), false); if (st.empty() || s.Error || !n->DoSavestate(&s) || s.Error) { printf("STATE REFUSED\n"); return 5; } printf("state accepted version %d.%d\n", SAVESTATE_MAJOR, SAVESTATE_MINOR); }
    int fr = 0; auto run = [&](u32 k, int x, int y, int cnt) { while (cnt-- > 0) { n->SetKeyMask(k); if (x >= 0) n->TouchScreen(x, y); else n->ReleaseScreen(); n->RunFrame(); static s16 junk[8192]; n->SPU.ReadOutput(junk, 4096); fr++; } };
    const char* K = "ABES><UDRLXY"; const std::string pre = v[4]; std::stringstream all(v[5]); std::string one;
    while (std::getline(all, one, ';')) { std::stringstream s(one); std::string o, x; int y = 0, z = 0; s >> o;
        if (o == "w") { s >> y; run(0xFFF, -1, 0, y); }
        else if (o == "k") { s >> x >> y; u32 m = 0xFFF; for (char q : x) if (auto p = strchr(K, q)) m &= ~(1u << (p - K)); run(m, -1, 0, y); run(0xFFF, -1, 0, 4); }
        else if (o == "t") { int px = 0; s >> px >> y >> z; run(0xFFF, px, y, z); run(0xFFF, -1, 0, 6); }
        else if (o == "s") { s >> x; void *t, *b; n->GPU.GetFramebuffers(&t, &b); std::string p = "P6\n256 384\n255\n"; for (void* q : {t, b}) for (int i = 0; i < 49152; i++) { u32 w = ((u32*)q)[i]; p += char(w >> 16); p += char(w >> 8); p += char(w); } wr(pre + x + ".ppm", p.data(), p.size()); }
        else if (o == "v") { s >> x; Savestate q; n->DoSavestate(&q); wr(pre + x + ".mln", q.Buffer(), q.Length()); }
        else if (o == "b") { s >> x; wr(pre + x + ".sav", n->GetNDSSave(), n->GetNDSSaveLength()); }
        else if (o == "r") { s >> x; wr(pre + x + ".ram", n->MainRAM, n->MainRAMMask + 1); } }
    printf("%d frames, save %u bytes\n", fr, n->GetNDSSaveLength()); return 0;
}
