#include "core/ScenePacer.h"
#include "SessionController.h"
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QImage>
#include <SDL.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#ifdef _WIN32
#include <windows.h>
#include <timeapi.h>
#endif
namespace duo {
using Clock = std::chrono::steady_clock;
static constexpr double kFps = 59.8260982880808;
namespace {
// Ring of stereo frames, resampled with a 4 point cubic on output. Its fill level steers the ratio by at most 0.5 %.
struct AudioRing {
    std::mutex m; std::vector<int16_t> b = std::vector<int16_t>(2 * 32768); size_t r = 0, n = 0;
    double frac = 0, ratio = 1; int target = 3072; bool primed = false; float gain = 0, want = 0.8f; int16_t l0 = 0, r0 = 0;
    long underruns = 0, dropped = 0, pulled = 0; int minLevel = 1 << 30, maxLevel = 0; // diagnostics, reset by clear()
    double levelSum = 0; long levelCount = 0; int period = 512, extra = 0; bool live = false, skipped = false; float fade = 0, dl = 0, dr = 0; // live: a game is running, so running dry is a fault
    size_t cap() const { return b.size() / 2; }
    int goalLevel() const { return target + extra; } // extra: grows when the PC stalls, shrinks again in calm play
    int latency() { std::lock_guard l(m); return goalLevel(); }
    void push(const int16_t* s, int f) {
        std::lock_guard l(m); const int lim = std::min<int>(target * 3, (int)cap() - 1);
        if (live && primed && (int)n > goalLevel() + 2400) { const size_t cut = n - goalLevel(); r = (r + cut) % cap(); n -= cut; dropped += (long)cut; fade = 0; } // sound must not trail the picture: catch up at once, blended
        for (int i = 0; i < f; i++) {
            if ((int)n >= lim) { r = (r + 1) % cap(); n--; dropped++; }
            if (skipped && n) { const size_t e = (r + n + cap() - 1) % cap(); dl = float(b[2 * e] - s[0]); dr = float(b[2 * e + 1] - s[1]); skipped = false; } // join over a gap without a click
            size_t w = (r + n) % cap(); n++;
            b[2 * w] = (int16_t)std::clamp(s[2 * i] + dl, -32768.f, 32767.f); b[2 * w + 1] = (int16_t)std::clamp(s[2 * i + 1] + dr, -32768.f, 32767.f);
            dl *= 0.98f; dr *= 0.98f; if (std::abs(dl) < 1) dl = 0; if (std::abs(dr) < 1) dr = 0;
        }
    }
    bool wantsFrame() { std::lock_guard l(m); if ((int)n < goalLevel() + 400) return true; skipped = true; return false; } // fast forward: keep only as much sound as is played
    void setLive(bool on) { std::lock_guard l(m); if (on && !live && (int)n < goalLevel()) primed = false; live = on; }
    void clear() { std::lock_guard l(m); n = 0; primed = false; skipped = false; dl = dr = 0; levelSum = 0; levelCount = 0; frac = 0; underruns = dropped = pulled = 0; minLevel = 1 << 30; maxLevel = 0; }
    void setGain(const Settings& s) { std::lock_guard l(m); want = s.snd_mute ? 0.f : std::pow(std::clamp(s.snd_volume, 0, 100) / 100.f, 1.6f); }
    void setLatency(int ms) { std::lock_guard l(m); target = std::clamp(ms, 20, 200) * 48; }
    void pull(int16_t* o, int f) {
        std::lock_guard l(m);
        if (extra > 0) extra--;
        if (!primed && (int)n >= goalLevel()) { primed = true; fade = 0; }
        if (primed && live) { levelSum += n; levelCount++; minLevel = std::min(minLevel, (int)n); maxLevel = std::max(maxLevel, (int)n); } pulled += f;
        const double e = ((double)n - goalLevel()) / goalLevel(), goal = 1 + std::clamp(e * 0.01, -0.005, 0.005);
        ratio += (goal - ratio) * 0.05;
        for (int i = 0; i < f; i++) {
            float L = l0, R = r0;
            if (primed && n >= 3) {
                const size_t c0 = 2 * r, c1 = 2 * ((r + 1) % cap()), c2 = 2 * ((r + 2) % cap()); const float t = (float)frac;
                auto cubic = [&](int k, float& past) { const float y0 = past, y1 = b[c0 + k], y2 = b[c1 + k], y3 = b[c2 + k]; return y1 + 0.5f * t * (y2 - y0 + t * (2 * y0 - 5 * y1 + 4 * y2 - y3 + t * (3 * (y1 - y2) + y3 - y0))); };
                float pl = b[2 * ((r + cap() - 1) % cap())], pr = b[2 * ((r + cap() - 1) % cap()) + 1];
                L = cubic(0, pl); R = cubic(1, pr);
                if (fade < 1) { L = l0 * (1 - fade) + L * fade; R = r0 * (1 - fade) + R * fade; fade += 1 / 256.f; }
                frac += ratio; while (frac >= 1 && n) { frac -= 1; r = (r + 1) % cap(); n--; }
            } else { if (primed && live) { underruns++; extra = std::min(extra + 480, 2400); } primed = false; L *= 0.995f; R *= 0.995f; } // fade out instead of clicking on underrun
            l0 = (int16_t)std::clamp(L, -32768.f, 32767.f); r0 = (int16_t)std::clamp(R, -32768.f, 32767.f); gain += (want - gain) * 0.002f;
            o[2 * i] = (int16_t)std::clamp(L * gain, -32768.f, 32767.f); o[2 * i + 1] = (int16_t)std::clamp(R * gain, -32768.f, 32767.f);
        }
    }
};
void sdlCb(void* u, Uint8* s, int len) { ((AudioRing*)u)->pull((int16_t*)s, len / 4); }
// Windows' multimedia scheduling for the emulation thread: a busy PC must not starve the sound. Off while fast forwarding (it caps CPU use).
struct MmBoost {
#ifdef _WIN32
    HMODULE lib = LoadLibraryW(L"avrt.dll"); HANDLE h = nullptr;
    template <class F> F fn(const char* n) { return lib ? reinterpret_cast<F>(reinterpret_cast<void*>(GetProcAddress(lib, n))) : nullptr; }
    void set(bool on) {
        if (tried == on) return;
        tried = on;
        if (on) { DWORD task = 0; if (auto f = fn<HANDLE(WINAPI*)(LPCWSTR, LPDWORD)>("AvSetMmThreadCharacteristicsW")) h = f(L"Games", &task); if (h) if (auto f = fn<BOOL(WINAPI*)(HANDLE, int)>("AvSetMmThreadPriority")) f(h, 1); }
        else if (h) { if (auto f = fn<BOOL(WINAPI*)(HANDLE)>("AvRevertMmThreadCharacteristics")) f(h); h = nullptr; }
    }
    ~MmBoost() { if (h) set(false); if (lib) FreeLibrary(lib); }
    bool tried = false;
#else
    void set(bool) {}
#endif
};
enum { Idle, Loading, Running, Paused, Error };
}
struct SessionController::Impl {
    SessionController* q; QString dataDir, rom, save, title, subtitle, icon, code, stage, error; GbaCard card; // guarded by tm
    std::atomic<int> st{Idle}; std::atomic<double> prog{0};
    std::thread th; std::atomic<bool> quit{false}, ff{false}, paused{false}; std::atomic<int> steps{0};
    std::mutex qm; std::condition_variable cv; std::deque<std::function<void(EmuSession&)>> jobs;
    std::mutex im; InputFrame input; std::function<InputFrame()> provider; std::function<void(EmuSession&, const InputFrame&, const PacketPtr&)> after;
    std::mutex sm; Settings set; bool setDirty = true, patchDirty = false; std::vector<std::array<uint32_t, 2>> patches;
    std::mutex pm; PacketPtr prev, cur; Clock::time_point curAt; double interval = 1 / 30.; std::function<bool(PacketPtr&, PacketPtr&, double&)> source;
    std::atomic<double> emuFps{0}, fps{0}, sceneFps{0}; std::atomic<int> presented{0};
    std::atomic<bool> smooth{true}; double picAge = 0, picGap = 0; long picCount = 0; Clock::time_point picLast; // guarded by pm: how old the shown moment is, time between shown pictures (s)
    // Scenes one frame ahead of the console, see latestPackets(). Guarded by pm.
    PacketPtr to; ScenePacer pacer; int calm = 0, screens = -1; // which moment is shown: ScenePacer.h
    std::atomic<bool> lowDelay{false}; std::vector<std::shared_ptr<FramePacket>> spare;
    Clock::time_point shown, asked; double gap = 1 / 60.;
    void lookAhead(const PacketPtr& p, bool discont, Clock::time_point now) {
        const int f = (p->top.has3D ? 1 : 0) | (p->bottom.has3D ? 2 : 0) | (p->top.bitmapDisplay ? 4 : 0) | (p->bottom.bitmapDisplay ? 8 : 0);
        if (discont || !p->scene || (to && to->generation != p->generation)) { to = nullptr; pacer.reset(); calm = 0; }
        calm = f == screens && (f == 1 || f == 2) ? calm + 1 : 0; screens = f; // both screens in turn, or a captured picture: scene and screen belong together
        pacer.frame(std::chrono::duration<double>(now.time_since_epoch()).count()); // every emulated frame is a tick of its clock
        const auto& s = p->next ? p->next : p->scene; if (discont || !s || (to && to->scene->sceneId == s->sceneId)) return;
        std::shared_ptr<FramePacket> c; for (auto& x : spare) if (x.use_count() == 1) { c = x; break; }
        if (!c) { c = std::make_shared<FramePacket>(); if (spare.size() < 12) spare.push_back(c); }
        c->frame = p->frame; c->generation = p->generation; c->scene = s; to = c; pacer.scene(c);
    }
    AudioRing ring; SDL_AudioDeviceID dev = 0; std::mutex tm, am; Clock::time_point fpsT = Clock::now();

