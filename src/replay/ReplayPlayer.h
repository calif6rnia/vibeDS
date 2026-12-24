// Plays a clip in its own emulator instance on a worker thread. The live game is never touched. OWNER: replay.
#pragma once
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <thread>
#include "PacketTimeline.h"
#include "ReplayFile.h"
namespace duo {
// Finds the GBA game file of a clip that was recorded with one in the GBA slot. Set once by the app; called on worker threads
inline std::function<bool(GbaCard& card, std::string* err)> g_findGbaCard;
// Creates a session positioned at frame 0 of the clip (load, flags, patches, state). Shared by player, verifier and exporter.
std::unique_ptr<EmuSession> openReplaySession(const ReplayClip& clip, const std::string& romPath, const Settings& base, QString* err, ReplayStart* start = nullptr);

struct VerifyReport {
    bool ok = false; QString error;
    int straightChecks = 0, straightMismatch = 0;      // straight playback vs hashes recorded live
    int backwardChecks = 0, backwardMismatch = 0;      // after seeking backward vs straight playback
    int forwardChecks = 0, forwardMismatch = 0;        // after seeking forward vs straight playback
    int firstMismatch = -1; double seconds = 0;
    QString text() const;
};
// maxFrames limits the straight pass for very long clips (0 = whole clip)
VerifyReport verifyClip(const ReplayClip& clip, const std::string& romPath, const Settings& base, int maxFrames = 0, const std::atomic<bool>* cancel = nullptr);

// Savestates along the clip. Memory is bounded: when full, every other one is dropped and the spacing doubles.
class KeyframeCache {
public:
    explicit KeyframeCache(size_t budget = 384u << 20) : m_budget(budget) {}
    bool wants(int n) const { return n > 0 && n % m_spacing == 0 && !m_map.count(n); }
    void add(int n, std::vector<uint8_t>&& s);
    const std::vector<uint8_t>* best(int n, int* at) const;   // latest state at or before n (n = frames emulated)
    int spacing() const { return m_spacing; } size_t bytes() const { return m_bytes; } size_t count() const { return m_map.size(); }
private:
    std::map<int, std::vector<uint8_t>> m_map; size_t m_budget, m_bytes = 0; int m_spacing = ReplayClip::kSyncInterval;
};

class ReplayPlayer {
public:
    // base: current user settings (sound volume...). audio=false for headless use.
    ReplayPlayer(std::shared_ptr<const ReplayClip> clip, std::string romPath, const Settings& base, bool audio = true);
    ~ReplayPlayer();
    void play(); void pause(); void seek(int frame); void step(int n);
    bool playing() const { return m_playing; } bool seeking() const { return m_seeking; } bool ready() const { return m_ready; }
    bool failed() const { return m_failed; } QString error() const;
    int  frame() const { return m_target >= 0 ? m_target.load() : m_frame.load(); }   // what the slider shows
    int  shownFrame() const { return m_frame; }                                        // what the picture shows
    double shownTime() const;                                                          // fractional shown frame, follows playback smoothly
    int  frameCount() const { return m_clip->frameCount; }
    void setVolume(int percent, bool mute) { m_volume = mute ? 0 : percent; }
    void latest(PacketPtr& prev, PacketPtr& cur, double& phase);                       // any thread (packet source for the view)
    bool waitSeek(int timeoutMs);                                                      // tests: until idle at the target
    uint64_t hashNow();                                                                // tests: state hash at the shown frame while paused
private:
    using Clock = std::chrono::steady_clock;
    void run(); bool runTo(int n); bool emulate(bool picture); double phaseTime(Clock::time_point now) const;
    std::shared_ptr<const ReplayClip> m_clip; std::string m_rom; Settings m_base; bool m_audio;
    std::unique_ptr<EmuSession> m_emu; KeyframeCache m_keys; ReplayStart m_start; int m_n = 0;             // worker only; m_n = frames emulated
    mutable std::mutex m_mutex; std::condition_variable m_cv; QString m_error; PacketTimeline m_line; Clock::time_point m_shownAt{}; bool m_moving = false;
    std::atomic<bool> m_quit{false}, m_playing{false}, m_seeking{true}, m_ready{false}, m_failed{false}, m_hashWanted{false};
    std::atomic<int> m_target{0}, m_frame{0}, m_volume{80}; uint64_t m_hash = 0;
    std::thread m_thread;
};
}
