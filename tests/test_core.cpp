// LINK: core shared
// Headless core tests. Works on copies in the build dir only.
// usage: test_core <rom copy> <outdir> [packetdir]
#include <QCoreApplication>
#include <QImage>
#include <QDir>
#include <QFile>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <set>
#include "core/EmuSession.h"
#include "core/PacketIO.h"
using namespace duo;
static int g_fail = 0;
static void check(bool ok, const char* what) { printf("%s  %s\n", ok ? "PASS" : "FAIL", what); if (!ok) g_fail++; }
static void png(const std::array<uint32_t, 49152>& px, const QString& path) { QImage((const uchar*)px.data(), 256, 192, QImage::Format_RGBX8888).copy().save(path); }
static InputFrame script(uint64_t f) {
    InputFrame i; uint64_t s = f % 120;
    if (f > 300 && s < 8) i.keys &= ~1u;
    else if (f > 300 && s >= 40 && s < 48) i.keys &= ~8u;
    else if (f > 300 && s >= 80 && s < 88) { i.touching = true; i.x = 128; i.y = 96; }
    return i;
}
// layered formula evaluated with scene alpha 0 must equal the picture wherever the native 3D is empty; at a=255 it must stay inside range
static double reviewLayers(const CapScreen& s, double* cover) {
    double e = 0; int n = 0, on = 0;
    for (int i = 0; i < 49152; i++) {
        uint32_t a = s.above[i], f = s.final[i]; uint32_t w = a >> 24; if (w) on++;
        if (w > 1) continue; // 3D contributes here: covered by the recomposition check in the renderer test
        for (int c = 0; c < 3; c++) { e += std::abs((int)((a >> (8 * c)) & 255) - (int)((f >> (8 * c)) & 255)); n++; }
    }
    *cover = on / 49152.0; return n ? e / n : 0;
}
// Every pixel must be explainable: final = above + w * X for one X in 0..255 (X = the 3D over what lies below). Returns the share that is not.
static double unexplained(const CapScreen& s) {
    int bad = 0;
    for (int i = 0; i < 49152; i++) { double w = (s.above[i] >> 24) / 255.0; bool ok = true;
        for (int c = 0; c < 3; c++) { double A = (s.above[i] >> (8 * c)) & 255, F = (s.final[i] >> (8 * c)) & 255; if (F < A - 6 || F > A + w * 255 + 6) ok = false; }
        bad += !ok; }
    return bad / 49152.0;
}
int main(int argc, char** argv) {
    QCoreApplication app(argc, argv); setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc < 3) { printf("usage: test_core rom outdir [packets]\n"); return 2; }
    std::string out = argv[2], pk = argc > 3 ? argv[3] : ""; QDir().mkpath(QString::fromStdString(out));
    if (!pk.empty()) QDir().mkpath(QString::fromStdString(pk));
    const int frames = argc > 4 ? atoi(argv[4]) : 2400;
    EmuSession e; std::string err; e.setPersistSaves(false); e.setRtc(2006, 6, 15, 10, 0, 0);
    bool ok = e.load(argv[1], "", [](float f, const char* s) { printf("  %3d%% %s\n", int(f * 100), s); }, &err);
    check(ok, "load"); if (!ok) { printf("%s\n", err.c_str()); return 1; }
    printf("title '%s' code %s rev %d save %zu bytes\n", e.info().title.c_str(), e.info().gameCode.c_str(), e.info().revision, e.saveMemory().size());
    PacketPtr prev, best; size_t bestPolys = 0; int dumps = 0; double ms = 0; int with3d = 0; size_t audio = 0; double worst = 0, bad = 0; int nextDump = 0; std::set<uint64_t> scenes;
    for (int f = 0; f < frames; f++) {
        auto p = e.runFrame(script(f)); ms += p->emuMs; audio += p->audio.size() / 2;
        bool h3 = p->top.has3D || p->bottom.has3D;
        if (h3) { with3d++; double cov; double er = reviewLayers(p->bottom.has3D ? p->bottom : p->top, &cov); worst = std::max(worst, er); bad = std::max(bad, unexplained(p->bottom.has3D ? p->bottom : p->top)); }
        if (p->scene) scenes.insert(p->scene->sceneId);
        if (p->scene && h3 && p->scene->polygons.size() > bestPolys) { bestPolys = p->scene->polygons.size(); best = p; }
        if (f % 120 == 119) { png(p->top.final, QString::fromStdString(out) + QString("/f%1_top.png").arg(f, 5, 10, QChar('0'))); png(p->bottom.final, QString::fromStdString(out) + QString("/f%1_bot.png").arg(f, 5, 10, QChar('0')));
            printf("f%d polys %zu tex %zu 3D top %d bottom %d ms %.2f\n", f, p->scene ? p->scene->polygons.size() : 0, p->scene ? p->scene->textures.size() : 0, p->top.has3D, p->bottom.has3D, p->emuMs); }
        if (!pk.empty() && h3 && p->scene && prev && prev->scene && prev->scene->sceneId != p->scene->sceneId && p->scene->polygons.size() > 40 && f >= nextDump && dumps < 12) {
            char b[64]; snprintf(b, sizeof b, "/title%02d_a.pkt", dumps); savePacket(*prev, pk + b); snprintf(b, sizeof b, "/title%02d_b.pkt", dumps); savePacket(*p, pk + b); dumps++; nextDump = f + 150; }
        prev = p;
    }
    printf("avg %.3f ms/frame, 3D frames %d, distinct scenes %zu, richest scene %zu polygons, audio %.1f samples/frame\n", ms / frames, with3d, scenes.size(), bestPolys, (double)audio / frames);
    check(best && !best->scene->polygons.empty(), "scene has polygons");
    check(best && !best->scene->textures.empty(), "scene has textures");
    if (best) { savePacket(*best, out + "/best.pkt"); auto b = loadPacket(out + "/best.pkt"); check(b && b->scene && b->scene->polygons.size() == bestPolys && b->bottom.final == best->bottom.final && b->scene->textures.size() == best->scene->textures.size(), "packet round trip"); }
    printf("worst mean 2D layer error %.4f /255\n", worst); check(worst < 1.0, "2D layers reproduce the native picture where the 3D is hidden");
    printf("worst share of pixels the layer formula cannot reproduce: %.5f\n", bad); check(bad < 0.002, "layer formula can reproduce every 3D frame");
    std::vector<uint8_t> st; check(e.saveState(st), "save state"); printf("state %zu bytes\n", st.size());
    QFile sf(QString::fromStdString(out + "/title.mln")); if (sf.open(QIODevice::WriteOnly)) sf.write((const char*)st.data(), st.size()); sf.close();
    auto run = [&](bool pic) { PacketPtr p; for (int f = 0; f < 300; f++) p = e.runFrame(script(f + 1000), pic || f == 299); return std::pair(e.stateHash(), p); };
    auto a = run(true); check(e.loadState(st.data(), st.size(), &err), "load state"); auto b = run(true);
    check(a.first == b.first, "save, 300 frames == load, 300 frames (state hash)"); check(a.second->bottom.final == b.second->bottom.final && a.second->top.final == b.second->top.final, "same picture after load");
    e.loadState(st.data(), st.size(), &err); auto t0 = std::chrono::steady_clock::now(); auto c = run(false); double sk = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / 300;
    check(c.first == a.first, "fast seek (no picture) is state exact"); printf("seek %.3f ms/frame\n", sk);
    printf("hash %016llx\n%s\n", (unsigned long long)a.first, g_fail ? "FAILED" : "ALL PASSED"); return g_fail != 0;
}