    void setState(int s) { st = s; QMetaObject::invokeMethod(q, [this] { emit q->stateChanged(); }, Qt::QueuedConnection); }
    void openAudio(const Settings& s) {
        ring.setLatency(s.snd_latency); ring.setGain(s); std::lock_guard l(am);
        if (dev) return;
        if (!SDL_WasInit(SDL_INIT_AUDIO) && SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) return;
        SDL_AudioSpec w{}, h{}; w.freq = 48000; w.format = AUDIO_S16SYS; w.channels = 2; w.samples = 512; w.callback = sdlCb; w.userdata = &ring;
        dev = SDL_OpenAudioDevice(nullptr, 0, &w, &h, 0); if (dev) { { std::lock_guard k(ring.m); if (h.samples) ring.period = h.samples; } SDL_PauseAudioDevice(dev, 0); }
    }
    void publish(const PacketPtr& p, bool discont) {
        auto now = Clock::now(); std::lock_guard l(pm);
        auto id = [](const PacketPtr& x) { return x && x->scene ? x->scene->sceneId : 0; }; lookAhead(p, discont, now);
        if (discont || !cur || cur->generation != p->generation || !id(cur) || !id(p)) { prev = cur = p; curAt = now; return; }
        if (id(cur) != id(p)) {
            double dt = std::chrono::duration<double>(now - curAt).count();
            if (dt < 0.2 && !paused) interval += (std::clamp(dt, 0.008, 0.1) - interval) * 0.25;
            prev = cur; curAt = now;
        }
        cur = p;
    }
    void drain(EmuSession& e) { std::deque<std::function<void(EmuSession&)>> j; { std::lock_guard l(qm); j.swap(jobs); } for (auto& f : j) f(e); }
    void tick() {
        auto n = Clock::now(); double el = std::chrono::duration<double>(n - fpsT).count();
        if (el > 0.4) { fps = presented.exchange(0) / el; fpsT = n; }
        QMetaObject::invokeMethod(q, [this] { emit q->statsChanged(); }, Qt::QueuedConnection);
    }
    void progress(double v, const char* s) {
        prog = v; { std::lock_guard l(tm); stage = QString::fromUtf8(s); }
        QMetaObject::invokeMethod(q, [this] { emit q->loadChanged(); }, Qt::QueuedConnection);
    }
    void loop(EmuSession& e, Settings s) {
        MmBoost boost; auto next = Clock::now(), statT = next; int frames = 0, scenes = 0; uint64_t lastScene = 0, gen = e.generation(), total = 0;
        const auto period = std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(1 / kFps));
        while (!quit) {
            drain(e); if (quit) break;
            bool sd, pd; std::vector<std::array<uint32_t, 2>> pt; { std::lock_guard l(sm); sd = setDirty; pd = patchDirty; setDirty = patchDirty = false; if (sd) s = set; if (pd) pt = patches; }
            if (sd) { e.setSettings(s); openAudio(s); }
            if (pd) e.setPatches(pt);
            if (e.generation() != gen) { gen = e.generation(); ring.clear(); next = Clock::now(); if (paused && steps == 0) steps = 1; } // show the loaded state while paused
            bool step = false;
            if (paused) {
                ring.setLive(false);
                if (steps > 0) { steps--; step = true; }
                else {
                    { std::unique_lock l(qm); cv.wait_for(l, std::chrono::milliseconds(30), [&] { return quit || !jobs.empty() || !paused || steps > 0; }); }
                    next = Clock::now(); if (next - statT > std::chrono::milliseconds(500)) { emuFps = sceneFps = 0; statT = next; frames = scenes = 0; tick(); }
                    continue;
                }
            }
            if (!step) ring.setLive(true);
            InputFrame in; std::function<InputFrame()> pr; std::function<void(EmuSession&, const InputFrame&, const PacketPtr&)> af;
            { std::lock_guard l(im); in = input; pr = provider; af = after; }
            if (pr) in = pr();
            if (q->onFrame) q->onFrame(e.frameIndex(), in);
            boost.set(!ff); const bool fast = ff && !step; const int speed = std::clamp(s.emu_ff_speed, 1, 16);
            auto p = e.runFrame(in, true);
            if (p) {
                if (af) af(e, in, p);
                if (p->scene && p->scene->sceneId != lastScene) { lastScene = p->scene->sceneId; scenes++; }
                publish(p, fast); // a step keeps the pair, so tracking and motion vectors work while stepping (paused always shows the newest scene)
                if (!step && !p->audio.empty() && (!fast || ring.wantsFrame())) ring.push(p->audio.data(), (int)p->audio.size() / 2);
            }
            total++; frames++;
            if (!e.info().running) { std::lock_guard l(tm); error = "The game switched the console off."; break; }
            auto now = Clock::now(); double el = std::chrono::duration<double>(now - statT).count();
            if (el >= 0.5) { emuFps = frames / el; sceneFps = scenes / el; frames = scenes = 0; statT = now; tick(); }
            next += fast ? period / speed : period;
            const auto slack = std::chrono::microseconds(fast ? 60000 : std::min(120000, int(ring.latency() / 0.048)));
            if (now > next + slack) next = now - slack; // far behind: silence was played meanwhile, so make up only what refills the sound buffer
            else { auto coarse = next - std::chrono::microseconds(1500); if (coarse > now) std::this_thread::sleep_until(coarse); while (Clock::now() < next) std::this_thread::yield(); }
        }
        ring.setLive(false); drain(e); e.flushSave();
    }
    // The game's own start-up up to its first picture belongs to loading: the same frames as always, only not slowed down to 60 per second
    void bootFrames(EmuSession& e) {
        const auto t0 = Clock::now(); const int most = 90;
        for (int i = 0; i < most && !quit && e.info().running && Clock::now() - t0 < std::chrono::milliseconds(700); i++) {
            progress(0.93 + 0.07 * i / most, "Booting the game"); const auto p = e.runFrame(InputFrame{}, true); if (!p) return;
            for (auto* s : {&p->top, &p->bottom}) for (auto v : s->final) if (v != s->final[0]) return;
        }
    }
    void run(QString romPath, QString savePath, GbaCard want) {
#ifdef _WIN32
        timeBeginPeriod(1); SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
#endif
        {
            EmuSession e; Settings s; { std::lock_guard l(sm); s = set; setDirty = false; }
            e.setSettings(s); e.onRumble = [this](int ms) { if (q->onRumble) q->onRumble(ms); };
            const bool hook = !!q->beforeBoot;
            if (hook) e.beforeBoot = [&, this] { return q->beforeBoot(romPath, [this](float f, const char* t) { progress(0.12 + 0.76 * std::clamp(f, 0.f, 1.f), t); }); };
            // load() reports 0..0.55 before the hook and 0.65..1 after it. Building the pack is most of the work of a first launch; the last part belongs to booting
            auto map = [hook](double f) { return !hook ? f : f < 0.6 ? f / 0.55 * 0.12 : 0.88 + (f - 0.65) / 0.35 * 0.05; };
            std::string err; e.setGbaCard(want);
            if (!e.load(romPath.toStdString(), savePath.toStdString(), [&, this](float f, const char* t) { progress(map(f), t); }, &err)) {
                { std::lock_guard l(tm); error = QString::fromStdString(err); } setState(Error);
            } else {
                { std::lock_guard l(tm); code = QString::fromStdString(e.info().gameCode); if (title.isEmpty()) title = QString::fromStdString(e.info().title); card = e.gbaCard(); }
                if (const QString t = QString::fromStdString(e.note()); !t.isEmpty()) QMetaObject::invokeMethod(q, [this, t] { emit q->notice(t); }, Qt::QueuedConnection);
                { std::lock_guard l(sm); if (!patches.empty()) patchDirty = true; }
                ring.clear(); openAudio(s);
                bootFrames(e); progress(1, "Ready");
                if (!quit) { setState(Running); QMetaObject::invokeMethod(q, [this] { emit q->titleChanged(); emit q->launched(); }, Qt::QueuedConnection); }
                loop(e, s); if (!quit) setState(Error);
            }
        }
        { std::lock_guard l(pm); prev = cur = to = nullptr; pacer.reset(); spare.clear(); } ring.clear();
#ifdef _WIN32
        timeEndPeriod(1);
#endif
    }
    void join() { if (th.joinable()) { quit = true; cv.notify_all(); th.join(); } quit = false; std::lock_guard l(qm); jobs.clear(); }
};
SessionController::SessionController(const QString& dd, QObject* p) : QObject(p), d(new Impl) { d->q = this; d->dataDir = dd; }
SessionController::~SessionController() { d->join(); if (d->dev) SDL_CloseAudioDevice(d->dev); }
QString SessionController::state() const { static const char* n[] = {"idle", "loading", "running", "paused", "error"}; return n[d->st]; }
double SessionController::loadProgress() const { return d->prog; }
QString SessionController::loadStage() const { std::lock_guard l(d->tm); return d->stage; }
QString SessionController::error() const { std::lock_guard l(d->tm); return d->st == Error ? d->error : QString(); }
QString SessionController::title() const { std::lock_guard l(d->tm); return d->title; }
QString SessionController::subtitle() const { std::lock_guard l(d->tm); return d->subtitle; }
QString SessionController::gameCode() const { std::lock_guard l(d->tm); return d->code; }
QString SessionController::icon() const { std::lock_guard l(d->tm); return d->icon; }
QString SessionController::romPath() const { std::lock_guard l(d->tm); return d->rom; }
GbaCard SessionController::gbaCard() const { std::lock_guard l(d->tm); return d->card; }
QString SessionController::savePath() const { std::lock_guard l(d->tm); return d->save; }
QString SessionController::dataDir() const { return d->dataDir; }
QString SessionController::statesDir() const { QString c = gameCode(); return d->dataDir + "/states/" + (c.isEmpty() ? QString("none") : c); }
double SessionController::fps() const { return d->fps; }
double SessionController::emuFps() const { return d->emuFps; }
double SessionController::speed() const { return d->emuFps / kFps; }
double SessionController::sceneRate() const { return d->sceneFps; }
bool SessionController::running() const { return d->st == Running || d->st == Paused; }
bool SessionController::fastForward() const { return d->ff; }
void SessionController::setFastForward(bool b) { if (d->ff.exchange(b) != b) emit fastForwardChanged(); }
void SessionController::setMeta(const QString& t, const QString& s, const QString& i) { { std::lock_guard l(d->tm); d->title = t; d->subtitle = s; d->icon = i; } emit titleChanged(); }
bool SessionController::launch(const QString& path0) {
    const QString path = path0.startsWith("file:") ? QUrl(path0).toLocalFile() : path0;
    if (romCheck) if (const QString why = romCheck(path); !why.isEmpty()) { emit notice(why); return false; }
    const bool had = running(); if (had) emit aboutToStop();
    d->join(); d->st = Idle; if (had) emit stopped();
    QString save;
    if (savePathProvider) save = savePathProvider(path);
    if (save.isEmpty()) { // saves live in our own folder; a .sav beside the game is imported once and never written
        const QString key = QFileInfo(path).completeBaseName(), side = QFileInfo(path).absolutePath() + "/" + key + ".sav";
        QDir().mkpath(d->dataDir + "/saves"); save = d->dataDir + "/saves/" + key + ".sav";
        if (!QFile::exists(save) && QFile::exists(side)) QFile::copy(side, save);
    }
    const GbaCard card = gbaCardProvider ? gbaCardProvider(path) : GbaCard{};
    { std::lock_guard l(d->tm); d->card = {}; if (d->rom != path && had) { d->title.clear(); d->subtitle.clear(); d->icon.clear(); } d->rom = path; d->save = save; d->error.clear(); d->stage = "Opening the game"; d->code.clear(); }
    d->paused = false; d->steps = 0; d->ff = false; d->prog = 0; d->st = Loading;
    emit titleChanged(); emit loadChanged(); emit fastForwardChanged(); emit stateChanged();
    d->th = std::thread([this, path, save, card] { d->run(path, save, card); }); return true;
}
void SessionController::stop() {
    if (d->st == Idle) return;
    if (running()) emit aboutToStop();
    d->join(); d->st = Idle; { std::lock_guard l(d->tm); d->error.clear(); } emit stateChanged(); emit stopped();
}
void SessionController::setPaused(bool b) { if (!running() || d->paused.exchange(b) == b) return; d->st = b ? Paused : Running; d->cv.notify_all(); emit stateChanged(); }
void SessionController::togglePause() { setPaused(!d->paused); }
void SessionController::reset() { invokeOnEmu([](EmuSession& e) { e.reset(); }); }
void SessionController::stepFrame() { if (!running()) return; setPaused(true); d->steps++; d->cv.notify_all(); }
bool SessionController::importSave(const QUrl& u) {
    std::string err; bool ok = false; const QString p = u.isLocalFile() ? u.toLocalFile() : u.toString();
    const bool ran = invokeOnEmuSync([&](EmuSession& e) { ok = e.importSave(p.toStdString(), &err); });
    emit notice(!ran ? tr("Start the game first") : ok ? tr("Save imported") : QString::fromStdString(err)); return ran && ok;
}
QString SessionController::screenshot() {
    PacketPtr p; { std::lock_guard l(d->pm); p = d->cur; } if (!p) return {};
    QImage im(256, 384, QImage::Format_RGBX8888);
    for (int y = 0; y < 192; y++) { memcpy(im.scanLine(y), p->top.final.data() + y * 256, 1024); memcpy(im.scanLine(y + 192), p->bottom.final.data() + y * 256, 1024); }
    const QString dir = d->dataDir + "/screenshots"; QDir().mkpath(dir);
    const QString f = dir + "/" + gameCode() + "_" + QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss_zzz") + ".png"; return im.save(f) ? f : QString();
}
void SessionController::setSettings(const Settings& s) { d->lowDelay = s.disp_lowdelay; d->smooth = s.gfx_interp && !s.disp_lowdelay; std::lock_guard l(d->sm); d->set = s; d->setDirty = true; }
void SessionController::setPatches(const std::vector<std::array<uint32_t, 2>>& c) { std::lock_guard l(d->sm); d->patches = c; d->patchDirty = true; }
void SessionController::setInput(const InputFrame& i) { std::lock_guard l(d->im); d->input = i; }
void SessionController::setInputProvider(std::function<InputFrame()> f) { std::lock_guard l(d->im); d->provider = std::move(f); }
void SessionController::setOnFrame(std::function<void(EmuSession&, const InputFrame&, const PacketPtr&)> f) { std::lock_guard l(d->im); d->after = std::move(f); }
void SessionController::setPacketSource(std::function<bool(PacketPtr&, PacketPtr&, double&)> f) { std::lock_guard l(d->pm); d->source = std::move(f); }
void SessionController::latestPackets(PacketPtr& a, PacketPtr& b, double& ph, PacketPtr* ahead) {
    std::function<bool(PacketPtr&, PacketPtr&, double&)> src; { std::lock_guard l(d->pm); src = d->source; }
    if (src && src(a, b, ph)) return;
    std::lock_guard l(d->pm); a = d->prev; b = d->cur; ph = 1; if (!a || a == b || d->paused) { d->picLast = {}; return; }
    auto now = Clock::now(); auto sec = [](Clock::duration t) { return std::chrono::duration<double>(t).count(); };
    if (!oldPacing) { // The render thread asks at slightly uneven times while the monitor shows the pictures evenly: use an even clock that follows the real one
        const double g = sec(now - d->asked); d->asked = now; if (g > 0.001 && g < 0.05) d->gap += (g - d->gap) * 0.05;
        const auto even = d->shown + std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(d->gap)); const double off = sec(now - even);
        d->shown = std::abs(off) < 0.5 * d->gap ? even + std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(0.15 * off)) : now; now = d->shown;
    }
    double since = sec(now - d->curAt); ph = std::clamp(since / d->interval, 0.0, 1.0);
    if (ahead && !oldPacing && d->calm >= 8 && d->to && d->pacer.ready() && d->to->generation == b->generation && b->scene && d->to->scene->sceneId >= b->scene->sceneId) {
        PacketPtr c; const double t = sec(now.time_since_epoch()); d->pacer.at(t, a, c, ph); if (!d->smooth) { a = c = d->to; ph = 1; } *ahead = c; since = d->pacer.sinceScene(t); if (d->picCount && since >= 0.15) d->picLast = {};
        if (since < 0.15) { const double k = d->picCount++ < 20 ? 0.2 : 0.02, age = std::max(0.0, (d->smooth ? d->pacer.age(t) : since) - 1 / kFps); d->picAge += (age - d->picAge) * k;
            if (d->picLast != Clock::time_point{}) { const double g = sec(now - d->picLast); if (g < 0.2) d->picGap += (g - d->picGap) * k; } d->picLast = now; }
        return;
    }
    if (since < 0.1) { // moving 3D: the shown moment lies (1 - phase) of a scene interval before the newest scene
        const double k = d->picCount++ < 20 ? 0.2 : 0.02, age = since + (d->smooth ? (1 - ph) * d->interval : 0); d->picAge += (age - d->picAge) * k;
        if (d->picLast != Clock::time_point{}) { const double g = std::chrono::duration<double>(now - d->picLast).count(); if (g < 0.2) d->picGap += (g - d->picGap) * k; } d->picLast = now;
    }
}
void SessionController::invokeOnEmu(std::function<void(EmuSession&)> f) { if (!running()) return; { std::lock_guard l(d->qm); d->jobs.push_back(std::move(f)); } d->cv.notify_all(); }
bool SessionController::invokeOnEmuSync(std::function<void(EmuSession&)> f) {
    if (!running() || std::this_thread::get_id() == d->th.get_id()) return false;
    struct S { std::mutex m; std::condition_variable c; int st = 0; }; auto s = std::make_shared<S>(); // 0 queued 1 done 2 abandoned 3 executing
    invokeOnEmu([s, f](EmuSession& e) { { std::lock_guard l(s->m); if (s->st == 2) return; s->st = 3; } f(e); { std::lock_guard l(s->m); s->st = 1; } s->c.notify_all(); });
    std::unique_lock l(s->m);
    while (s->st != 1) if (s->c.wait_for(l, std::chrono::milliseconds(100)) == std::cv_status::timeout && s->st == 0 && !running()) { s->st = 2; return false; }
    return true;
}
void SessionController::pushAudio(const int16_t* s, int n) { if (d->st == Running) return; Settings t; { std::lock_guard l(d->sm); t = d->set; } d->openAudio(t); d->ring.push(s, n); }
SessionController::AudioStats SessionController::audioCounters() const { std::lock_guard l(d->ring.m); return {d->ring.underruns, d->ring.dropped, d->ring.pulled, d->ring.minLevel, d->ring.maxLevel, d->ring.ratio}; }
QVariantMap SessionController::audioStats() const {
    QVariantMap m; double sound; { std::lock_guard l(d->am); m["device"] = d->dev != 0; }
    {
        std::lock_guard l(d->ring.m); const auto& r = d->ring; const double level = r.levelCount ? r.levelSum / r.levelCount : 0;
        sound = (level + 2.0 * r.period) / 48; // queued + the device's own double buffer
        m["underruns"] = double(r.underruns); m["dropped"] = double(r.dropped); m["playedSeconds"] = r.pulled / 48000.0; m["ratio"] = r.ratio; m["level"] = int(r.n);
        m["minLevel"] = r.levelCount ? r.minLevel : 0; m["maxLevel"] = r.maxLevel; m["target"] = r.goalLevel(); m["period"] = r.period; m["soundMs"] = sound;
    }
    std::lock_guard l(d->pm); const double pic = (d->picAge + d->picGap) * 1000; // + one shown picture until it is on the monitor
    m["pictureMs"] = pic; m["pictureSamples"] = double(d->picCount); m["soundAfterPictureMs"] = sound - pic; return m;
}
void SessionController::reportPresented() { d->presented++; }
}
