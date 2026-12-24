// Headless emulator facade around melonDS. One caller thread at a time drives runFrame/save/load; no QObject.
#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include "GbaCard.h"
#include "shared/FramePacket.h"
#include "shared/Settings.h"
namespace melonDS { class NDS; }
namespace duo {
struct SessionInfo {
    std::string title, gameCode;     // internal header title, 4 character code
    int revision = 0;
    double fps = 59.8260982880808;   // 33513982 / (355*263*6)
    int sampleRate = 48000;
    bool running = false, paused = false;
};
struct InputFrame {
    // active low, bit order: 0 A, 1 B, 2 Select, 3 Start, 4 Right, 5 Left, 6 Up, 7 Down, 8 R, 9 L, 10 X, 11 Y
    uint32_t keys = 0xFFF;
    bool touching = false;
    uint8_t x = 0, y = 0;
    bool lid = false;
    uint32_t blow = 0;                                   // not 0: the DS microphone hears noise generated from this seed
    std::shared_ptr<const std::vector<int16_t>> mic;     // or these samples, 47.6 kHz from the start of the frame (empty = silence)
};
class EmuSession {
public:
    EmuSession();
    ~EmuSession();
    EmuSession(const EmuSession&) = delete;
    EmuSession& operator=(const EmuSession&) = delete;

    // Options that must be set BEFORE load()
    void setRtc(int y, int mo, int d, int h, int mi, int s); // fixed start clock (replays); applied on load() and reset()
    void useHostRtc();                                       // default
    void setPersistSaves(bool on);                           // false => the save file is only read (replay/export/tests)
    void setWideCull(bool on);                               // changes emulated state => replays must store it
    bool wideCull() const;
    std::array<int, 6> rtcStart() const;                     // clock applied at the last load()/reset()

    // The card in the GBA slot, inserted at the next load(). required: load() fails when it cannot be inserted; otherwise the slot stays empty and note() says why
    void setGbaCard(const GbaCard& card, bool required = false);
    GbaCard gbaCard() const;                                 // what is inserted now
    std::string note() const;                                // something to tell the user about the last load() or loadState(), or ""
    static GbaCard cardOf(const std::vector<uint8_t>& state);    // the card a state was made with: kind, checksum and title, no files
    bool importGbaSave(std::vector<uint8_t> data, std::string* err);   // for the inserted game; written to its save file at once

    bool load(const std::string& romPath, const std::string& savePath,
              std::function<void(float, const char*)> progress, std::string* err);
    std::function<bool()> beforeBoot;                        // optional: runs inside load() between ROM read and console creation
    void unload();
    bool loaded() const;

    void setSettings(const Settings&);                       // emu_wide_cull and emu_jit apply at load() only, the rest live
    PacketPtr runFrame(const InputFrame&, bool wantPicture = true);
    PacketPtr lastPacket() const;

    bool saveState(std::vector<uint8_t>& out);
    bool loadState(const uint8_t* data, size_t size, std::string* err);
    uint64_t stateHash();
    uint64_t frameIndex() const;
    void setFrameIndex(uint64_t f);                          // replay timeline
    uint64_t generation() const;

    // The current battery save, and loading one without touching disk (replays embed it)
    std::vector<uint8_t> saveMemory() const;
    bool setSaveMemory(const uint8_t* data, size_t size);
    bool flushSave();
    bool importSave(const std::string& path, std::string* err); // .sav/.dsv; resets the game
    void reset();
    SessionInfo info() const;
    melonDS::NDS* nds();
    void setPatches(const std::vector<std::array<uint32_t, 2>>& arCodes);

    // Called from Platform.cpp
    void onSaveWrite(const uint8_t* data, uint32_t len);
    void onGbaSaveWrite(const uint8_t* data, uint32_t len, uint32_t offset, uint32_t count);
    void onRumblePak();
    void onStop();
    bool micSample(int16_t* out, int room);                  // next microphone sample of the running frame; false: not now
    std::function<void(int ms)> onRumble;
private:
    struct Impl;
    std::unique_ptr<Impl> d;
};
}
