#include "EmuSession.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <mutex>
#include "Args.h"
#include "CaptureHooks.h"
#include "FirmwareSetup.h"
#include "GBACart.h"
#include "GPU_Soft.h"
#include "NDS.h"
#include "NDSCart.h"
#include "PlatformHost.h"
#include "SPI_Firmware.h"
#include "Savestate.h"
#include "StateCanon.h"
#include "TextureDecode.h"
#include <zlib.h>
using namespace melonDS;
namespace fs = std::filesystem;
namespace duo {
SinkSlot g_sinks[8];
std::atomic<int> g_sinkCount{0};
static std::mutex g_sinkMutex;
static std::atomic<uint64_t> g_generation{1}; // never the same for two sessions: whoever keeps the last picture can tell a new game from the next frame
void registerSink(const void* nds, CaptureSink* c) {
    std::lock_guard l(g_sinkMutex);
    for (auto& s : g_sinks) if (!s.key.load()) { s.sink.store(c); s.key.store(nds); g_sinkCount++; return; }
}
void unregisterSink(const void* nds) {
    std::lock_guard l(g_sinkMutex);
    for (auto& s : g_sinks) if (s.key.load() == nds) { s.key.store(nullptr); s.sink.store(nullptr); g_sinkCount--; }
}
static fs::path u8p(const std::string& s) { return fs::path((const char8_t*)s.c_str()); }
static bool readAll(const fs::path& p, std::vector<uint8_t>& out) {
    FILE* f = _wfopen(p.c_str(), L"rb"); if (!f) return false;
    _fseeki64(f, 0, SEEK_END); auto n = _ftelli64(f); _fseeki64(f, 0, SEEK_SET); out.resize(n > 0 ? n : 0);
    size_t g = out.empty() ? 0 : fread(out.data(), 1, out.size(), f); fclose(f); return g == out.size();
}
static bool writeAtomic(const fs::path& p, const std::vector<uint8_t>& b) {
    fs::path t = p; t += L".tmp"; FILE* f = _wfopen(t.c_str(), L"wb"); if (!f) return false;
    bool ok = fwrite(b.data(), 1, b.size(), f) == b.size(); ok = (fclose(f) == 0) && ok; std::error_code ec;
    if (ok) { fs::rename(t, p, ec); ok = !ec; }
    if (!ok) fs::remove(t, ec);
    return ok;
}
// melonDS leaves the divider and square root registers out of its states although games keep them live across frames (thread switches
// save them). Without them a loaded state depends on what ran before. They travel in one extra section, which stock melonDS skips.
// The same holds for the pending-interrupt flags and the timing values the recompiler reads; states before 24 words lack those.
// Hashes cover the first 12 words only, so clips recorded earlier still check.
// With a card in the GBA slot a section "DUOG" names it exactly (melonDS itself only compares the header); without one nothing is added.
struct CardId { uint32_t kind = 0, crc = 0; char title[12]{}; };
static size_t findSection(const uint8_t* b, size_t n, const char* id, size_t need) { // offset of its data, 0 = not there
    for (size_t o = 16; o + 16 <= n;) { uint32_t len; memcpy(&len, b + o + 4, 4); if (len < 16 || len > n - o) return 0; if (!memcmp(b + o, id, 4)) return len >= 16 + need ? o + 16 : 0; o += len; }
    return 0;
}
struct DuoNDS final : NDS {
    using NDS::NDS;
    CardId card;
    static constexpr uint32_t kOldWords = 12, kWords = 24;
    void getExtra(uint32_t* w) const { const uint32_t v[kWords] = {DivNumerator[0], DivNumerator[1], DivDenominator[0], DivDenominator[1], DivQuotient[0], DivQuotient[1], DivRemainder[0], DivRemainder[1], SqrtVal[0], SqrtVal[1], SqrtRes, KeyInput,
        uint32_t(ARM9.IRQ) | uint32_t(ARM7.IRQ) << 8 | uint32_t(ARM9.IdleLoop) << 16 | uint32_t(ARM7.IdleLoop) << 24, (uint32_t)ARM9.RegionCodeCycles, (uint32_t)ARM9.CodeCycles, (uint32_t)ARM7.CodeCycles,
        (uint32_t)ARM9.DataCycles, (uint32_t)ARM7.DataCycles, ARM9.DataRegion, ARM7.DataRegion, (uint32_t)GPU.GPU3D.SpecRecip[0], (uint32_t)GPU.GPU3D.SpecRecip[1], (uint32_t)GPU.GPU3D.SpecRecip[2], (uint32_t)GPU.GPU3D.SpecRecip[3]}; memcpy(w, v, sizeof v); }
    void setExtra(const uint32_t* w) { DivNumerator[0] = w[0]; DivNumerator[1] = w[1]; DivDenominator[0] = w[2]; DivDenominator[1] = w[3]; DivQuotient[0] = w[4]; DivQuotient[1] = w[5]; DivRemainder[0] = w[6]; DivRemainder[1] = w[7]; SqrtVal[0] = w[8]; SqrtVal[1] = w[9]; SqrtRes = w[10]; KeyInput = w[11]; }
    void setCpuExtra(const uint32_t* w) {
        ARM9.IRQ = u8(w[12]); ARM7.IRQ = u8(w[12] >> 8); ARM9.IdleLoop = u8(w[12] >> 16); ARM7.IdleLoop = u8(w[12] >> 24); ARM9.RegionCodeCycles = s32(w[13]); ARM9.CodeCycles = s32(w[14]); ARM7.CodeCycles = s32(w[15]);
        ARM9.DataCycles = s32(w[16]); ARM7.DataCycles = s32(w[17]); ARM9.DataRegion = w[18]; ARM7.DataRegion = w[19]; for (int i = 0; i < 4; i++) GPU.GPU3D.SpecRecip[i] = s32(w[20 + i]);
    }
    bool pack(std::vector<uint8_t>& out, uint32_t words = kWords) {
        const uint32_t kSection = 16 + words * 4;
        Savestate s; if (s.Error || !DoSavestate(&s) || s.Error) return false;
        auto b = (const uint8_t*)s.Buffer(); const uint32_t g = card.kind ? 16 + sizeof(CardId) : 0, n0 = s.Length(), n = n0 + g, total = n + kSection, len = kSection; uint32_t w[kWords]; getExtra(w);
        out.assign(total, 0); memcpy(out.data(), b, n0); if (g) { memcpy(&out[n0], "DUOG", 4); memcpy(&out[n0 + 4], &g, 4); memcpy(&out[n0 + 16], &card, sizeof card); } memcpy(&out[n], "DUOX", 4); memcpy(&out[n + 4], &len, 4); memcpy(&out[n + 16], w, words * 4); memcpy(&out[8], &total, 4);
        canonicalizeState(out.data(), out.size()); return true;
    }
    bool unpack(std::vector<uint8_t>& b) {
        Savestate s(b.data(), (u32)b.size(), false); if (s.Error || !DoSavestate(&s) || s.Error) return false;
        uint32_t w[kWords]{}; w[11] = 0x007F03FF; // states from melonDS: registers cleared, no key held
        uint32_t found = 0; for (uint32_t k : {kWords, kOldWords}) if (const size_t len = 16 + k * 4; !found && b.size() > len + 16 && !memcmp(&b[b.size() - len], "DUOX", 4)) { memcpy(w, &b[b.size() - len + 16], k * 4); found = k; }
        setExtra(w);
        if (found == kWords) setCpuExtra(w); else { UpdateIRQ(0); UpdateIRQ(1); ARM9.RegionCodeCycles = ARM9.MemTimings[ARM9.R[15] >> 12][0]; }     // else: leftovers of what ran before
        return true;
    }
};
struct EmuSession::Impl {
    std::unique_ptr<DuoNDS> nds; CaptureSink sink; TextureDecoder tex; Settings set; SessionInfo info;
    std::string romPath, savePath, romName;
    bool persist = true, hostRtc = true, wide = false, stopped = false, bakDone = false;
    std::array<int, 6> rtc{2006, 6, 15, 10, 0, 0};
    std::vector<uint8_t> save; bool dirty = false; int sinceWrite = 0; mutable std::mutex saveMx;
    uint64_t frame = 0, gen = 1; PacketPtr last; bool lid = false;
    GbaCard want, card; bool cardRequired = false, gbaDirty = false, gbaBak = false; GbaRomInfo gbaRom; std::vector<uint8_t> gbaSave; int gbaSince = 0, kicks = 0; std::string note;
    // Puts the chosen card into the slot. A problem leaves the slot empty; the save file is never touched by a failed attempt
    bool insertCard(void* user, std::string* err) {
        card = {}; gbaRom = {}; nds->card = {}; std::unique_ptr<GBACart::CartCommon> c;
        { std::lock_guard l(saveMx); gbaSave.clear(); gbaDirty = gbaBak = false; }
        if (want.kind == GbaCard::MemoryPak || want.kind == GbaCard::RumblePak) c = GBACart::LoadAddon(want.kind == GbaCard::MemoryPak ? GBAAddon_RAMExpansion : GBAAddon_RumblePak, user);
        else if (want.kind == GbaCard::Game) {
            std::vector<uint8_t> r, s; if (!readGbaFile(want.rom, r, err) || !checkGbaRom(r, gbaRom, err)) return false;
            if (want.crc && want.crc != gbaRom.crc) { if (err) *err = "The GBA game file has changed."; return false; }
            std::error_code ec; const fs::path p = u8p(want.save);
            if (!want.save.empty() && fs::exists(p, ec)) {
                std::string why; if (!readAll(p, s)) { if (err) *err = "The save of the GBA game cannot be read."; return false; }
                if (!fitGbaSave(s, gbaRom, &why)) { fs::path q = p; q += L".unusable"; fs::rename(p, q, ec); if (ec) { if (err) *err = "The save of the GBA game is damaged."; return false; } note = "The save of the GBA game had a wrong size. It was set aside as " + std::string((const char*)q.filename().u8string().c_str()) + "."; s.clear(); }
            }
            if (s.empty()) s.assign(size_t(gbaRom.saveSize), 0xFF);
            auto rc = std::make_unique<u8[]>(r.size()); memcpy(rc.get(), r.data(), r.size()); std::unique_ptr<u8[]> sc; if (!s.empty()) { sc = std::make_unique<u8[]>(s.size()); memcpy(sc.get(), s.data(), s.size()); }
            c = GBACart::ParseROM(std::move(rc), (u32)r.size(), std::move(sc), (u32)s.size(), user); std::lock_guard l(saveMx); gbaSave = std::move(s);
        } else return true;
        if (!c) { if (err) *err = "The card could not be inserted."; return false; }
        card = want; if (card.kind == GbaCard::Game) { card.crc = gbaRom.crc; card.title = gbaRom.title; card.code = gbaRom.code; }
        nds->card.kind = uint32_t(card.kind); nds->card.crc = card.kind == GbaCard::Game ? card.crc : 0; memcpy(nds->card.title, card.title.data(), std::min<size_t>(12, card.title.size()));
        nds->SetGBACart(std::move(c)); return true;
    }
    // Compares the card a state was made with to the inserted one. A state made with an empty slot loads with any card
    bool checkCard(const std::vector<uint8_t>& b, std::string* err) {
        const size_t at = findSection(b.data(), b.size(), "GBAC", 8), id = findSection(b.data(), b.size(), "DUOG", sizeof(CardId)); if (!at) return true;
        uint32_t type, chk; memcpy(&type, &b[at], 4); memcpy(&chk, &b[at + 4], 4); CardId s; if (id) memcpy(&s, &b[id], sizeof s);
        auto* cur = nds->GetGBACart(); const uint32_t t = cur ? cur->Type() : 0, k = cur ? cur->Checksum() : 0;
        if (!type) { if (t) { nds->GBACartSlot.Reset(); note = "This state was made with an empty GBA slot; " + card.name() + " is in it now."; } return true; }
        if (type == t && chk == k && (!id || s.crc == nds->card.crc)) return true;
        GbaCard was; was.kind = type == GBACart::RAMExpansion ? GbaCard::MemoryPak : type == GBACart::RumblePak ? GbaCard::RumblePak : GbaCard::Game; was.title.assign(s.title, strnlen(s.title, 12));
        const std::string w = was.kind == GbaCard::Game && was.title.empty() ? "another GBA card" : was.name(), n = card.name();
        if (err) *err = "This state was made with " + w + " in the GBA slot, but " + (t ? n + (was.kind == card.kind && was.name() == n ? " in another version" : "") + " is in it now" : std::string("it is empty now")) + ". Choose that card, start the game again and load the state then."; return false;
    }
    uint64_t lastSceneId = 0;
    std::shared_ptr<const std::vector<int16_t>> mic; size_t micPos = 0; uint32_t micRnd = 0; double micLow = 0; int micRoom = 0; // restarts with every frame, so states and replays need nothing extra
    void applyClock() {
        if (hostRtc) { time_t t = time(nullptr); tm l{}; localtime_s(&l, &t); rtc = {l.tm_year + 1900, l.tm_mon + 1, l.tm_mday, l.tm_hour, l.tm_min, std::min(l.tm_sec, 59)}; }
        nds->RTC.SetDateTime(rtc[0], rtc[1], rtc[2], rtc[3], rtc[4], rtc[5]);
    }
    void resetSink() { sink.restart(); sink.flushed.reset(); sink.texturesPending = false; sink.synced = false; }
    void boot() {
        nds->Reset(); nds->SetupDirectBoot(romName); applyClock(); nds->Start();
        resetSink(); gen = ++g_generation; frame = 0; last.reset(); stopped = false; lid = false;
    }
    void applySettings() {
        if (!nds) return;
        nds->SPU.SetInterpolation((AudioInterpolation)std::clamp(set.snd_interp, 0, 4));
    }
    bool writeSave() { const bool a = writeOne(save, dirty, sinceWrite, savePath, bakDone), b = writeOne(gbaSave, gbaDirty, gbaSince, card.save, gbaBak); return a && b; }
    bool writeOne(const std::vector<uint8_t>& save, bool& dirty, int& sinceWrite, const std::string& savePath, bool& bakDone) {
        std::vector<uint8_t> b; { std::lock_guard l(saveMx); if (!dirty) return true; b = save; dirty = false; sinceWrite = 0; }
        if (!persist || savePath.empty()) return true;
        fs::path p = u8p(savePath); std::error_code ec; fs::create_directories(p.parent_path(), ec);
        if (!bakDone && fs::exists(p, ec)) {
            auto n = [&](int i) { fs::path q = p; q += L".bak" + std::to_wstring(i); return q; };
            for (int i = 2; i >= 1; i--) if (fs::exists(n(i), ec)) { fs::remove(n(i + 1), ec); fs::rename(n(i), n(i + 1), ec); }
            fs::copy_file(p, n(1), fs::copy_options::overwrite_existing, ec);
        }
        bakDone = true;
        if (!writeAtomic(p, b)) { std::lock_guard l(saveMx); dirty = true; return false; }
        return true;
    }
};
EmuSession::EmuSession() : d(new Impl) { platformAnchor(); }
EmuSession::~EmuSession() { unload(); }
void EmuSession::setRtc(int y, int mo, int dd, int h, int mi, int s) { d->hostRtc = false; d->rtc = {y, mo, dd, h, mi, s}; }
void EmuSession::useHostRtc() { d->hostRtc = true; }
void EmuSession::setPersistSaves(bool on) { d->persist = on; }
void EmuSession::setWideCull(bool on) { d->wide = on; d->sink.wideCull = on; }
bool EmuSession::wideCull() const { return d->wide; }
std::array<int, 6> EmuSession::rtcStart() const { return d->rtc; }
bool EmuSession::loaded() const { return !!d->nds; }
NDS* EmuSession::nds() { return d->nds.get(); }
uint64_t EmuSession::frameIndex() const { return d->frame; }
void EmuSession::setFrameIndex(uint64_t f) { d->frame = f; }
uint64_t EmuSession::generation() const { return d->gen; }
PacketPtr EmuSession::lastPacket() const { return d->last; }
void EmuSession::unload() {
    if (!d->nds) return;
    d->writeSave(); unregisterSink(d->nds.get()); d->nds.reset(); d->last.reset(); d->resetSink(); d->info.running = false;
}
bool EmuSession::load(const std::string& rom, const std::string& save, std::function<void(float, const char*)> prog, std::string* err) {
    auto fail = [&](const char* m) { if (err) *err = m; return false; };
    auto step = [&](float f, const char* s) { if (prog) prog(f, s); };
    unload(); d->stopped = false; d->bakDone = false; d->note.clear();
    step(0.02f, "Opening the game");
    FILE* f = _wfopen(u8p(rom).c_str(), L"rb"); if (!f) return fail("The game file could not be opened.");
    _fseeki64(f, 0, SEEK_END); int64_t n = _ftelli64(f); _fseeki64(f, 0, SEEK_SET);
    if (n < 0x200 || n > 512ll * 1024 * 1024) { fclose(f); return fail("This file is not a Nintendo DS game."); }
    auto data = std::make_unique<u8[]>(n); int64_t got = 0;
    while (got < n) { size_t k = fread(data.get() + got, 1, std::min<int64_t>(4 << 20, n - got), f); if (!k) break; got += k; step(0.05f + 0.45f * got / n, "Reading the cartridge"); }
    fclose(f); if (got != n) return fail("The game file could not be read completely.");
    NDSHeader hd; memcpy(&hd, data.get(), sizeof hd);
    if ((int64_t)hd.ARM9ROMOffset + hd.ARM9Size > n || (int64_t)hd.ARM7ROMOffset + hd.ARM7Size > n || !hd.ARM9Size || !hd.ARM7Size || (hd.ARM9RAMAddress >> 24) != 2)
        return fail("This file is damaged or not a Nintendo DS game.");
    d->info.title.assign(hd.GameTitle, strnlen(hd.GameTitle, 12)); d->info.gameCode.assign(hd.GameCode, strnlen(hd.GameCode, 4)); d->info.revision = hd.ROMVersion;
    d->romPath = rom; d->savePath = save; d->romName = u8p(rom).filename().string();
    step(0.55f, "Reading the save file");
    std::vector<uint8_t> sv; if (!save.empty()) readAll(u8p(save), sv);
    NDSCart::NDSCartArgs ca; if (!sv.empty()) { ca.SRAM = std::make_unique<u8[]>(sv.size()); memcpy(ca.SRAM.get(), sv.data(), sv.size()); ca.SRAMLength = (u32)sv.size(); }
    if (beforeBoot) beforeBoot();
    step(0.65f, "Booting the game");
    auto cart = NDSCart::ParseROM(std::move(data), (u32)n, this, std::move(ca)); if (!cart) return fail("The cartridge type was not recognised.");
    step(0.75f, "Booting the game");
    NDSArgs a; a.Firmware = makeFirmware(); a.OutputSampleRate = 48000; a.Interpolation = (AudioInterpolation)std::clamp(d->set.snd_interp, 0, 4); a.BitDepth = AudioBitDepth::Auto;
    // most homebrew aborts at boot under the recompiler (tested with the ROMs in build_logs/homebrew) and is light enough to interpret
    const bool homebrew = hd.IsHomebrew() || hd.ARM9EntryAddress == 0x02004800;   // devkitPro start address: homebrew with a game code of its own (retail games start at 02000800)
    if (d->set.emu_jit && !homebrew) a.JIT = JITArgs(); else a.JIT = std::nullopt;
    d->nds = std::make_unique<DuoNDS>(std::move(a), this);
    d->sink.wideCull = d->wide; registerSink(d->nds.get(), &d->sink);
    { auto r = std::make_unique<SoftRenderer>(*d->nds); RendererSettings rs{}; rs.ScaleFactor = 1; rs.Threaded = true; r->SetRenderSettings(rs); d->nds->SetRenderer(std::move(r)); }
    step(0.85f, "Booting the game");
    d->nds->SetNDSCart(std::move(cart));
    if (std::string why; !d->insertCard(this, &why)) { if (d->cardRequired) { unregisterSink(d->nds.get()); d->nds.reset(); return fail(why.c_str()); } d->note = "The GBA slot is empty. " + why; }
    { std::lock_guard l(d->saveMx); d->save.assign(d->nds->GetNDSSave(), d->nds->GetNDSSave() + d->nds->GetNDSSaveLength()); d->dirty = false; }
    step(0.92f, "Booting the game"); d->boot(); d->applySettings(); d->info.running = true; step(1.f, "Booting the game"); return true;
}
void EmuSession::setSettings(const Settings& s) { bool ch = s.snd_interp != d->set.snd_interp; d->set = s; if (!d->nds) setWideCull(s.emu_wide_cull); else if (ch) d->applySettings(); }
void EmuSession::reset() { if (!d->nds) return; d->writeSave(); d->boot(); d->info.running = true; }
SessionInfo EmuSession::info() const { auto i = d->info; i.running = i.running && !d->stopped; return i; }
void EmuSession::onStop() { d->stopped = true; }
void EmuSession::onSaveWrite(const uint8_t* p, uint32_t n) { std::lock_guard l(d->saveMx); d->save.assign(p, p + n); d->dirty = true; d->sinceWrite = 0; }
void EmuSession::onGbaSaveWrite(const uint8_t* p, uint32_t n, uint32_t at, uint32_t count) { // often one byte per call
    std::lock_guard l(d->saveMx); auto& s = d->gbaSave; if (s.size() != n || at > n || count > n - at) s.assign(p, p + n); else memcpy(s.data() + at, p + at, count); d->gbaDirty = true; d->gbaSince = 0;
}
void EmuSession::onRumblePak() { d->kicks++; }
GbaCard EmuSession::cardOf(const std::vector<uint8_t>& b) {
    GbaCard c; CardId s; const size_t at = findSection(b.data(), b.size(), "DUOG", sizeof s); if (!at) return c;
    memcpy(&s, &b[at], sizeof s); c.kind = s.kind <= GbaCard::RumblePak ? int(s.kind) : 0; c.crc = s.crc; c.title.assign(s.title, strnlen(s.title, 12)); return c;
}
void EmuSession::setGbaCard(const GbaCard& c, bool required) { d->want = c; d->cardRequired = required; }
GbaCard EmuSession::gbaCard() const { return d->nds ? d->card : GbaCard{}; }
std::string EmuSession::note() const { return d->note; }
bool EmuSession::importGbaSave(std::vector<uint8_t> b, std::string* err) {
    auto fail = [&](const char* m) { if (err) *err = m; return false; };
    if (!d->nds || d->card.kind != GbaCard::Game) return fail("No GBA game is in the slot."); if (!fitGbaSave(b, d->gbaRom, err)) return false;
    // The core keeps the size its save chip was made with, so another size needs a new card
    if (b.size() != d->nds->GetGBASaveLength()) return fail("The size of this save differs from the save in use. Stop the game and import it again.");
    d->writeSave(); d->nds->SetGBASave(b.data(), (u32)b.size()); d->gbaBak = false; d->gen = ++g_generation;   // not a continuation of what ran before: recordings end here
    return d->writeSave() || fail("The save could not be written to disk.");
}
bool EmuSession::flushSave() { return d->writeSave(); }
std::vector<uint8_t> EmuSession::saveMemory() const { if (!d->nds) return {}; auto p = d->nds->GetNDSSave(); return p ? std::vector<uint8_t>(p, p + d->nds->GetNDSSaveLength()) : std::vector<uint8_t>(); }
bool EmuSession::setSaveMemory(const uint8_t* p, size_t n) { if (!d->nds || !n || n > d->nds->GetNDSSaveLength()) return false; d->nds->SetNDSSave(p, (u32)n); return true; }
bool EmuSession::importSave(const std::string& path, std::string* err) {
    auto fail = [&](const char* m) { if (err) *err = m; return false; };
    if (!d->nds) return fail("Start the game first."); std::vector<uint8_t> b; if (!readAll(u8p(path), b) || b.empty()) return fail("The save file could not be read.");
    static const char mk[] = "|<--Snip above here to create a raw sav by excluding this DeSmuME savedata footer:";
    if (b.size() > 122 && !memcmp(b.data() + b.size() - 16, "|-DESMUME SAVE-|", 16)) { size_t i = b.size() - 122; if (!memcmp(b.data() + i, mk, sizeof(mk) - 1)) b.resize(i); else return fail("The DeSmuME save footer is damaged."); }
    const uint32_t want = d->nds->GetNDSSaveLength(); if (!want) return fail("This game has no save memory.");
    if (b.size() > want) return fail("This save is larger than the save memory of this game."); 
    b.resize(want, 0xFF); d->writeSave(); d->nds->SetNDSSave(b.data(), want); { std::lock_guard l(d->saveMx); d->save = b; d->dirty = true; }
    d->bakDone = false; if (!d->writeSave()) return fail("The save could not be written to disk."); d->boot(); return true;
}
void EmuSession::setPatches(const std::vector<std::array<uint32_t, 2>>& c) {
    if (!d->nds) return; d->nds->AREngine.Cheats.clear(); if (c.empty()) return;
    ARCode a{}; a.Parent = nullptr; a.Name = "vibeDS profile"; a.Enabled = true; for (auto& x : c) { a.Code.push_back(x[0]); a.Code.push_back(x[1]); } d->nds->AREngine.Cheats.push_back(std::move(a));
}
bool EmuSession::micSample(int16_t* out, int room) {
    const bool again = room == 1535 && d->micRoom == 1; d->micRoom = room; if (again) return false;
    if (d->micRnd) { uint32_t& r = d->micRnd; r ^= r << 13; r ^= r >> 17; r ^= r << 5; d->micLow += (int(r >> 16) - 32768 - d->micLow) * 0.5; *out = (int16_t)std::clamp(d->micLow * 1.4, -32768., 32767.); } // breath on the microphone
    else *out = !d->mic || d->mic->empty() ? 0 : (*d->mic)[std::min(d->micPos++, d->mic->size() - 1)];
    return true;
}
PacketPtr EmuSession::runFrame(const InputFrame& in, bool want) {
    if (!d->nds) return nullptr;
    auto t0 = std::chrono::steady_clock::now(); auto& n = *d->nds; auto& c = d->sink;
    n.SetKeyMask(in.keys & 0xFFF); if (in.touching) n.TouchScreen(std::min<int>(in.x, 255), std::min<int>(in.y, 191)); else n.ReleaseScreen();
    if (in.lid != d->lid) { d->lid = in.lid; n.SetLidClosed(in.lid); }
    d->mic = in.mic; d->micPos = 0; d->micRnd = in.blow; d->micLow = 0;
    std::shared_ptr<FramePacket> p;
    if (want) {
        // the scene flushed before this frame is the one the display shows during it
        if (c.flushed && c.texturesPending) { d->tex.decodeScene(*c.flushed, n.GPU); c.texturesPending = false; }
        p = std::make_shared<FramePacket>(); p->scene = c.flushed; c.top = &p->top; c.bottom = &p->bottom;
    } else c.top = c.bottom = nullptr;
    d->kicks = 0; n.RunFrame(); c.top = c.bottom = nullptr;
    if (d->kicks && onRumble) onRumble(60); // longer than a frame, so that steady kicks feel steady
    if (want && c.flushed && c.texturesPending) { d->tex.decodeScene(*c.flushed, n.GPU); c.texturesPending = false; }
    std::vector<int16_t> au; int avail = n.SPU.GetOutputSize(); if (avail > 0) { au.resize(avail * 2); int g = n.SPU.ReadOutput(au.data(), avail); au.resize(std::max(g, 0) * 2); }
    uint64_t idx = d->frame++;
    { bool due; { std::lock_guard l(d->saveMx); due = d->dirty && ++d->sinceWrite > 45; if (d->gbaDirty && ++d->gbaSince > 45) due = true; } if (due) d->writeSave(); }
    if (!want) return nullptr;
    if (p->scene && c.flushed && c.flushed != p->scene && !(c.flushed->dispCnt & (1 << 14))) p->next = c.flushed; // a rear bitmap is only read when the scene is drawn
    p->frame = idx; p->generation = d->gen; p->audio = std::move(au); p->keys = in.keys; p->touching = in.touching; p->touchX = in.x; p->touchY = in.y;
    if (!p->scene) { p->top.has3D = p->bottom.has3D = false; }
    if (p->top.has3D == false && p->bottom.has3D == false && n.GPU.ScreensEnabled == false) p->top.enabled = p->bottom.enabled = false;
    p->emuMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    d->last = p; return p;
}
bool EmuSession::saveState(std::vector<uint8_t>& out) {
    if (!d->nds || !d->nds->pack(out)) return false;
#ifdef JIT_ENABLED
    d->nds->JIT.Reset(); // loading resets the block cache; do the same here so both timelines stay identical
#endif
    return true;
}
bool EmuSession::loadState(const uint8_t* p, size_t n, std::string* err) {
    auto fail = [&](const char* m) { if (err) *err = m; return false; };
    d->note.clear(); if (!d->nds) return fail("Start the game first.");
    if (n < 16 || memcmp(p, "MELN", 4)) return fail("This is not a melonDS compatible save state.");
    std::vector<uint8_t> buf(p, p + n), back; if (!d->nds->pack(back)) return fail("Not enough memory.");
    if (!d->checkCard(buf, err)) return false;
    const bool ok = d->nds->unpack(buf); if (!ok) d->nds->unpack(back);
    d->resetSink(); d->gen = ++g_generation; d->last.reset(); d->nds->SPU.DrainOutput();
    return ok ? true : fail("The save state is damaged, from an incompatible version or from another game.");
}
uint64_t EmuSession::stateHash() { std::vector<uint8_t> b; return d->nds && d->nds->pack(b, DuoNDS::kOldWords) ? hashBytes(b.data(), b.size()) : 0; }
}
