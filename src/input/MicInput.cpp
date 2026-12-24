#include "MicInput.h"
#include <QFileInfo>
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <cstring>
namespace duo {
MicInput::MicInput(QObject* p) : QObject(p) {
    timer_.setInterval(50);
    connect(&timer_, &QTimer::timeout, this, [this] {
        if (SDL_GetTicks64() - (Uint64)lastFrame_.load() > 150) { InputFrame f; next(f, false); }     // no game is taking samples: the meter still shows the source
        const double l = level(); if (std::abs(l - shown_) > 0.002) { shown_ = l; emit levelChanged(); }
    });
}
MicInput::~MicInput() { closeDevice(); }
double MicInput::level() const { return std::min(1.0, double(peak_.load())); }
void MicInput::setPreview(bool on) { if (preview_ == on) return; preview_ = on; if (on) timer_.start(); else timer_.stop(); update(); emit previewChanged(); }
void MicInput::setGameRunning(bool on) { if (game_ == on) return; game_ = on; update(); }
void MicInput::setSettings(const Settings& s) {
    int was; { std::lock_guard l(m_); was = source_; source_ = s.snd_mic; gain_ = std::clamp(s.snd_mic_gain, 0.0, 8.0); }
    if (s.snd_mic_file != path_) {
        path_ = s.snd_mic_file; std::vector<int16_t> w; QString e; info_.clear(); error_.clear();
        if (!path_.isEmpty()) { if (readWav(path_, w, &e)) info_ = QFileInfo(path_).fileName() + QString("  \u00b7  %1 s").arg(w.size() / kRate, 0, 'f', 1); else error_ = e; }
        { std::lock_guard l(m_); wav_.swap(w); wavPos_ = 0; } emit statusChanged();
    }
    if (was != s.snd_mic) update();
}
bool MicInput::readWav(const QString& path, std::vector<int16_t>& out, QString* err) {
    auto fail = [&](const char* t) { if (err) *err = QString::fromUtf8(t); return false; };
    const QFileInfo fi(path); if (!fi.isFile()) return fail("The sound file was not found."); if (fi.size() > 64 * 1024 * 1024) return fail("The sound file is too large (64 MB at most).");
    SDL_AudioSpec s{}; Uint8* b = nullptr; Uint32 n = 0; if (!SDL_LoadWAV(path.toUtf8().constData(), &s, &b, &n)) return fail("This is not a WAV file that can be read.");
    auto* c = SDL_NewAudioStream(s.format, s.channels, s.freq, AUDIO_S16SYS, 1, int(std::lround(kRate)));
    if (c && SDL_AudioStreamPut(c, b, int(n)) == 0) { SDL_AudioStreamFlush(c); const int g = SDL_AudioStreamAvailable(c); out.resize(size_t(std::max(g, 0)) / 2); const int got = SDL_AudioStreamGet(c, out.data(), int(out.size() * 2)); out.resize(size_t(std::max(got, 0)) / 2); }
    if (c) SDL_FreeAudioStream(c); SDL_FreeWAV(b);
    return out.empty() ? fail("The sound file is empty.") : true;
}
void MicInput::chooseFile(const QUrl& u) {
    const QString p = u.isLocalFile() ? u.toLocalFile() : u.toString(); std::vector<int16_t> t; QString e;
    if (!readWav(p, t, &e)) { emit notice(e); return; }
    emit fileChosen(p);
}
void MicInput::restart() { std::lock_guard l(m_); wavPos_ = 0; }
void MicInput::capture(void* self, unsigned char* d, int bytes) {
    auto* t = static_cast<MicInput*>(self); auto* c = static_cast<SDL_AudioStream*>(t->cvt_); if (!c || SDL_AudioStreamPut(c, d, bytes) != 0) return;
    int16_t b[2048]; int g; std::lock_guard l(t->m_);
    while ((g = SDL_AudioStreamGet(c, b, sizeof b)) > 0) t->ring_.insert(t->ring_.end(), b, b + g / 2);
    if (t->ring_.size() > 6400) t->ring_.erase(t->ring_.begin(), t->ring_.end() - 2400);        // the game does not listen: keep only the newest moment
}
void MicInput::closeDevice() {
    if (dev_) { SDL_CloseAudioDevice(dev_); dev_ = 0; SDL_QuitSubSystem(SDL_INIT_AUDIO); }
    if (cvt_) { SDL_FreeAudioStream(static_cast<SDL_AudioStream*>(cvt_)); cvt_ = nullptr; }
    std::lock_guard l(m_); ring_.clear(); primed_ = false;
}
void MicInput::update() {
    int src; { std::lock_guard l(m_); src = source_; }
    const bool want = src == 2 && (game_ || preview_); if (want == (dev_ != 0)) { if (!want && src != 2 && info_.isEmpty() && path_.isEmpty() && !error_.isEmpty()) { error_.clear(); emit statusChanged(); } return; }
    if (!want) { closeDevice(); emit statusChanged(); return; }
    error_.clear(); if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) { error_ = "Windows sound is not available."; emit statusChanged(); return; }
    SDL_AudioSpec w{}, h{}; w.freq = 48000; w.format = AUDIO_S16SYS; w.channels = 1; w.samples = 512; w.callback = capture; w.userdata = this;
    const auto dev = SDL_OpenAudioDevice(nullptr, 1, &w, &h, SDL_AUDIO_ALLOW_FREQUENCY_CHANGE | SDL_AUDIO_ALLOW_CHANNELS_CHANGE);
    if (!dev) { SDL_QuitSubSystem(SDL_INIT_AUDIO); error_ = "No microphone could be opened. Check that one is connected and that Windows lets apps use it."; emit statusChanged(); return; }
    cvt_ = SDL_NewAudioStream(h.format, h.channels, h.freq, AUDIO_S16SYS, 1, int(std::lround(kRate))); dev_ = dev; SDL_PauseAudioDevice(dev, 0); emit statusChanged();
}
void MicInput::next(InputFrame& in, bool blow) {
    float pk = 0;
    {
        std::lock_guard l(m_); carry_ += kPerFrame; const int n = int(carry_); carry_ -= n;
        const bool file = source_ == 1 && !wav_.empty(), pc = source_ == 2 && dev_;
        if (file || pc) {
            auto v = std::make_shared<std::vector<int16_t>>(size_t(n) + 1, int16_t(0)); auto put = [&](int i, int x) { x = std::clamp(int(std::lround(x * gain_)), -32768, 32767); (*v)[size_t(i)] = int16_t(x); pk = std::max(pk, std::abs(x) / 32768.f); };
            if (file) { for (int i = 0; i < n; i++) { put(i, wav_[wavPos_]); if (++wavPos_ >= wav_.size()) wavPos_ = 0; } }
            else {
                if (!primed_ && ring_.size() >= 1600) primed_ = true;           // two frames in reserve against gaps
                if (primed_) { const int k = std::min<int>(n, int(ring_.size())); for (int i = 0; i < k; i++) put(i, ring_[size_t(i)]); ring_.erase(ring_.begin(), ring_.begin() + k); if (k < n) primed_ = false; }
            }
            v->back() = (*v)[size_t(n) - 1]; in.mic = std::move(v);
        }
        if (blow) { seed_ ^= seed_ << 13; seed_ ^= seed_ >> 17; seed_ ^= seed_ << 5; in.blow = seed_; pk = std::max(pk, 0.9f); }
    }
    const float old = peak_.load() * 0.85f; peak_ = std::max(pk, old < 0.001f ? 0.f : old);
}
void MicInput::fill(InputFrame& in, bool blow) { lastFrame_ = int64_t(SDL_GetTicks64()); next(in, blow); }
}
