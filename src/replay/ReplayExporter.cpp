#include "shared/LoadGl.h"
#include "../profile/ProfileRuntime.h"
#include "frontend/glad/glad.h"
#include "render/SceneRenderer.h"
#include "shared/PictureHold.h"
#include "input/LayoutEngine.h"
#include "ReplayExporter.h"
#include "CameraTrack.h"
#include "ReplayPlayer.h"
#include <cmath>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QOpenGLContext>
#include <QProcess>
#include <QRegularExpression>
#include <QStorageInfo>
#include <QTemporaryDir>
#include <QtEndian>
namespace duo {
namespace {
const char* kVs = R"(#version 430 core
layout(location=0) uniform vec4 uRect; layout(location=1) uniform vec2 uSize; layout(location=2) uniform float uRot; layout(location=3) uniform vec2 uPic; out vec2 vUv; out vec2 vLocal;
void main(){ vec2 c=vec2(gl_VertexID&1,gl_VertexID>>1); vec2 l=(c-0.5)*uPic; float a=radians(uRot); vec2 r=vec2(cos(a)*l.x-sin(a)*l.y,sin(a)*l.x+cos(a)*l.y); vec2 p=uRect.xy+uRect.zw*0.5+r; vUv=c; vLocal=l; gl_Position=vec4(p/uSize*2.0-1.0,0,1); }
)";
const char* kFs = R"(#version 430 core
in vec2 vUv; in vec2 vLocal; layout(location=3) uniform vec2 uPic; layout(location=4) uniform float uOpacity; layout(location=5) uniform float uRadius; layout(location=6) uniform bool uTopDown; layout(binding=0) uniform sampler2D uTex; out vec4 o;
void main(){ vec4 c=texture(uTex,uTopDown?vUv:vec2(vUv.x,1.0-vUv.y)); vec2 q=abs(vLocal)-uPic*0.5+uRadius; float d=length(max(q,0.0))+min(max(q.x,q.y),0.0)-uRadius; float a=uRadius>0.0?clamp(0.5-d,0.0,1.0):1.0; o=vec4(c.rgb,a*uOpacity); }
)";
GLuint shader(GLenum t, const char* s, QString* err) {
    GLuint h = glCreateShader(t); glShaderSource(h, 1, &s, nullptr); glCompileShader(h); GLint ok = 0; glGetShaderiv(h, GL_COMPILE_STATUS, &ok);
    if (!ok) { char b[1024] = {}; glGetShaderInfoLog(h, 1024, nullptr, b); *err = QString("Export shader: ") + b; } return h;
}
struct Ffmpeg {                                    // child process with a bounded log; killed on destruction
    QProcess p; QByteArray log;
    ~Ffmpeg() { if (p.state() != QProcess::NotRunning) { p.kill(); p.waitForFinished(3000); } }
    bool start(const QString& exe, const QStringList& a, bool in) {
        p.setProcessChannelMode(QProcess::MergedChannels);
        p.setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments* c) { c->flags |= 0x08000000; });   // CREATE_NO_WINDOW
        p.start(exe, a, in ? QIODevice::ReadWrite : QIODevice::ReadOnly); return p.waitForStarted(10000);
    }
    void drain() { log += p.readAll(); if (log.size() > 65536) log = log.right(32768); }
    QString tail() { drain(); auto l = QString::fromUtf8(log).split(QRegularExpression("[\r\n]+"), Qt::SkipEmptyParts); return l.mid(std::max(0, int(l.size()) - 3)).join(" / "); }
    bool finish(const std::atomic<bool>* cancel, int ms = -1) {                                     // true when it ended with code 0
        QElapsedTimer t; t.start();
        while (p.state() != QProcess::NotRunning) { p.waitForFinished(50); drain(); if ((cancel && *cancel) || (ms > 0 && t.elapsed() > ms)) { p.kill(); p.waitForFinished(3000); return false; } }
        drain(); return p.exitStatus() == QProcess::NormalExit && p.exitCode() == 0;
    }
};
double hms(const QRegularExpressionMatch& m, int i = 1) { return m.captured(i).toInt() * 3600 + m.captured(i + 1).toInt() * 60 + m.captured(i + 2).toDouble(); }
QString clock(double s) { int m = int(s) / 60; return QString("%1:%2").arg(m).arg(int(s) % 60, 2, 10, QChar('0')); }
}
QString ReplayExporter::findFfmpeg() {
    QString d = QCoreApplication::applicationDirPath();
    for (QString p : {d + "/tools/ffmpeg.exe", d + "/ffmpeg.exe", qEnvironmentVariable("VIBEDS_FFMPEG")}) if (!p.isEmpty() && QFileInfo(p).isFile()) return QFileInfo(p).absoluteFilePath();
    return {};
}
ExportCheck ReplayExporter::probe(const QString& exe, const QString& file) {
    ExportCheck c; if (!QFileInfo(file).isFile()) { c.error = "The file does not exist."; return c; }
    // Decode the whole stream: proves that it is playable and counts the real frames; audio length is measured on its own
    auto pass = [&](const QStringList& map, double* secs, int* frames, QString* log) {
        Ffmpeg f; if (!f.start(exe, QStringList{"-hide_banner", "-nostdin", "-i", file} + map + QStringList{"-f", "null", "-"}, false)) { c.error = "ffmpeg could not be started."; return false; }
        if (!f.finish(nullptr)) { c.error = "The video cannot be decoded: " + f.tail(); return false; }
        QString t = QString::fromUtf8(f.log); if (log) *log = t;
        static const QRegularExpression rt("time=(\\d+):(\\d+):([\\d.]+)"), rf("frame=\\s*(\\d+)");
        auto it = rt.globalMatch(t); while (it.hasNext()) *secs = hms(it.next());
        auto i2 = rf.globalMatch(t); while (frames && i2.hasNext()) *frames = i2.next().captured(1).toInt();
        return true;
    };
    QString log; double vs = 0;
    if (!pass({"-map", "0:v:0", "-c:v", "rawvideo", "-pix_fmt", "yuv420p", "-vsync", "0"}, &vs, &c.videoFrames, &log)) return c;
    static const QRegularExpression rd("Duration: (\\d+):(\\d+):([\\d.]+)"), rv("Video: h264.*?(\\d{3,5})x(\\d{3,5}).*?([\\d.]+) fps"), ra("Stream #0:\\d.*Audio: aac");
    if (auto m = rd.match(log); m.hasMatch()) c.duration = hms(m);
    if (auto m = rv.match(log); m.hasMatch()) { c.hasVideo = true; c.width = m.captured(1).toInt(); c.height = m.captured(2).toInt(); c.fps = m.captured(3).toDouble(); }
    c.hasAudio = ra.match(log).hasMatch();
    if (c.hasAudio && !pass({"-map", "0:a:0", "-c:a", "pcm_s16le"}, &c.audioDuration, nullptr, nullptr)) return c;
    c.ok = c.hasVideo && c.hasAudio && c.videoFrames > 0; if (!c.ok) c.error = "The video file is incomplete.";
    return c;
}
bool ExactAudio::convert(const QString& rawPath, qint64 src, double seconds, const QString& wavPath, QString* err) {
    QFile in(rawPath), out(wavPath);
    if (!in.open(QIODevice::ReadOnly) || !out.open(QIODevice::WriteOnly)) { *err = "The sound could not be written: " + out.errorString(); return false; }
    const qint64 total = std::max<qint64>(1, std::llround(seconds * 48000));
    QByteArray h("RIFF"); auto u32 = [&](quint32 v) { char b[4]; qToLittleEndian(v, b); h.append(b, 4); }; auto u16 = [&](quint16 v) { char b[2]; qToLittleEndian(v, b); h.append(b, 2); };
    quint32 bytes = quint32(std::min<qint64>(total * 4, 0xFFFFFF00ll));
    u32(bytes + 36); h += "WAVEfmt "; u32(16); u16(1); u16(2); u32(48000); u32(48000 * 4); u16(4); u16(16); h += "data"; u32(bytes);
    if (out.write(h) != h.size()) { *err = "The sound could not be written: " + out.errorString(); return false; }
    // Catmull-Rom over a sliding window of the raw file
    constexpr qint64 W = 1 << 16; std::vector<int16_t> buf; qint64 base = -1;
    auto at = [&](qint64 i, int ch) -> double {
        i = std::clamp<qint64>(i, 0, src - 1);
        if (base < 0 || i < base || i >= base + qint64(buf.size() / 2)) { base = std::max<qint64>(0, i - 16); in.seek(base * 4); QByteArray d = in.read(W * 4); buf.assign(reinterpret_cast<const int16_t*>(d.constData()), reinterpret_cast<const int16_t*>(d.constData()) + d.size() / 4 * 2); if (i >= base + qint64(buf.size() / 2)) return 0; }
        return buf[size_t((i - base) * 2 + ch)];
    };
    std::vector<int16_t> o; o.reserve(1 << 16); double step = double(src) / double(total);
    for (qint64 k = 0; k < total; k++) {
        double p = double(k) * step; qint64 i = qint64(p); double f = p - double(i);
        for (int c = 0; c < 2; c++) {
            if (src <= 0) { o.push_back(0); continue; }
            double a = at(i - 1, c), b = at(i, c), d = at(i + 1, c), e = at(i + 2, c);
            double v = f == 0 ? b : b + 0.5 * f * (d - a + f * (2 * a - 5 * b + 4 * d - e + f * (3 * (b - d) + e - a)));
            o.push_back(int16_t(std::clamp(std::lround(v), -32768l, 32767l)));
        }
        if (o.size() >= (1 << 16) - 2 || k == total - 1) { qint64 n = qint64(o.size() * 2); if (out.write(reinterpret_cast<const char*>(o.data()), n) != n) { *err = "The sound could not be written: " + out.errorString(); return false; } o.clear(); }
    }
    return true;
}
ReplayExporter::ReplayExporter(std::shared_ptr<const ReplayClip> clip, std::string rom, Settings s, std::shared_ptr<const ProfileRuntime> profile, QString output, ExportOptions o)
    : m_clip(std::move(clip)), m_rom(std::move(rom)), m_set(std::move(s)), m_profile(std::move(profile)), m_output(std::move(output)), m_opt(std::move(o)) {
    m_opt.width = std::clamp(m_opt.width, 256, 3840) & ~1; m_opt.height = std::clamp(m_opt.height, 192, 2160) & ~1; m_opt.fps = m_opt.fps == 30 ? 30 : 60;
    QSurfaceFormat f; f.setVersion(4, 3); f.setProfile(QSurfaceFormat::CoreProfile); f.setRenderableType(QSurfaceFormat::OpenGL);
    m_surface = std::make_unique<QOffscreenSurface>(); m_surface->setFormat(f); m_surface->create();
}
ReplayExporter::~ReplayExporter() { m_cancel = true; wait(); }
void ReplayExporter::start() { if (m_running || m_thread.joinable()) return; m_running = true; m_thread = std::thread([this] { run(); }); }
void ReplayExporter::run() {
    QString err; bool ok = work(&err);
    { std::lock_guard l(m_mutex); m_stage = ok ? "Done" : m_cancel ? "Cancelled" : "Failed";
      m_result = ok ? err : m_cancel ? QString("Export cancelled.") : "Export failed: " + err; }
    m_ok = ok; if (ok) m_progress = 1; m_running = false;
}
bool ReplayExporter::work(QString* err) {
    auto bad = [&](const QString& t) { *err = t; return false; };
    QElapsedTimer total; total.start();
    stage("Preparing"); const ReplayClip& clip = *m_clip; const int W = m_opt.width, H = m_opt.height, N = clip.frameCount;
    const QString exe = findFfmpeg(); if (exe.isEmpty()) return bad("ffmpeg.exe was not found in the tools folder.");
    QFileInfo oi(m_output); if (!QDir().mkpath(oi.absolutePath())) return bad("The folder " + oi.absolutePath() + " cannot be created.");
    // Work next to the target: same volume, so that the last step is a rename
    for (auto& d : QDir(oi.absolutePath()).entryInfoList({".vibeds-export-*"}, QDir::Dirs | QDir::Hidden)) if (d.lastModified().secsTo(QDateTime::currentDateTime()) > 86400) QDir(d.absoluteFilePath()).removeRecursively();   // left by a crash
    QTemporaryDir tmp(oi.absolutePath() + "/.vibeds-export-XXXXXX"); if (!tmp.isValid()) return bad("The folder " + QDir::toNativeSeparators(oi.absolutePath()) + " is not writable.");
    const double secs = N / clip.fps;
    { QStorageInfo si(oi.absolutePath()); double need = 60e6 + secs * (double(W) * H * m_opt.fps * 0.2 / 8 * 2 + 400000); if (si.isValid() && double(si.bytesAvailable()) < need) return bad(QString("Not enough free disk space (about %1 MB needed).").arg(need / 1e6, 0, 'f', 0)); }

    ReplayStart start; auto emu = openReplaySession(clip, m_rom, m_set, err, &start); if (!emu) return false;
    if (m_cancel) return false;
    // ---- GL
    QOpenGLContext ctx; ctx.setFormat(m_surface->format()); if (!ctx.create() || !ctx.makeCurrent(m_surface.get())) return bad("The graphics driver could not create an OpenGL 4.3 context.");
    struct Leave { QOpenGLContext& c; ~Leave() { c.doneCurrent(); } } leave{ctx};
    if (!loadGl()) return bad("OpenGL functions could not be loaded.");
    SceneRenderer sr; { std::string e; if (!sr.init(&e)) return bad("Renderer: " + QString::fromStdString(e)); }
    sr.setSynchronous(true);                                        // no asynchronous fallbacks in a video
    QString se; GLuint prog = glCreateProgram(); { GLuint v = shader(GL_VERTEX_SHADER, kVs, &se), f = shader(GL_FRAGMENT_SHADER, kFs, &se); glAttachShader(prog, v); glAttachShader(prog, f); glLinkProgram(prog); glDeleteShader(v); glDeleteShader(f); }
    if (!se.isEmpty()) return bad(se);
    GLuint vao, fbo, col; glGenVertexArrays(1, &vao); glGenFramebuffers(1, &fbo); glGenTextures(1, &col); glBindTexture(GL_TEXTURE_2D, col); glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, W, H);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, col, 0);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) return bad(QString("The graphics card cannot render %1x%2.").arg(W).arg(H));
    constexpr int kPbo = 3; GLuint pbo[kPbo]; const qint64 fb = qint64(W) * H * 4; glGenBuffers(kPbo, pbo); for (GLuint b : pbo) { glBindBuffer(GL_PIXEL_PACK_BUFFER, b); glBufferData(GL_PIXEL_PACK_BUFFER, fb, nullptr, GL_STREAM_READ); } glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);

    // ---- video encoder: x264; above 1080p the NVIDIA encoder when it works
    QString enc = m_opt.encoder;
    if (enc.isEmpty()) {
        enc = "libx264";
        if (H > 1080) { Ffmpeg t; if (t.start(exe, {"-hide_banner", "-nostdin", "-f", "lavfi", "-i", "color=s=640x360:r=30:d=0.2", "-c:v", "h264_nvenc", "-f", "null", "-"}, false) && t.finish(&m_cancel, 8000)) enc = "h264_nvenc"; }
    }
    QStringList q = enc == "h264_nvenc" ? QStringList{"-preset", "hq", "-rc", "vbr_hq", "-cq", "20", "-b:v", "0", "-maxrate", "160M", "-bufsize", "160M"} : QStringList{"-preset", H > 1080 ? "veryfast" : "faster", "-crf", "18"};
    const QString video = tmp.filePath("video.mp4"), raw = tmp.filePath("audio.raw"), wav = tmp.filePath("audio.wav"), done = tmp.filePath("done.mp4");
    Ffmpeg ff;
    if (!ff.start(exe, QStringList{"-hide_banner", "-loglevel", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgba", "-s", QString("%1x%2").arg(W).arg(H), "-r", QString::number(m_opt.fps), "-i", "-", "-an",
            "-vf", "scale=out_color_matrix=bt709:out_range=tv,format=yuv420p", "-c:v", enc} + q + QStringList{"-g", QString::number(m_opt.fps * 2), "-pix_fmt", "yuv420p", "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709", "-color_range", "tv", video}, true))
        return bad("ffmpeg could not be started: " + ff.p.errorString());
    QFile pcm(raw); if (!pcm.open(QIODevice::WriteOnly)) return bad("The sound could not be written: " + pcm.errorString());

    // ---- one pass: every output frame is drawn at its own time, sound is collected on the way
    const int M = std::max(1, int(std::llround(secs * m_opt.fps)));
    PacketTimeline line; int n = 0; qint64 samples = 0; const ProfileRuntime* prof = clip.flags.profileEnabled ? m_profile.get() : nullptr;
    Settings s = m_set; if (m_opt.standard) s.gfx_remaster = false;
    s.disp_rotation = 0; s.disp_integer = false; s.disp_onscreen_pad = false; s.disp_aspect = 3;                       // fill the video frame where there is 3D
    if (!m_opt.ui) { s.disp_layout = 0; s.disp_pip = false; }
    auto advance = [&](int target) {
        while (n < target) { PacketPtr p = emu->runFrame(clip.inputs[size_t(n)], true); n++; replaySync(*emu, n); line.push(start.fix(p, n - 1), n); if (p && !p->audio.empty()) { qint64 b = qint64(p->audio.size() * 2); if (pcm.write(reinterpret_cast<const char*>(p->audio.data()), b) != b) return false; samples += qint64(p->audio.size() / 2); } }
        return true;
    };
    auto send = [&](int idx) {
        glBindBuffer(GL_PIXEL_PACK_BUFFER, pbo[idx % kPbo]); auto* m = static_cast<const char*>(glMapBufferRange(GL_PIXEL_PACK_BUFFER, 0, fb, GL_MAP_READ_BIT));
        bool ok = m != nullptr; if (ok) { ok = ff.p.write(m, fb) == fb; glUnmapBuffer(GL_PIXEL_PACK_BUFFER); } glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
        while (ok && ff.p.bytesToWrite() > fb * 2) { if (m_cancel) return false; if (!ff.p.waitForBytesWritten(200) && ff.p.state() != QProcess::Running) ok = false; }   // back pressure
        ff.drain(); return ok && ff.p.state() == QProcess::Running;
    };
    QElapsedTimer t; t.start(); qint64 lastUi = -1000; bool plain = false;
    uint64_t flatFrame = ~0ull, holdFrame = ~0ull; int flatRun = 0, mainTop = 0; PictureHold hold[2]; bool live[2] = {false, false};
    for (int j = 0; j < M; j++) {
        if (m_cancel) return false;
        double T = std::min(double(N), (j + 1.0) / m_opt.fps * clip.fps);                                             // emulated time at output frame j
        if (!advance(std::clamp(int(std::ceil(T - 1e-9)), 1, N))) return bad("The sound could not be written: " + pcm.errorString());
        PacketPtr prev, cur; double phase; line.at(T, prev, cur, phase); if (!cur) return bad("The emulator returned no picture.");
        LayoutInput in; in.width = W; in.height = H; if (cur->frame != holdFrame) { holdFrame = cur->frame; live[0] = hold[0].follow(cur->top); live[1] = hold[1].follow(cur->bottom); }
        in.has3DTop = live[0]; in.has3DBottom = live[1];
        if (!m_opt.ui) s.disp_main = mainTop = in.has3DBottom ? 0 : in.has3DTop ? 1 : mainTop; // black for a moment: stay on the same screen
        in.skyAbove = s.disp_join > 0 && prof && prof->showsSkyAbove(*cur);
        if (s.disp_pip_auto && prof) { const int y = prof->plainSky(*cur); if (cur->frame != flatFrame) { flatFrame = cur->frame; flatRun = y < 0 ? flatRun + 1 : 0; } if (y >= 0) plain = y == 1; else if (flatRun >= 50) plain = true; }
        in.plainSky = plain;
        LayoutResult L = computeLayout(s, in);
        SceneRenderer::Request r; r.prev = prev; r.cur = cur; r.t = float(std::max(1e-3, phase)); r.s = &s; r.cam = CameraTrack::eval(clip.camera, std::max(0.0, T - 1)); r.hideUi = !m_opt.ui; r.profile = prof;
        r.width = std::max(1, int(std::lround(L.main.rect.width()))); r.height = std::max(1, int(std::lround(L.main.rect.height()))); r.aspect = float(L.main.aspect); r.linesAbove = L.main.above; r.bottomIsMain = L.main.bottom;
        r.wantSecond = L.second.visible; r.secondW = int(std::lround(L.second.rect.width())); r.secondH = int(std::lround(L.second.rect.height()));
        auto o = sr.render(r);
        auto fit = [](ScreenPlacement& p, float aspect) {               // the renderer decides the real shape (the original picture is always 4:3): never stretch it
            if (aspect <= 0 || p.rect.height() <= 0) return; double w = std::min(p.rect.width(), p.rect.height() * aspect), h = w / aspect; QPointF c = p.rect.center(); p.rect = QRectF(c.x() - w / 2, c.y() - h / 2, w, h);
        };
        fit(L.main, o.mainAspect); fit(L.second, o.secondAspect);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo); glViewport(0, 0, W, H); glDisable(GL_SCISSOR_TEST); glDisable(GL_DEPTH_TEST); glDisable(GL_STENCIL_TEST); glDisable(GL_CULL_FACE); glColorMask(1, 1, 1, 1); glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT);
        glEnable(GL_BLEND); glBlendEquation(GL_FUNC_ADD); glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE); glUseProgram(prog); glBindVertexArray(vao); glBindSampler(0, 0); glUniform2f(1, float(W), float(H)); glActiveTexture(GL_TEXTURE0);
        auto quad = [&](GLuint tex, const ScreenPlacement& p, float radius) {                                           // row 0 of the frame buffer is the top line of the video
            if (!tex || !p.visible) return; bool sw = (p.rotation % 180) != 0; float w = float(p.rect.width()), h = float(p.rect.height());
            glUniform4f(0, float(p.rect.x()), float(p.rect.y()), w, h); glUniform1f(2, float(p.rotation)); glUniform2f(3, sw ? h : w, sw ? w : h); glUniform1f(4, float(p.opacity)); glUniform1f(5, radius); glUniform1i(6, o.topDown); glBindTexture(GL_TEXTURE_2D, tex); glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        };
        quad(o.main, L.main, 0); quad(o.second, L.second, L.dual ? 0.f : float(H) / 72.f);
        glDisable(GL_BLEND); glUseProgram(0); glBindVertexArray(0);
        glBindBuffer(GL_PIXEL_PACK_BUFFER, pbo[j % kPbo]); glPixelStorei(GL_PACK_ALIGNMENT, 4); glPixelStorei(GL_PACK_ROW_LENGTH, 0); glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, nullptr); glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
        if (j >= kPbo - 1 && !send(j - kPbo + 1)) { if (m_cancel) return false; return bad("The video encoder stopped: " + ff.tail()); }
        if (t.elapsed() - lastUi > 150) { lastUi = t.elapsed(); m_progress = 0.94 * (j + 1) / M; double el = t.elapsed() / 1000.0; stage(QString("Rendering frame %1 of %2 (%3 fps, %4 left)").arg(j + 1).arg(M).arg((j + 1) / std::max(0.001, el), 0, 'f', 0).arg(clock((M - j - 1) * el / (j + 1)))); }
    }
    for (int j = std::max(0, M - kPbo + 1); j < M; j++) if (!send(j)) { if (m_cancel) return false; return bad("The video encoder stopped: " + ff.tail()); }
    if (!advance(N)) return bad("The sound could not be written: " + pcm.errorString());
    pcm.close(); double renderFps = M / std::max(0.001, t.elapsed() / 1000.0);
    glDeleteBuffers(kPbo, pbo); glDeleteTextures(1, &col); glDeleteFramebuffers(1, &fbo); glDeleteVertexArrays(1, &vao); glDeleteProgram(prog);
    stage("Finishing the video"); m_progress = 0.95;
    while (ff.p.bytesToWrite() > 0) { if (m_cancel) return false; if (!ff.p.waitForBytesWritten(500) && ff.p.state() != QProcess::Running) break; }
    ff.p.closeWriteChannel(); if (!ff.finish(&m_cancel)) { if (m_cancel) return false; return bad("The video could not be encoded: " + ff.tail()); }
    stage("Adding the sound"); m_progress = 0.97;
    if (!ExactAudio::convert(raw, samples, double(M) / m_opt.fps, wav, err)) return false;
    { Ffmpeg mx; if (!mx.start(exe, {"-hide_banner", "-loglevel", "error", "-nostdin", "-y", "-i", video, "-i", wav, "-map", "0:v:0", "-map", "1:a:0", "-c:v", "copy", "-c:a", "aac", "-b:a", "192k", "-movflags", "+faststart", "-metadata", "title=" + clip.name, done}, false) || !mx.finish(&m_cancel)) { if (m_cancel) return false; return bad("The sound could not be added: " + mx.tail()); } }
    stage("Checking the video"); m_progress = 0.98;
    m_check = probe(exe, done);
    if (!m_check.ok) return bad("The finished video did not pass its check: " + m_check.error);
    if (std::abs(m_check.videoFrames - M) > 1 || m_check.width != W || m_check.height != H) return bad(QString("The finished video has %1 frames at %2x%3 instead of %4 at %5x%6.").arg(m_check.videoFrames).arg(m_check.width).arg(m_check.height).arg(M).arg(W).arg(H));
    if (m_cancel) return false;
    if (QFile::exists(m_output) && !QFile::remove(m_output)) return bad("The old file " + QDir::toNativeSeparators(m_output) + " is in use and cannot be replaced.");
    if (!QFile::rename(done, m_output)) return bad("The video could not be saved as " + QDir::toNativeSeparators(m_output));
    *err = QString("Saved %1 (%2x%3, %4 fps, %5 s, %6 MB, %7, rendered at %8 fps)").arg(QDir::toNativeSeparators(m_output)).arg(W).arg(H).arg(m_opt.fps).arg(double(M) / m_opt.fps, 0, 'f', 2).arg(QFileInfo(m_output).size() / 1e6, 0, 'f', 1).arg(enc).arg(renderFps, 0, 'f', 0);
    return true;
}
}
