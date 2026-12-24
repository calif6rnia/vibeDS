// Renders a clip to an H.264/AAC mp4 in the background: own emulator instance, own GL context, ffmpeg.exe as a child process. OWNER: replay.
#pragma once
#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <QOffscreenSurface>
#include "ReplayFile.h"
namespace duo {
class ProfileRuntime;
struct ExportOptions {
    int width = 1280, height = 720, fps = 60;
    bool ui = true;                       // game UI (2D layers) and the second screen as laid out in the app; false = only the 3D world
    bool standard = false;                // original picture instead of the remastered one
    QString encoder;                      // "" = automatic, or an ffmpeg H.264 encoder name
};
struct ExportCheck { bool ok = false; double duration = 0, audioDuration = 0; int videoFrames = 0; bool hasVideo = false, hasAudio = false; int width = 0, height = 0; double fps = 0; QString error; };

class ReplayExporter {
public:
    // Create on the GUI thread (offscreen surface). settings = the picture to render (user's graphics settings), profile may be null
    ReplayExporter(std::shared_ptr<const ReplayClip> clip, std::string romPath, Settings settings, std::shared_ptr<const ProfileRuntime> profile, QString output, ExportOptions options);
    ~ReplayExporter();                    // cancels and waits
    void start(); void cancel() { m_cancel = true; } void wait() { if (m_thread.joinable()) m_thread.join(); }
    bool running() const { return m_running; } bool ok() const { return m_ok; } double progress() const { return m_progress; }
    QString stage() const { std::lock_guard l(m_mutex); return m_stage; }
    QString result() const { std::lock_guard l(m_mutex); return m_result; }        // set when finished: summary or error
    QString output() const { return m_output; }
    ExportCheck check() const { return m_check; }                                   // valid when finished
    static QString findFfmpeg();
    static ExportCheck probe(const QString& ffmpeg, const QString& file);
private:
    void run(); bool work(QString* err); void stage(const QString& s) { std::lock_guard l(m_mutex); m_stage = s; }
    std::shared_ptr<const ReplayClip> m_clip; std::string m_rom; Settings m_set; std::shared_ptr<const ProfileRuntime> m_profile; QString m_output; ExportOptions m_opt;
    std::unique_ptr<QOffscreenSurface> m_surface; std::thread m_thread; mutable std::mutex m_mutex; QString m_stage, m_result; ExportCheck m_check;
    std::atomic<bool> m_cancel{false}, m_running{false}, m_ok{false}; std::atomic<double> m_progress{0};
};
// Streams 16-bit stereo PCM to a 48 kHz WAV whose length is exactly `seconds`: sound can never drift against the picture.
class ExactAudio {
public:
    static bool convert(const QString& rawPath, qint64 srcFrames, double seconds, const QString& wavPath, QString* err);
};
}
