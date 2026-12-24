// LINK: replay core render fx scene profile input shared library
// Headless replay test: record, save, reload, straight playback vs random seeks, damaged files, camera path, export.
// usage: test_replay <rom.nds> <work dir> [warm-up frames] [recorded frames] [quick 0/1] [start state .mln] [save .sav]   (the ROM is copied to the work dir first)
#include <cmath>
#include <cstdio>
#include <random>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QGuiApplication>
#include <QProcess>
#include <QThread>
#include <QtEndian>
#include "replay/CameraTrack.h"
#include "replay/ReplayExporter.h"
#include "replay/ReplayPlayer.h"
#include "replay/ReplayRecorder.h"
using namespace duo;
static int g_ok = 0, g_bad = 0; static bool g_has3D = false;
static bool check(bool c, const QString& t) { (c ? g_ok : g_bad)++; printf("%s  %s\n", c ? "PASS" : "FAIL", qPrintable(t)); fflush(stdout); return c; }
static InputFrame script(int f) {                      // changing buttons and touch strokes
    InputFrame i; static const int dirs[] = {4, 6, 5, 7}; int phase = f / 40;
    if (phase % 3 != 2) i.keys &= ~(1u << dirs[(phase * 7) % 4]);
    if (f % 90 > 80) i.keys &= ~1u; if (f % 200 > 190) i.keys &= ~(1u << 10);
    if (phase % 3 == 2) { i.touching = true; i.x = uint8_t(60 + f % 130); i.y = uint8_t(50 + (f * 3) % 100); }
    return i;
}
int main(int argc, char** argv) {
    QGuiApplication app(argc, argv); setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc < 3) { puts("usage: test_replay <rom> <dir> [warm] [frames]"); return 2; }
    QString dir = QDir(argv[2]).absolutePath(); QDir().mkpath(dir); QString rom = dir + "/test_rom.nds"; if (!QFile::exists(rom)) QFile::copy(argv[1], rom);
    int quick = argc > 5 && atoi(argv[5]), warm = argc > 3 ? atoi(argv[3]) : 1500, frames = argc > 4 ? atoi(argv[4]) : 600; QString err;
    // ---- camera path
    { std::vector<CameraKey> k; CameraParams a, b, c; a.yaw = 170; b.yaw = -170; b.zoom = 2; b.panX = 5; c.yaw = -100; c.zoom = 2; c.panX = 5;
      CameraTrack::insert(k, {100, b}); CameraTrack::insert(k, {0, a}); CameraTrack::insert(k, {200, c}); bool exact = true, mono = true, smooth = true; double py = 170, ps = -1;
      for (double f = 0; f <= 200; f += 0.5) { auto e = CameraTrack::eval(k, f); double y = e.yaw < 0 ? e.yaw + 360 : e.yaw; if (y < py - 1e-3) mono = false; double st = y - py; if (ps >= 0 && std::abs(st - ps) > 0.1) smooth = false; ps = f ? st : -1; py = y; if (e.zoom < 0.999 || e.zoom > 2.001 || e.panX > 5.0001) mono = false; }
      for (auto& x : k) { auto e = CameraTrack::eval(k, x.frame); if (e.yaw != x.cam.yaw || e.zoom != x.cam.zoom) exact = false; }
      check(k.size() == 3 && k[0].frame == 0 && k[2].frame == 200, "camera keys stay sorted"); check(exact, "camera path passes exactly through its keys"); check(mono, "short way round across 180 degrees, no overshoot"); check(smooth, "no velocity jumps along the path");
      check(CameraTrack::eval(k, -5).yaw == 170 && CameraTrack::eval(k, 999).yaw == -100 && CameraTrack::eval({}, 5).isIdentity(), "held before the first and after the last key"); }
    // ---- inputs
    { std::vector<InputFrame> in; for (int i = 0; i < 20000; i++) in.push_back(script(i)); QByteArray p = ReplayFile::packInputs(in); std::vector<InputFrame> o; bool same = ReplayFile::unpackInputs(p, 20000, o) && o.size() == in.size();
      for (size_t i = 0; same && i < in.size(); i++) same = o[i].keys == in[i].keys && o[i].touching == in[i].touching && o[i].x == in[i].x && o[i].y == in[i].y; check(same, QString("20000 input frames survive packing (%1 bytes)").arg(p.size())); check(!ReplayFile::unpackInputs(p, 19999, o), "wrong frame count is rejected"); }
    // ---- record
    ReplayClip clip; Settings s; std::string e;
    { EmuSession emu; emu.setPersistSaves(false); emu.setSettings(s); if (!check(emu.load(rom.toStdString(), argc > 7 ? argv[7] : "", {}, &e), QString("game loads %1").arg(e.c_str()))) return 1;
      for (int i = 0; i < 400; i++) emu.runFrame(script(i), false);      // another history before the state, as in the app
      if (argc > 6) { QFile f(argv[6]); f.open(QIODevice::ReadOnly); QByteArray b = f.readAll(); if (!check(emu.loadState(reinterpret_cast<const uint8_t*>(b.constData()), size_t(b.size()), &e), QString("start state loads %1").arg(e.c_str()))) return 1; }
      for (int i = 0; i < warm; i++) { InputFrame in; if (i % 60 > 52) { in.touching = true; in.x = 128; in.y = 96; } else if (i % 60 > 20 && i % 60 < 28) in.keys &= ~1u; emu.runFrame(in, i > warm - 5); }
      ReplayRecorder rec(ReplayFlags::from(s)); QElapsedTimer t; t.start();
      for (int i = 0; i < frames; i++) { InputFrame in = script(i); rec.beforeFrame(emu, in); auto pk = emu.runFrame(in, true); if (i == 0) g_has3D = pk && pk->scene; } rec.endOnEmu(emu);
      check(rec.finish(clip, &err), "recording finishes " + err); printf("      %d frames recorded in %lld ms, state %zu bytes, save %zu bytes, %zu live hashes\n", clip.frameCount, (long long)t.elapsed(), clip.state.size(), clip.save.size(), clip.hashes.size()); }
    clip.name = "Test clip"; clip.romPath = rom; check(ReplayFile::romIdentity(rom, &clip.romCrc, &clip.romSha1), "ROM identity " + clip.romSha1); clip.date = "2026-01-01T00:00:00";
    check(clip.frameCount == frames && int(clip.hashes.size()) == frames / 60, "every frame and state hash was captured");
    // ---- file
    QString path = dir + "/test.duoclip"; check(ReplayFile::save(path, clip, &err), "clip saved " + err); printf("      file %lld bytes\n", (long long)QFileInfo(path).size());
    ReplayClip in; check(ReplayFile::load(path, in, &err) && in.state == clip.state && in.save == clip.save && in.hashes == clip.hashes && in.inputs.size() == clip.inputs.size() && in.name == clip.name && in.flags.jit == clip.flags.jit, "clip reloads identically " + err);
    check(!in.thumbnail.isEmpty() && !QImage::fromData(in.thumbnail).isNull(), "thumbnail is a valid picture"); QImage::fromData(in.thumbnail).save(dir + "/thumb.png");
    { QFile f(path); f.open(QIODevice::ReadOnly); QByteArray all = f.readAll(); std::mt19937 r(7); int rejected = 0, tries = 0; QString p2 = dir + "/bad.duoclip"; ReplayClip x;
      auto put = [&](const QByteArray& b) { QFile o(p2); o.open(QIODevice::WriteOnly); o.write(b); }; auto bad = [&](const QByteArray& b) { put(b); tries++; QString m; if (!ReplayFile::load(p2, x, &m) && !m.isEmpty()) rejected++; ReplayFile::loadInfo(p2, x, &m); };
      for (int i = 0; i < 40; i++) bad(all.left(int(r() % uint32_t(all.size())))); for (int i = 0; i < 60; i++) { QByteArray b = all; int at = int(r() % uint32_t(i < 20 ? 2000 : all.size())); b[at] = char(b[at] ^ (1 << (r() % 8))); bad(b); } bad({}); bad(QByteArray(5000, 'x'));
      check(rejected == tries, QString("damaged files give an error: %1 of %2").arg(rejected).arg(tries)); QFile::remove(p2); }
    { ReplayClip m = in; CameraParams a, b; b.yaw = 25; b.zoom = 1.3f; m.camera = {{0, a}, {frames / 2, b}}; m.name = "Renamed"; ReplayClip y; check(ReplayFile::updateMeta(path, m, &err) && ReplayFile::load(path, y, &err) && y.camera.size() == 2 && y.camera[1].cam.yaw == 25 && y.name == "Renamed" && y.hashes == clip.hashes && y.state == clip.state, "camera keys and name are kept in the clip, gameplay data unchanged"); in = y; }
    // ---- determinism
    auto rep = verifyClip(in, rom.toStdString(), s); printf("      %s\n", qPrintable(rep.text())); check(rep.straightChecks > 0 && rep.straightMismatch == 0, "straight playback equals the live recording"); check(rep.backwardChecks > 0 && rep.backwardMismatch == 0, "after seeking backward"); check(rep.forwardChecks > 0 && rep.forwardMismatch == 0, "after seeking forward");
    // ---- player
    { ReplayPlayer p(std::make_shared<ReplayClip>(in), rom.toStdString(), s, false); check(p.waitSeek(20000) && p.frame() == 0, "player opens at frame 0 " + p.error());
      { PacketPtr a, b; double ph; p.latest(a, b, ph); check(b && b->frame == 0 && (!g_has3D || (b->scene && (b->bottom.has3D || b->top.has3D))), QString("the first frame shows its 3D scene (3D expected: %1)").arg(g_has3D)); }
      std::map<int, uint64_t> ref; int n = 0, bad = 0; std::mt19937 r(3); auto see = [&](int f) { PacketPtr a, b; double ph; p.latest(a, b, ph); int why = 0; if (!b || int(b->frame) != f || p.frame() != f) why |= 1; uint64_t h = p.hashNow(); if ((f + 1) % 60 == 0 && h != in.hashes[size_t((f + 1) / 60 - 1)]) why |= 2; if (ref.count(f) && ref[f] != h) why |= 4;
        if (why) { bad++; printf("      seek %d: problem %d, picture %d, shown %d\n", f, why, b ? int(b->frame) : -1, p.frame()); } ref[f] = h; n++; };
      QElapsedTimer t; t.start(); qint64 worst = 0; for (int i = 0; i < 40; i++) { int f = i % 2 ? int(r() % uint32_t(frames)) : int((r() % uint32_t(frames / 60)) * 60 + 59); QElapsedTimer q; q.start(); p.seek(f); if (!p.waitSeek(20000)) { bad++; break; } worst = std::max(worst, q.elapsed()); see(f); }
      check(bad == 0, QString("40 random seeks show the exact frame with the exact state (%1 checked, slowest %2 ms)").arg(n).arg(worst));
      p.seek(300); p.waitSeek(20000); uint64_t h = p.hashNow(); for (int k : {1, 1, 1, -1, -1, -1, 5, -5}) { p.step(k); p.waitSeek(20000); } check(p.frame() == 300 && p.hashNow() == h, "stepping forward and back returns to the same state");
      p.seek(100); p.waitSeek(20000); t.restart(); p.play(); QThread::msleep(2000); p.pause(); QThread::msleep(40); double got = p.shownFrame() - 100, want = t.elapsed() / 1000.0 * ReplayClip::kDsFps; check(std::abs(got - want) < 8, QString("plays in real time: %1 frames, expected about %2").arg(got).arg(want, 0, 'f', 0));
      p.seek(frames - 30); p.waitSeek(20000); p.play(); QThread::msleep(900); check(!p.playing() && p.frame() == frames - 1, "stops on the last frame"); p.play(); QThread::msleep(300); check(p.playing() && p.frame() < 60, "play at the end starts over"); }
    if (quick) { printf("%d passed, %d failed\n", g_ok, g_bad); return g_bad != 0; }
    // ---- export
    QString ff = ReplayExporter::findFfmpeg(); if (!check(!ff.isEmpty(), "ffmpeg found " + ff)) return 1;
    for (int mode = 0; mode < 3; mode++) {
        ExportOptions o; o.fps = mode == 1 ? 30 : 60; o.ui = mode != 1; o.standard = mode == 2; ReplayClip part = in; if (mode) { part.frameCount = std::min(120, frames); part.inputs.resize(size_t(part.frameCount)); }
        QString out = dir + QString("/export_%1.mp4").arg(mode); ReplayExporter x(std::make_shared<ReplayClip>(part), rom.toStdString(), s, nullptr, out, o); QElapsedTimer t; t.start(); x.start();
        double last = -1; bool grows = true; while (x.running()) { double p = x.progress(); if (p < last) grows = false; last = p; QThread::msleep(20); } x.wait();
        printf("      %s [%.1f s]\n", qPrintable(x.result()), t.elapsed() / 1000.0); if (!check(x.ok(), QString("export %1 finishes").arg(mode))) continue;
        auto c = ReplayExporter::probe(ff, out); double want = part.frameCount / ReplayClip::kDsFps; check(grows && c.ok && c.width == 1280 && c.height == 720 && std::abs(c.videoFrames - want * o.fps) <= 1, QString("h264 %1x%2, %3 frames at %4 fps, expected %5").arg(c.width).arg(c.height).arg(c.videoFrames).arg(c.fps).arg(want * o.fps, 0, 'f', 1));
        { QProcess q; QString png = out + ".png"; q.start(ff, {"-y", "-v", "error", "-i", out, "-frames:v", "1", png}); q.waitForFinished(20000); QImage im(png); auto dark = [&](int x) { for (int y = 0; y < im.height(); y += 8) { QRgb v = im.pixel(x, y); if (qRed(v) + qGreen(v) + qBlue(v) > 40) return false; } return true; };
          bool bars = !im.isNull() && dark(20) && dark(140); check(!im.isNull() && bars == (mode == 2) && !dark(200), mode == 2 ? "the original picture keeps its 4:3 shape" : "the remastered 3D fills the frame"); }
        check(c.hasAudio && std::abs(c.audioDuration - double(c.videoFrames) / o.fps) <= 1.0 / o.fps + 0.0055, QString("sound %1 s, picture %2 s, clip %3 s").arg(c.audioDuration).arg(double(c.videoFrames) / o.fps, 0, 'f', 3).arg(want, 0, 'f', 3));
    }
    { ExportOptions o; QString out = dir + "/cancelled.mp4"; ReplayExporter x(std::make_shared<ReplayClip>(in), rom.toStdString(), s, nullptr, out, o); x.start(); QThread::msleep(1500); x.cancel(); QElapsedTimer t; t.start(); x.wait(); check(!x.ok() && !QFile::exists(out) && QDir(dir).entryList({".duolume-export-*"}, QDir::Dirs | QDir::Hidden).isEmpty(), QString("cancel stops after %1 ms and leaves no files: %2").arg(t.elapsed()).arg(x.result())); }
    { ExportOptions o; ReplayExporter x(std::make_shared<ReplayClip>(in), (dir + "/missing.nds").toStdString(), s, nullptr, dir + "/none.mp4", o); x.start(); x.wait(); check(!x.ok() && x.result().contains("Export failed"), "missing game: " + x.result()); }
    // exact sound length for a long clip with a slightly wrong nominal rate
    { QString raw = dir + "/long.raw", wav = dir + "/long.wav"; qint64 n = 48013ll * 600; { QFile f(raw); f.open(QIODevice::WriteOnly); std::vector<int16_t> b(96000); for (qint64 i = 0; i < n;) { qint64 k = std::min<qint64>(48000, n - i); for (qint64 j = 0; j < k; j++) b[size_t(j * 2)] = b[size_t(j * 2 + 1)] = int16_t(8000 * std::sin(double(i + j) * 0.05)); f.write(reinterpret_cast<char*>(b.data()), k * 4); i += k; } }
      check(ExactAudio::convert(raw, n, 600, wav, &err) && QFileInfo(wav).size() == 44 + 600ll * 48000 * 4, "10 minute sound track has the exact length (no drift)"); QFile::remove(raw); QFile::remove(wav); }
    printf("%d passed, %d failed\n", g_ok, g_bad); return g_bad ? 1 : 0;
}
