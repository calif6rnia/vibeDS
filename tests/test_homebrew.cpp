// LINK: core input shared
// Window coordinates / controller -> Layout -> Pad -> emulated console, on legally redistributable homebrew.
// usage: test_homebrew <dir with .nds> <outdir> [jit|nolit|nobranch|nofast|block1]
#include "core/EmuSession.h"
#include "NDS.h"
#include "Args.h"
#include "input/InputManager.h"
#include "input/LayoutEngine.h"
#include <QCoreApplication>
#include <QImage>
#include <QTemporaryDir>
#include <cstdio>
#include <cstring>
#include <set>
using namespace duo;
static void png(const CapScreen& s, const QString& p) { QImage(reinterpret_cast<const uchar*>(s.final.data()), 256, 192, QImage::Format_RGBX8888).copy().save(p); }
int main(int c, char** v) {
    QCoreApplication app(c, v); if (c < 3) return 2; const bool jit = c > 3;   // recompiler only on request: it currently crashes calico based homebrew
    const QString dir = v[1], out = v[2]; QTemporaryDir td; int bad = 0;
    for (const char* n : { "Textured_Cube", "Toon_Shading", "lesson08", "touch_look", "touch_test" }) {
        EmuSession e; std::string err; Settings st; st.emu_jit = jit; e.setSettings(st); e.setPersistSaves(false);
        if (!e.load((dir + "/" + n + ".nds").toStdString(), (td.path() + "/" + n + ".sav").toStdString(), {}, &err)) { std::printf("FAIL %s: %s\n", n, err.c_str()); bad++; continue; }
        e.setSettings(st);
        if (jit && c > 3) { melonDS::JITArgs a; const std::string o = v[3];   // isolate a recompiler option: nolit nobranch nofast block1
            if (o == "nolit") a.LiteralOptimizations = false; if (o == "nobranch") a.BranchOptimizations = false; if (o == "nofast") a.FastMemory = false; if (o == "block1") a.MaxBlockSize = 1;
            e.nds()->SetJITArgs(a); }
        InputManager m; m.setSettings(st); Layout l; l.setSettings(st); l.setWindowWidth(1920); l.setWindowHeight(1080); l.setHas3DBottom(true);
        PacketPtr p; const bool touch = QString(n) == "touch_test";
        for (int i = 0; i < 150; i++) { m.step(1 / 60.0); p = e.runFrame(m.current()); }
        const size_t polys = p->scene ? p->scene->polygons.size() : 0;
        std::set<uint32_t> cols(p->top.final.begin(), p->top.final.end()); for (auto x : p->bottom.final) cols.insert(x);
        bool ok = cols.size() > 1 && (touch || polys > 0);
        if (touch) {
            // click at window (1230, 720): DS x = (1230/1920-.5)*192*16/9+128 = 176, y = 720/1080*192 = 128; plus controller A (pad B) and Up
            const QVariantMap t = l.touchAt(1230, 720); const auto before = p->bottom.final; PadState ps; ps.buttons = 1u << 1 | 1u << 11; m.injectPad(ps); m.setPointer(t["x"].toDouble(), t["y"].toDouble(), true);
            for (int i = 0; i < 20; i++) { m.step(1 / 60.0); p = e.runFrame(m.current()); }
            std::printf("touch_test: window (1230,720) -> DS (%d,%d), keys %03X; the console sees touch=%d (%d,%d) keys %03X\n", t["x"].toInt(), t["y"].toInt(), m.peek().keys, p->touching, p->touchX, p->touchY, p->keys);
            ok &= p->bottom.final != before && p->touching && p->touchX == 176 && p->touchY == 128 && (~p->keys & 0xFFF) == 0x41;
        }
        png(p->top, out + "/" + n + "_top.png"); png(p->bottom, out + "/" + n + "_bottom.png");
        std::printf("%s %s: '%s' %zu polygons, %zu textures, %zu colours\n", ok ? "PASS" : "FAIL", n, e.info().title.c_str(), polys, p->scene ? p->scene->textures.size() : 0, cols.size()); bad += !ok;
    }
    return bad != 0;
}
