// .duoclip container: a replay is the starting savestate + save memory + every input, never video. OWNER: replay.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include <QByteArray>
#include <QImage>
#include <QString>
#include "core/EmuSession.h"
#include "shared/RenderScene.h"
#include "shared/Settings.h"
namespace duo {
struct CameraKey { int frame = 0; CameraParams cam; };

// Settings that change emulation results. They are stored in the clip and forced while it is replayed.
struct ReplayFlags {
    bool jit = true, wideCull = true, profileEnabled = true;
    int  aspect = 1, sndInterp = 2;
    std::vector<std::array<uint32_t,2>> patches;     // AR codes active while recording
    static ReplayFlags from(const Settings& s);
    void applyTo(Settings& s) const;
};

struct ReplayClip {
    static constexpr int kHashInterval = 60;
    static constexpr int kSyncInterval = 120;                 // see replaySync(); keyframes sit on multiples of it
    static constexpr double kDsFps = 33513982.0 / 560190.0;   // 59.8261 Hz
    // header
    QString name, gameCode, gameTitle, romPath, romSha1, coreVersion, date, rtcStart;
    quint32 romCrc = 0;
    int     frameCount = 0;
    double  fps = kDsFps;
    bool    bottomIsMain = true;
    ReplayFlags flags;
    // payload
    std::vector<uint8_t>    state;        // replaySave() at frame 0
    std::vector<uint8_t>    save;         // cartridge save memory at frame 0
    std::vector<InputFrame> inputs;       // one per emulated frame
    std::vector<uint64_t>   hashes;       // hashes[k] = stateHash after (k+1)*kHashInterval frames, recorded live
    std::vector<CameraKey>  camera;       // sorted by frame
    QByteArray              thumbnail;    // PNG
    double duration() const { return fps > 0 ? frameCount / fps : 0; }
};

// Taking or loading a savestate empties the JIT block cache, which shifts emulated timing by a few cycles. Recording, playback, seeking and export
// all empty it on the same frames, so every path through a clip is bit identical. Call after frame n (counted from the clip's start).
void replaySync(EmuSession& emu, int n);
struct ReplayClip;
// Savestates along a clip. EmuSession adds the registers melonDS leaves out (divider, square root, keys), so a load never depends on what ran before.
bool replaySave(EmuSession& emu, std::vector<uint8_t>& out);
bool replayLoad(EmuSession& emu, const std::vector<uint8_t>& state, int n, std::string* err);     // n = frame of the clip the state was taken after

namespace ReplayFile {
    bool save(const QString& path, const ReplayClip& clip, QString* err);            // atomic (temporary file + rename)
    bool load(const QString& path, ReplayClip& clip, QString* err);                  // full load; every chunk is CRC checked
    bool loadInfo(const QString& path, ReplayClip& clip, QString* err);              // header, camera keys and thumbnail only
    bool updateMeta(const QString& path, const ReplayClip& meta, QString* err);      // rewrites name/camera/thumbnail, keeps the rest
    QByteArray packInputs(const std::vector<InputFrame>& in);
    bool unpackInputs(const QByteArray& data, int frames, std::vector<InputFrame>& out);
    quint32 crc32(const void* data, size_t size, quint32 crc = 0);
    bool romIdentity(const QString& path, quint32* crc, QString* sha1);              // cached per path+size+mtime
}
}
