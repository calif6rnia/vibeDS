// LINK: core shared
// 1) 20 s of core audio to WAV with a discontinuity scan. 2) optional: N seconds of real-time muted playback with ring statistics.
// 3) optional: M quick game switches. usage: test_audio <ww copy> <state> <out.wav> <data dir> <play seconds> <switch loops> <homebrew copy>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QThread>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <map>
#include "core/SessionController.h"
using namespace duo;
static int bad = 0; static void check(bool ok, const char* w) { printf("%s  %s\n", ok ? "PASS" : "FAIL", w); bad += !ok; }
static void spin(int ms) { QElapsedTimer t; t.start(); do { QCoreApplication::processEvents(QEventLoop::AllEvents, 5); QThread::msleep(1); } while (t.elapsed() < ms); }
int main(int c, char** v) {
    QCoreApplication app(c, v); setvbuf(stdout, nullptr, _IONBF, 0); if (c < 8) return 2;
    { EmuSession e; e.setPersistSaves(false); e.setRtc(2006, 6, 15, 10, 0, 0); std::string err; if (!e.load(v[1], "", nullptr, &err)) return 1;
      std::ifstream f(v[2], std::ios::binary); std::vector<char> b((std::istreambuf_iterator<char>(f)), {}); if (!e.loadState((uint8_t*)b.data(), b.size(), &err)) return 1;
      std::vector<int16_t> a; std::map<int, int> per; std::vector<size_t> bound; for (int i = 0; i < 1197; i++) { InputFrame k; if (i % 200 > 100) k.keys &= ~(1u << 4); auto p = e.runFrame(k); per[p->audio.size() / 2]++; bound.push_back(a.size() / 2); a.insert(a.end(), p->audio.begin(), p->audio.end()); }
      size_t n = a.size() / 2; double sq = 0; int peak = 0; long zero = 0, zmax = 0; double sumd = 0; int maxd = 0; long clip = 0;
      std::vector<double> dd(n); for (size_t i = 0; i < n; i++) { int l = a[2 * i], r = a[2 * i + 1]; sq += l * l + r * r; peak = std::max({peak, std::abs(l), std::abs(r)}); clip += std::abs(l) >= 32767; if (!l && !r) { zmax = std::max(zmax, ++zero); } else zero = 0; if (i) { int d = std::abs(l - a[2 * i - 2]); dd[i] = d; sumd += d; maxd = std::max(maxd, d); } }
      double bd = 0; int bn = 0; for (size_t k = 1; k < bound.size(); k++) if (bound[k] && bound[k] < n) { bd += dd[bound[k]]; bn++; }
      // a click is a step far above the local activity (64 neighbours)
      long clicks = 0, atb = 0; for (size_t i = 64; i + 64 < n; i++) if (dd[i] > 1500) { double loc = 0; for (int k = -64; k <= 64; k++) if (std::abs(k) > 1) loc = std::max(loc, dd[i + k]); if (dd[i] > 4 * loc) { clicks++; for (size_t q : bound) if (q == i) atb++; } }
      printf("%.2f s, RMS %.1f, peak %d, clipped %ld, longest silence %.1f ms, mean step %.1f, mean step at frame joins %.1f, max step %d, isolated clicks %ld (%ld at frame joins)\n samples per frame:", n / 48000., std::sqrt(sq / (2 * n)), peak, clip, zmax / 48., sumd / n, bd / bn, maxd, clicks, atb); for (auto& [k, x] : per) printf(" %d:%d", k, x); printf("\n");
      bool exact = true; for (auto& [k, x] : per) exact &= k == 802 || k == 803; check(exact, "802 or 803 samples in every frame"); check(sq > 0, "audio is not silent"); check(clicks == 0, "no isolated clicks"); check(bd / bn < 1.5 * sumd / n + 5, "frame joins are continuous");
      FILE* w = fopen(v[3], "wb"); uint32_t db = (uint32_t)a.size() * 2, x; uint16_t h; auto u4 = [&](uint32_t q) { x = q; fwrite(&x, 4, 1, w); }; auto u2 = [&](uint16_t q) { h = q; fwrite(&h, 2, 1, w); }; fwrite("RIFF", 1, 4, w); u4(36 + db); fwrite("WAVEfmt ", 1, 8, w); u4(16); u2(1); u2(2); u4(48000); u4(192000); u2(4); u2(16); fwrite("data", 1, 4, w); u4(db); fwrite(a.data(), 2, a.size(), w); fclose(w); }
    SessionController s(v[4]); Settings cfg; cfg.snd_mute = true; s.setSettings(cfg); s.setInputProvider([] { return InputFrame{}; });
    if (int secs = atoi(v[5])) { s.launch(v[1]); for (int i = 0; i < 400 && !s.running(); i++) spin(25); spin(3000); auto a0 = s.audioCounters(); spin(secs * 1000); auto t = s.audioCounters();
        printf("%d s playback: underruns %ld, dropped %ld, played %.2f s, ring level %d..%d frames, ratio %.5f, emu %.2f fps\n", secs, t.underruns - a0.underruns, t.droppedFrames - a0.droppedFrames, (t.playedFrames - a0.playedFrames) / 48000., t.minLevel, t.maxLevel, t.ratio, s.emuFps());
        check(t.playedFrames - a0.playedFrames > secs * 40000L, "audio device consumed the stream"); check(t.underruns == a0.underruns && t.droppedFrames == a0.droppedFrames, "no underruns or drops"); }
    int loops = atoi(v[6]); int okc = 0; for (int i = 0; i < loops; i++) { s.launch(v[1]); spin((i * 37) % 400); s.launch(v[7]); spin((i * 53) % 300); s.launch(v[1]); if (i % 3 == 0) for (int k = 0; k < 400 && !s.running(); k++) spin(10); if (i % 5 == 0) { s.reset(); s.setFastForward(true); spin(60); } if (i % 4 == 1) s.stop(); okc++; printf("."); }
    if (loops) { printf("\n"); s.launch(v[1]); for (int k = 0; k < 400 && !s.running(); k++) spin(10); spin(1500); check(okc == loops && s.state() == "running" && s.emuFps() > 50, "game still runs after the switch loop"); }
    s.stop(); printf("%s\n", bad ? "FAILED" : "ALL PASSED"); return bad != 0;
}
