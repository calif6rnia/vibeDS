// Records the live game: starting state + exact input of every frame. Everything runs inside the emulation thread's callback that precedes each frame.
#pragma once
#include <atomic>
#include <mutex>
#include "ReplayFile.h"
namespace duo {
class ReplayRecorder {
public:
    explicit ReplayRecorder(const ReplayFlags& flags) { m_clip.flags = flags; }
    // Emulation thread, right before every frame. The first call captures the starting state.
    void beforeFrame(EmuSession& emu, const InputFrame& in);
    void endOnEmu(EmuSession& emu);        // emulation thread, between frames: adds the last state check
    // Any thread, after the callback has been removed or finish() was called
    bool finish(ReplayClip& out, QString* err);
    int  frames() const { return m_frames.load(); }
    bool interrupted() const { return m_stop.load(); }                 // game was reset, a state was loaded, or saving the state failed
    static QImage picture(const PacketPtr& p, bool* bottom = nullptr); // screen with live 3D (else the bottom one) as 256x192
    static QByteArray png(const QImage&);
private:
    void completed(EmuSession& emu);
    std::mutex m_mutex; ReplayClip m_clip; QString m_error;
    std::vector<QImage> m_thumbs; int m_thumbEvery = 30; bool m_begun = false, m_done = false; uint64_t m_generation = 0, m_firstFrame = 0;
    std::atomic<int> m_frames{0}; std::atomic<bool> m_stop{false};
};
}
