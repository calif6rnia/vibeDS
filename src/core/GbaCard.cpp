#include "GbaCard.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <zlib.h>
namespace duo {
std::string GbaCard::name() const { return kind == MemoryPak ? "the Memory Expansion Pak" : kind == RumblePak ? "the Rumble Pak" : kind == Game ? "the GBA game " + (title.empty() ? code : title) : "nothing"; }
bool readGbaFile(const std::string& path, std::vector<uint8_t>& out, std::string* err) {
    auto fail = [&](const char* m) { if (err) *err = m; return false; };
    const std::filesystem::path p((const char8_t*)path.c_str()); std::error_code ec; const auto n = std::filesystem::file_size(p, ec);
    if (ec) return fail("The GBA game file was not found.");
    if (n < 0xC0) return fail("This is not a GBA game: the file is too small to contain a header.");
    if (n > kGbaMaxSize) return fail("This is not a GBA game: the file is larger than the 32 MB a GBA cartridge can hold.");
    FILE* f = _wfopen(p.c_str(), L"rb"); if (!f) return fail("The GBA game file cannot be opened.");
    out.resize(size_t(n)); const size_t g = fread(out.data(), 1, out.size(), f); fclose(f);
    return g == out.size() || fail("The GBA game file cannot be read completely.");
}
static std::string ascii(const uint8_t* p, int n) { std::string s; for (int i = 0; i < n && p[i]; i++) s += p[i] >= 32 && p[i] < 127 ? char(p[i]) : '_'; while (!s.empty() && s.back() == ' ') s.pop_back(); return s; }
bool checkGbaRom(const std::vector<uint8_t>& r, GbaRomInfo& o, std::string* err) {
    auto fail = [&](const std::string& m) { if (err) *err = m; return false; };
    o = {}; if (r.size() < 0xC0) return fail("This is not a GBA game: the file is too small to contain a header.");
    if (r[0xB2] != 0x96) return fail("This is not a GBA game: the header mark 0x96 is missing.");
    uint8_t c = 0; for (int i = 0xA0; i <= 0xBC; i++) c = uint8_t(c - r[size_t(i)]); c = uint8_t(c - 0x19);
    if (c != r[0xBD]) { char t[160]; snprintf(t, sizeof t, "This GBA game is damaged: its header checksum is 0x%02X, but the header adds up to 0x%02X.", r[0xBD], c); return fail(t); }
    o.title = ascii(&r[0xA0], 12); o.code = ascii(&r[0xAC], 4); o.maker = ascii(&r[0xB0], 2); o.size = uint32_t(r.size()); o.crc = uint32_t(crc32(0, r.data(), uInt(r.size())));
    uint16_t k = 0xFFFF; for (int i = 4; i < 0xA0; i++) { k ^= r[size_t(i)]; for (int b = 0; b < 8; b++) k = k & 1 ? uint16_t((k >> 1) ^ 0xA001) : uint16_t(k >> 1); }
    o.logo = k == 0xCF56;                    // the checksum every DS game carries for the same area
    // Nintendo's save libraries leave their name in the game
    static const struct { const char* id; const char* type; int size; } kinds[] = {{"FLASH1M_V", "Flash", 131072}, {"FLASH512_V", "Flash", 65536}, {"FLASH_V", "Flash", 65536}, {"SRAM_V", "SRAM", 32768}, {"SRAM_F_V", "SRAM", 32768}, {"EEPROM_V", "EEPROM", 8192}};
    for (auto& t : kinds) if (std::search(r.begin(), r.end(), t.id, t.id + strlen(t.id)) != r.end()) { o.saveType = t.type; o.saveSize = t.size; break; }
    return true;
}
bool fitGbaSave(std::vector<uint8_t>& s, const GbaRomInfo& rom, std::string* err) {
    auto known = [](size_t n) { return n == 512 || n == 8192 || n == 32768 || n == 65536 || n == 131072; };
    auto fail = [&](const std::string& m) { if (err) *err = m; return false; };
    if (s.size() > 16 && known(s.size() - 16)) s.resize(s.size() - 16);         // clock data some emulators append
    if (!known(s.size())) return fail("This is not a GBA save: " + std::to_string(s.size()) + " bytes is no size a GBA cartridge has.");
    const size_t want = size_t(rom.saveSize); if (!want || s.size() == want || (rom.saveType == "EEPROM" && s.size() == 512)) return true;
    if (s.size() > want && std::all_of(s.begin() + ptrdiff_t(want), s.end(), [&](uint8_t v) { return v == s[want] && (v == 0 || v == 0xFF); })) { s.resize(want); return true; }   // padded by another program
    return fail("This save has " + std::to_string(s.size() / 1024) + " KB, but the GBA game in the slot stores " + std::to_string(want / 1024) + " KB.");
}
}
