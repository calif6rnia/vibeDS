// What sits in the GBA slot (slot 2) of the DS: nothing, a GBA game file or an accessory. No Qt.
#pragma once
#include <cstdint>
#include <string>
#include <vector>
namespace duo {
struct GbaCard {
    enum Kind { Empty = 0, Game = 1, MemoryPak = 2, RumblePak = 3 };
    int kind = Empty;
    std::string rom, save;                   // Game only, UTF-8: the .gba file, and its save in our own folder ("" = nothing is written)
    std::string title, code;
    uint32_t crc = 0;                        // CRC-32 of the whole file
    std::string name() const;                // "Rumble Pak", "GBA game ABC", "nothing"
    bool same(const GbaCard& o) const { return kind == o.kind && (kind != Game || crc == o.crc); }
};
struct GbaRomInfo { std::string title, code, maker, saveType; uint32_t size = 0, crc = 0; int saveSize = 0; bool logo = false; };
constexpr size_t kGbaMaxSize = 32u << 20;
bool readGbaFile(const std::string& path, std::vector<uint8_t>& out, std::string* err);           // refuses files that cannot be a GBA cartridge by size
bool checkGbaRom(const std::vector<uint8_t>& rom, GbaRomInfo& out, std::string* err);             // header checks; the missing logo is only reported in out.logo
bool fitGbaSave(std::vector<uint8_t>& save, const GbaRomInfo& rom, std::string* err);             // drops emulator footers; false when the size cannot belong to this game
}
