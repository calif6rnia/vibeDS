#include "ReplayPlayer.h"
#include <random>
#include <QDir>
#include <QTemporaryFile>
#include <SDL2/SDL.h>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <timeapi.h>
#endif
namespace duo {
static constexpr double kFrameSec = 1.0 / ReplayClip::kDsFps;
static constexpr int kPictureLead = 9;        // frames drawn before the target, so that slow (15 fps) games get both scenes for interpolation

std::unique_ptr<EmuSession> openReplaySession(const ReplayClip& clip, const std::string& rom, const Settings& base, QString* err, ReplayStart* start) {
    auto bad = [&](const QString& t) { if (err) *err = t; return std::unique_ptr<EmuSession>(); };
    auto emu = std::make_unique<EmuSession>();
    Settings s = base; clip.flags.applyTo(s);
    int v[6] = {2024, 1, 1, 12, 0, 0};
    if (sscanf(clip.rtcStart.toLatin1().constData(), "%d-%d-%dT%d:%d:%d", v, v + 1, v + 2, v + 3, v + 4, v + 5) >= 3) emu->setRtc(v[0], v[1], v[2], v[3], v[4], v[5]);
    emu->setPersistSaves(false); emu->setWideCull(clip.flags.wideCull); emu->setSettings(s);
    std::string e;
    if (GbaCard card = EmuSession::cardOf(clip.state); card.kind) { if (g_findGbaCard && !g_findGbaCard(card, &e)) return bad("This clip cannot be replayed. " + QString::fromStdString(e)); emu->setGbaCard(card, true); }
    if (!emu->load(rom, std::string(), {}, &e)) return bad("The game could not be started for the replay: " + QString::fromStdString(e));
    emu->setSettings(s); emu->setPatches(clip.flags.patches);
    if (!clip.save.empty()) emu->setSaveMemory(clip.save.data(), clip.save.size());
    if (!replayLoad(*emu, clip.state, 0, &e)) return bad("The clip's starting state could not be loaded: " + QString::fromStdString(e));
    if (start) { start->prepare(*emu, clip.inputs); if (!replayLoad(*emu, clip.state, 0, &e)) return bad(QString::fromStdString(e)); }
    return emu;
}

void KeyframeCache::add(int n, std::vector<uint8_t>&& s) {
    m_bytes += s.size(); m_map[n] = std::move(s);
    while (m_bytes > m_budget && m_map.size() > 1) {
        m_spacing *= 2;
        for (auto it = m_map.begin(); it != m_map.end();) if (it->first % m_spacing) { m_bytes -= it->second.size(); it = m_map.erase(it); } else ++it;
    }
}
const std::vector<uint8_t>* KeyframeCache::best(int n, int* at) const {
    auto it = m_map.upper_bound(n); if (it == m_map.begin()) { *at = 0; return nullptr; }
    --it; *at = it->first; return &it->second;
}

// ---- verification ------------------------------------------------------------------------------------------------------------------
QString VerifyReport::text() const {
    if (!error.isEmpty()) return "Check failed: " + error;
    int checks = straightChecks + backwardChecks + forwardChecks, bad = straightMismatch + backwardMismatch + forwardMismatch;
    QString t = bad == 0 ? QString("Identical: %1 of %1 state checks match").arg(checks) : QString("Different: %1 of %2 state checks do not match, first at frame %3").arg(bad).arg(checks).arg(firstMismatch);
    return t + QString(" (playback vs recording %1/%2, after seeking back %3/%4, after seeking forward %5/%6, %7 s).")
        .arg(straightChecks - straightMismatch).arg(straightChecks).arg(backwardChecks - backwardMismatch).arg(backwardChecks).arg(forwardChecks - forwardMismatch).arg(forwardChecks).arg(seconds, 0, 'f', 1);
}
VerifyReport verifyClip(const ReplayClip& clip, const std::string& rom, const Settings& base, int maxFrames, const std::atomic<bool>* cancel) {
    VerifyReport r; auto t0 = std::chrono::steady_clock::now();
    auto stop = [&] { return cancel && cancel->load(); };
    auto emu = openReplaySession(clip, rom, base, &r.error); if (!emu) return r;
    KeyframeCache keys; int n = 0, total = maxFrames > 0 ? std::min(maxFrames, clip.frameCount) : clip.frameCount;
    auto to = [&](int target) {                              // same path as the player: nearest keyframe, then fast forward
        int at; auto* s = keys.best(target, &at);
        if (target < n || at > n) { std::string e; auto& src = s ? *s : clip.state; if (!replayLoad(*emu, src, at, &e)) { r.error = QString::fromStdString(e); return false; } n = at; }
        while (n < target) { if (stop()) { r.error = "cancelled"; return false; } emu->runFrame(clip.inputs[size_t(n)], false); n++; replaySync(*emu, n); if (keys.wants(n)) { std::vector<uint8_t> k; if (replaySave(*emu, k)) keys.add(n, std::move(k)); } }
        return true;
    };
    std::map<int, uint64_t> ref; int every = std::max(1, std::min(ReplayClip::kHashInterval, total / 8));
    for (int f = 1; f <= total; f++) {
        if (stop()) { r.error = "cancelled"; return r; }
        bool live = f % ReplayClip::kHashInterval == 0 && size_t(f / ReplayClip::kHashInterval) <= clip.hashes.size();
        if (!live && f % every && f != total) { if (f % 20 == 0 && !to(f)) return r; continue; }
        if (!to(f)) return r;
        uint64_t h = emu->stateHash(); ref[f] = h;
        if (live) { r.straightChecks++; if (h != clip.hashes[size_t(f / ReplayClip::kHashInterval) - 1]) { r.straightMismatch++; if (r.firstMismatch < 0) r.firstMismatch = f; } }
    }
    std::vector<int> pts; for (auto& p : ref) pts.push_back(p.first);
    std::mt19937 rng(1234);
    for (int i = 0; i < 24 && pts.size() > 1; i++) {          // jump around, always leaving from an arbitrary frame: every jump is compared at its target
        if (!to(int(rng() % uint32_t(total)) + 1)) return r;
        int f = pts[rng() % pts.size()]; if (f == n) continue;
        bool back = f < n; if (!to(f)) return r;
        bool same = emu->stateHash() == ref[f]; if (!same && r.firstMismatch < 0) r.firstMismatch = f;
        if (back) { r.backwardChecks++; r.backwardMismatch += !same; } else { r.forwardChecks++; r.forwardMismatch += !same; }
    }
    r.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    r.ok = !(r.straightMismatch || r.backwardMismatch || r.forwardMismatch) && r.straightChecks + r.backwardChecks + r.forwardChecks > 0;
    return r;
}

// ---- player ------------------------------------------------------------------------------------------------------------------------
ReplayPlayer::ReplayPlayer(std::shared_ptr<const ReplayClip> clip, std::string rom, const Settings& base, bool audio)
    : m_clip(std::move(clip)), m_rom(std::move(rom)), m_base(base), m_audio(audio) {
    m_volume = base.snd_mute ? 0 : base.snd_volume; m_thread = std::thread([this] { run(); });
}
ReplayPlayer::~ReplayPlayer() { { std::lock_guard l(m_mutex); m_quit = true; } m_cv.notify_all(); if (m_thread.joinable()) m_thread.join(); }
QString ReplayPlayer::error() const { std::lock_guard l(m_mutex); return m_error; }
void ReplayPlayer::play() { { std::lock_guard l(m_mutex); if (frame() >= frameCount() - 1) { m_target = 0; m_seeking = true; } m_playing = true; } m_cv.notify_all(); }
void ReplayPlayer::pause() { { std::lock_guard l(m_mutex); m_playing = false; } m_cv.notify_all(); }
void ReplayPlayer::seek(int f) { { std::lock_guard l(m_mutex); m_target = std::clamp(f, 0, frameCount() - 1); m_seeking = true; } m_cv.notify_all(); }
void ReplayPlayer::step(int n) { { std::lock_guard l(m_mutex); m_playing = false; m_target = std::clamp(frame() + n, 0, frameCount() - 1); m_seeking = true; } m_cv.notify_all(); }

double ReplayPlayer::phaseTime(Clock::time_point now) const {     // emulated time being shown: packet n covers (n-1, n]
    if (!m_line.valid()) return 0;
    if (!m_moving) return m_line.n();
    return m_line.n() - 1 + std::clamp(std::chrono::duration<double>(now - m_shownAt).count() / kFrameSec, 0.0, 1.0);
}
double ReplayPlayer::shownTime() const { std::lock_guard l(m_mutex); return std::max(0.0, phaseTime(Clock::now()) - 1); }
void ReplayPlayer::latest(PacketPtr& prev, PacketPtr& cur, double& phase) { std::lock_guard l(m_mutex); m_line.at(phaseTime(Clock::now()), prev, cur, phase); }

bool ReplayPlayer::emulate(bool picture) {
    PacketPtr p = m_emu->runFrame(m_clip->inputs[size_t(m_n)], picture); m_n++;
    if (picture) { p = m_start.fix(p, m_n - 1); std::lock_guard l(m_mutex); m_line.push(p, m_n); m_shownAt = Clock::now(); }
    replaySync(*m_emu, m_n);
    if (m_keys.wants(m_n)) { std::vector<uint8_t> s; if (replaySave(*m_emu, s)) m_keys.add(m_n, std::move(s)); }
    return true;
}
bool ReplayPlayer::runTo(int n) {                                 // false: interrupted by a newer request or an error
    int want = m_target.load(), at; int from = std::max(0, n - kPictureLead);
    auto* s = m_keys.best(from, &at);
    if (n < m_n || at > m_n || (n == m_n && !m_line.valid())) {   // backward, or a keyframe is closer than the current position
        std::string e; auto& src = s ? *s : m_clip->state;
        if (!replayLoad(*m_emu, src, at, &e)) { std::lock_guard l(m_mutex); m_error = "Seeking failed: " + QString::fromStdString(e); m_failed = true; return false; }
        m_n = at;
    }
    // Hold the old picture until the new one is complete
    PacketTimeline line; { std::lock_guard l(m_mutex); if (m_line.valid() && m_line.n() == m_n) line = m_line; }
    while (m_n < n) {
        if (m_quit || m_target.load() != want) return false;
        bool pic = m_n >= from; PacketPtr p = m_emu->runFrame(m_clip->inputs[size_t(m_n)], pic); m_n++;
        if (pic) line.push(m_start.fix(p, m_n - 1), m_n);
        replaySync(*m_emu, m_n);
        if (m_keys.wants(m_n)) { std::vector<uint8_t> k; if (replaySave(*m_emu, k)) m_keys.add(m_n, std::move(k)); }
    }
    std::lock_guard l(m_mutex); m_line = line; m_shownAt = Clock::now(); return true;
}
bool ReplayPlayer::waitSeek(int ms) {
    auto end = Clock::now() + std::chrono::milliseconds(ms);
    while (Clock::now() < end) { if (m_failed) return false; if (m_ready && !m_seeking) return true; std::this_thread::sleep_for(std::chrono::milliseconds(1)); }
    return false;
}
uint64_t ReplayPlayer::hashNow() {
    std::unique_lock l(m_mutex); m_hashWanted = true; m_cv.notify_all();
    while (m_hashWanted && !m_failed && !m_quit) { l.unlock(); std::this_thread::sleep_for(std::chrono::milliseconds(1)); l.lock(); }
    return m_hash;
}
void ReplayPlayer::run() {
    QString e; m_emu = openReplaySession(*m_clip, m_rom, m_base, &e, &m_start);
    if (!m_emu) { std::lock_guard l(m_mutex); m_error = e; m_failed = true; m_seeking = false; m_playing = false; return; }
    int rate = std::max(8000, m_emu->info().sampleRate); SDL_AudioDeviceID dev = 0; bool sdl = false;
    if (m_audio && (sdl = SDL_InitSubSystem(SDL_INIT_AUDIO) == 0)) {
        SDL_AudioSpec want{}, have{}; want.freq = rate; want.format = AUDIO_S16SYS; want.channels = 2; want.samples = 512;
        dev = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0); if (dev) SDL_PauseAudioDevice(dev, 0);
    }
#ifdef _WIN32
    timeBeginPeriod(1); SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);   // like the live game: full speed on a busy PC
