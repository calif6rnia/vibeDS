// LINK: core shared
// SessionController + StatesModel: pacing, pause, step, states, undo, save import, isolation. Muted. usage: test_session <rom copy> <empty data dir>
#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QThread>
#include <cstdio>
#include "core/SessionController.h"
#include "core/StatesModel.h"
using namespace duo;
static int bad = 0; static void check(bool ok, const char* w) { printf("%s  %s\n", ok ? "PASS" : "FAIL", w); bad += !ok; }
static void spin(int ms) { QElapsedTimer t; t.start(); while (t.elapsed() < ms) { QCoreApplication::processEvents(QEventLoop::AllEvents, 10); QThread::msleep(2); } }
int main(int c, char** v) {
    QCoreApplication app(c, v); setvbuf(stdout, nullptr, _IONBF, 0); if (c < 3) return 2;
    SessionController s(v[2]); StatesModel st(&s); Settings cfg; cfg.snd_mute = true; s.setSettings(cfg); QString last; QObject::connect(&st, &StatesModel::notice, [&](const QString& t) { last = t; printf("  notice: %s\n", qPrintable(t)); });
    std::atomic<int> before{0}, after{0}, prov{0}; bool hook = false; s.beforeBoot = [&](const QString&, std::function<void(float, const char*)> p) { hook = true; p(0.5f, "Preparing"); return true; };
    s.setInputProvider([&] { prov++; return InputFrame{}; }); s.onFrame = [&](uint64_t, const InputFrame&) { before++; }; s.setOnFrame([&](EmuSession&, const InputFrame&, const PacketPtr&) { after++; });
    s.launch(v[1]); check(s.state() == "loading", "state loading"); for (int i = 0; i < 400 && s.state() == "loading"; i++) spin(25);
    check(s.state() == "running", "state running"); if (s.state() != "running") { printf("%s\n", qPrintable(s.error())); return 1; } check(hook, "beforeBoot ran");
    spin(9000); int a0 = after; QElapsedTimer t; t.start(); spin(6000); double fps = (after - a0) * 1000.0 / t.elapsed(); printf("measured %.3f fps, reported %.2f, scenes/s %.1f\n", fps, s.emuFps(), s.sceneRate());
    check(fps > 59.0 && fps < 60.6, "paced at DS speed"); check(prov == after || std::abs(prov - after) <= 1, "input provider once per frame"); check(std::abs(before - after) <= 1, "hooks once per frame");
    int mid = 0, n = 0; for (int i = 0; i < 200; i++) { PacketPtr p, q; double ph; s.latestPackets(p, q, ph); if (p && q && p->scene && q->scene) { n++; if (p->scene->sceneId != q->scene->sceneId && ph > 0.05 && ph < 0.95) mid++; } spin(5); } printf("interpolable samples %d of %d\n", mid, n); check(mid > 60, "previous/current scene pair with phase");
    s.setPaused(true); spin(100); int f0 = after; spin(300); check(after == f0, "pause stops emulation"); s.stepFrame(); spin(200); check(after == f0 + 1, "frame step runs one frame");
    st.saveSlot(3); st.save("Fishing / pond"); check(st.count() == 2, "slot and named state listed"); check(QFile::exists(s.statesDir() + "/slot.ml3") && QFile::exists(s.statesDir() + "/slot.ml3.png"), "state file and thumbnail");
    uint64_t h1 = 0, h2 = 0, h3 = 0; s.invokeOnEmuSync([&](EmuSession& e) { h1 = e.stateHash(); }); s.setPaused(false); spin(700); s.setPaused(true); spin(60); s.invokeOnEmuSync([&](EmuSession& e) { h2 = e.stateHash(); });
    st.loadSlot(3); s.invokeOnEmuSync([&](EmuSession& e) { h3 = e.stateHash(); }); check(h1 != h2, "state moved on"); printf("  %016llx %016llx %016llx\n", (unsigned long long)h1, (unsigned long long)h2, (unsigned long long)h3);
    check(st.canUndo(), "undo available"); st.undoLoad(); check(last == "Load undone", "undo load"); st.loadSlot(7); st.saveResume(); check(st.hasResume(), "resume state");
    auto hash = [&] { uint64_t h = 0; s.invokeOnEmuSync([&](EmuSession& e) { h = e.stateHash(); }); return h; };
    { // resume: move on, load it, one paused refresh frame runs after each load, so two loads must agree
        s.setPaused(false); spin(400); s.setPaused(true); spin(60); uint64_t moved = hash(); st.loadResume(); spin(150); uint64_t a = hash(); check(last == "Loaded your last session", "loadResume"); st.loadResume(); spin(150); check(a == hash() && a != moved, "resume restores the same point"); }
    { int named = -1; for (int i = 0; i < st.count(); i++) if (st.data(st.index(i), StatesModel::SlotRole).toInt() == 0) named = i; QString src = st.data(st.index(named), StatesModel::PathRole).toString(), ex = QString(v[2]) + "/exported.ml1";
        st.exportState(named, QUrl::fromLocalFile(ex)); auto all = [](const QString& p) { QFile f(p); if (!f.open(QIODevice::ReadOnly)) return QByteArray(); return f.readAll(); }; check(!all(ex).isEmpty() && all(ex) == all(src), "export state is an exact copy");
        int n0 = st.count(); st.importState(QUrl::fromLocalFile(ex)); check(st.count() == n0 + 1, "import state"); int im = -1; for (int i = 0; i < st.count(); i++) if (st.data(st.index(i), StatesModel::NameRole).toString() == "exported") im = i; check(im >= 0, "imported state listed"); st.load(im); check(last == "Loaded exported", "imported state loads");
        QFile j(QString(v[2]) + "/junk.mln"); if (j.open(QIODevice::WriteOnly)) j.write("not a state"); j.close(); st.importState(QUrl::fromLocalFile(j.fileName())); check(st.count() == n0 + 1, "junk is refused");
        for (int i = 0; i < st.count(); i++) if (st.data(st.index(i), StatesModel::NameRole).toString() == "exported") im = i; QString ip = st.data(st.index(im), StatesModel::PathRole).toString(); st.remove(im); check(st.count() == n0 && !QFile::exists(ip) && QFile::exists(src), "delete removes only that state (recycle bin)"); }
    { QByteArray b(262144, char(0xFF)); b += "|<--Snip above here to create a raw sav by excluding this DeSmuME savedata footer:"; b += QByteArray(122 - 82 - 16, 0); b += "|-DESMUME SAVE-|"; QFile f(QString(v[2]) + "/t.dsv"); if (f.open(QIODevice::WriteOnly)) f.write(b); f.close(); check(s.importSave(QUrl::fromLocalFile(f.fileName())), "import .dsv"); check(QFile(s.savePath()).size() == 262144, "footer stripped"); }
    s.setPaused(false); s.setFastForward(true); spin(1500); printf("fast forward %.0f fps\n", s.emuFps()); check(s.speed() > 1.3, "fast forward");
    check(!s.screenshot().isEmpty(), "screenshot"); s.stop(); check(s.state() == "idle", "stop"); s.launch("C:/nope.nds"); spin(600); check(s.state() == "error" && !s.error().isEmpty(), "missing file reports an error"); s.stop();
    printf("%s\n", bad ? "FAILED" : "ALL PASSED"); return bad != 0;
}