#endif
    m_ready = true;
    const double frameBytes = rate * 4 * kFrameSec, goal = std::max(3.0, m_base.snd_latency / 1000.0 / kFrameSec) * frameBytes;
    auto next = Clock::now(); bool running = false;
    while (!m_quit) {
        if (m_seeking) {
            if (dev) SDL_ClearQueuedAudio(dev);
            { std::lock_guard l(m_mutex); m_moving = false; }
            running = false; int want = m_target; if (want < 0) want = m_frame;
            if (runTo(want + 1)) { std::lock_guard l(m_mutex); m_frame = want; if (m_target.load() == want) { m_target = -1; m_seeking = false; } }
            else if (m_failed) { m_seeking = false; m_playing = false; break; }
            continue;
        }
        if (m_hashWanted) { uint64_t h = m_emu->stateHash(); std::lock_guard l(m_mutex); m_hash = h; m_hashWanted = false; }
        if (!m_playing || m_n >= m_clip->frameCount) {
            std::unique_lock l(m_mutex);
            if (m_n >= m_clip->frameCount) m_playing = false;
            m_moving = false; running = false; if (dev) SDL_ClearQueuedAudio(dev);
            m_cv.wait(l, [&] { return m_quit || m_seeking || m_hashWanted || m_playing; });
            continue;
        }
        if (!running) { running = true; next = Clock::now(); std::lock_guard l(m_mutex); m_moving = true; }
        emulate(true); m_frame = m_n - 1;
        double step = kFrameSec;
        if (dev) {
            std::vector<int16_t> a; { std::lock_guard l(m_mutex); PacketPtr p, c; double ph; m_line.at(0, p, c, ph); if (c) a = c->audio; }
            int vol = std::clamp(m_volume.load(), 0, 100); if (vol != 100) for (auto& s : a) s = int16_t(s * vol / 100);
            if (!a.empty()) SDL_QueueAudio(dev, a.data(), Uint32(a.size() * 2));
            double q = SDL_GetQueuedAudioSize(dev);
            if (q > goal * 6) SDL_ClearQueuedAudio(dev);                                  // device stalled
            step *= 1 + std::clamp((q - goal) / goal, -1.0, 1.0) * 0.01;                  // follow the sound card's clock
        }
        next += std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(step));
        auto now = Clock::now(); if (now > next + std::chrono::milliseconds(250)) next = now;     // short stalls are made up, a PC that is too slow is not
        std::unique_lock l(m_mutex); m_cv.wait_until(l, next, [&] { return m_quit || m_seeking || !m_playing; });
    }
    if (dev) SDL_CloseAudioDevice(dev);
    if (sdl) SDL_QuitSubSystem(SDL_INIT_AUDIO);
    m_emu.reset();
#ifdef _WIN32
    timeEndPeriod(1);
#endif
}
}
