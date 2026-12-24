// LINK: input shared
#include "input/LayoutEngine.h"
#include "input/InputManager.h"
#define SDL_MAIN_HANDLED   // keeps SDL from renaming `main`
#include <SDL.h>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include "signal_log.h"
#include <QTemporaryDir>
#include <cmath>
#include <cstdio>
using namespace duo;
static int g_ok = 0, g_bad = 0;
#define CHECK(c, ...) do { if (c) g_ok++; else { g_bad++; if (g_bad < 40) { std::printf("FAIL %s:%d %s  ", __FILE__, __LINE__, #c); std::printf(__VA_ARGS__); std::puts(""); } } } while (0)
enum { K_A = 1, K_B = 2, K_SEL = 4, K_START = 8, K_RIGHT = 16, K_LEFT = 32, K_UP = 64, K_DOWN = 128, K_R = 256, K_L = 512, K_X = 1024, K_Y = 2048 };
static uint32_t held(const InputFrame& f) { return ~f.keys & 0xFFF; }

static void layoutTests() {
    const double wins[][2] = { {1280,720},{1920,1080},{800,600},{2560,1080},{390,844},{700,1000},{640,640},{333,217} };
    long combos = 0, trips = 0;
    for (auto& w : wins) for (int lay = 0; lay < 2; lay++) for (int mainTop = 0; mainTop < 2; mainTop++) for (int dual = 0; dual < 2; dual++) for (int tf = 0; tf < 2; tf++)
    for (int rot = 0; rot < 360; rot += 90) for (int asp = 0; asp < 4; asp++) for (int d3 = 0; d3 < 4; d3++) for (int pad = 0; pad < 2; pad++) for (int ex = 0; ex < 2; ex++) for (double split : { 0.3, 0.5, 0.7 }) {
        if (lay == 0 && (dual || tf || split != 0.5)) continue;
        Settings s; s.disp_layout = lay; s.disp_main = mainTop; s.disp_dual = dual; s.disp_touch_first = tf; s.disp_rotation = rot; s.disp_aspect = asp; s.disp_onscreen_pad = pad; s.disp_split = split; s.disp_gap = 16;
        LayoutInput in; in.width = w[0]; in.height = w[1]; in.has3DTop = d3 & 1; in.has3DBottom = d3 & 2; in.secondExpanded = ex;
        const LayoutResult L = computeLayout(s, in); combos++;
        const QRectF win(-1, -1, w[0] + 2, w[1] + 2);
        CHECK(win.contains(L.main.rect), "main outside");
        if (L.second.visible) CHECK(win.contains(L.second.rect), "second outside lay%d rot%d", lay, rot);
        if (lay && !ex) CHECK(!L.main.rect.intersects(L.second.rect), "dual overlap");
        if (L.padReserved) { CHECK(!L.padRect.intersects(L.main.rect.adjusted(1,1,-1,-1)), "pad overlaps main"); CHECK(L.padRect.height() > 0.4 * L.padRect.width() - 1 || L.padRect.height() > 0.41 * w[1], "pad too small"); }
        for (auto* p : { &L.main, &L.second }) if (p->visible) {
            const double a = rot % 180 ? p->rect.height() / p->rect.width() : p->rect.width() / p->rect.height();
            CHECK(std::fabs(a / p->aspect - 1) < 0.04, "aspect %f vs %f (%.0fx%.0f)", a, p->aspect, p->rect.width(), p->rect.height());
        }
        const bool m3 = mainTop ? in.has3DTop : in.has3DBottom;
        if (!m3) CHECK(std::fabs(L.main.aspect - 4.0 / 3) < 1e-9, "flat screen must stay 4:3");
        if (m3 && !lay && asp == 1) CHECK(std::fabs(L.main.aspect - 16.0 / 9) < 1e-9, "16:9");
        const ScreenPlacement& t = L.main.bottom ? L.main : L.second;
        const bool covered = &t == &L.main && L.second.visible;
        if (t.visible) for (int y = 0; y < 192; y += 19) for (int x = 0; x < 256; x += 17) {
            const QPointF p = touchToWindow(L, x + 0.5, y + 0.5);
            const TouchHit h = hitTest(L, p.x(), p.y());
            const double tol = std::ceil(192.0 / std::min(t.rect.height(), t.rect.width()) * 0.51);
            if (covered && L.second.rect.contains(p)) { CHECK(h.hit && !h.touch, "topmost must win"); const TouchHit d = mapToTouchScreen(L, p.x(), p.y()); CHECK(std::abs(d.x - x) <= tol && std::abs(d.y - y) <= tol, "drag"); }
            else CHECK(h.hit && h.touch && h.inside && std::abs(h.x - x) <= tol && std::abs(h.y - y) <= tol, "round trip %d,%d -> %d,%d", x, y, h.x, h.y);
            trips++;
        }
        const TouchHit far1 = mapToTouchScreen(L, -5000, -5000), far2 = mapToTouchScreen(L, 9000, 9000);
        if (t.visible) { CHECK(!far1.inside && (far1.x == 0 || far1.x == 255) && (far1.y == 0 || far1.y == 191), "clamp"); CHECK(far1.x != far2.x && far1.y != far2.y, "clamp corners"); }
    }
    std::printf("layout: %ld combinations, %ld touch round trips\n", combos, trips);
    {   // exact numbers
        Settings s; LayoutInput in; in.width = 1920; in.height = 1080; in.has3DBottom = true;
        LayoutResult L = computeLayout(s, in);
        CHECK(L.main.rect == QRectF(0, 0, 1920, 1080), "full HD 16:9");
        TouchHit h = hitTest(L, 960, 540); CHECK(h.x == 128 && h.y == 96 && h.inside, "centre %d %d", h.x, h.y);
        h = hitTest(L, 240, 900); CHECK(h.x == 0 && h.inside, "4:3 left edge x=%d", h.x);
        h = hitTest(L, 100, 900); CHECK(h.touch && h.x == 0 && !h.inside, "wide edge clamps");
        h = hitTest(L, 1679, 900); CHECK(h.x == 255 && h.inside, "4:3 right edge x=%d", h.x);
        CHECK(L.second.rect.width() == 461 && L.second.rect.right() < 1920 && L.second.rect.right() > 1880, "pip %f..%f", L.second.rect.x(), L.second.rect.right());
        CHECK(std::fabs(L.second.opacity - 0.95) < 1e-9 && L.second.z > L.main.z, "pip z/opacity");
        in.secondExpanded = true; const LayoutResult E = computeLayout(s, in);
        CHECK(E.second.rect.height() > 2 * L.second.rect.height() && std::fabs(E.second.rect.center().x() - 960) <= 1 && E.second.opacity == 1 && E.pipRect == L.second.rect, "enlarged");
        in.secondExpanded = false; s.disp_rotation = 90; in.width = 1080; in.height = 1920; L = computeLayout(s, in);
        h = hitTest(L, 1079, 960); CHECK(h.y == 0 && h.x == 128, "rot 90: right edge is the picture's top (%d,%d)", h.x, h.y);
        s = Settings(); s.disp_layout = 1; s.disp_onscreen_pad = true; in = {}; in.width = 390; in.height = 844; in.has3DBottom = true; L = computeLayout(s, in);
        CHECK(L.portrait && L.padReserved && !L.main.rect.isEmpty() && L.second.rect.y() == 0 && L.main.rect.y() >= L.second.rect.bottom() && L.padRect.y() >= L.main.rect.bottom() - 1 && L.main.rect.width() > 380, "phone portrait: main w %f", L.main.rect.width());
        s.disp_onscreen_pad = false; s.disp_split = 0.7; in.width = 1280; in.height = 720; in.has3DBottom = false; L = computeLayout(s, in);
        CHECK(std::fabs(L.second.rect.height() - 504) <= 1 && std::fabs(L.main.rect.height() - 216) <= 1, "split 70/30: %f %f", L.second.rect.height(), L.main.rect.height());
        s.disp_touch_first = true; L = computeLayout(s, in); CHECK(L.main.rect.y() < L.second.rect.y() && std::fabs(L.main.rect.height() - 504) <= 1, "touch first");
        s = Settings(); s.disp_integer = true; s.disp_aspect = 0; L = computeLayout(s, in); CHECK(L.main.rect.size() == QSizeF(768, 576), "integer %f", L.main.rect.height());
    }
    Layout q; SignalLog sp(&q, &Layout::changed); q.setWindowWidth(1600); q.setWindowHeight(900); q.setHas3DBottom(true); q.toggleSecond();
    CHECK(sp.count() == 4 && q.secondExpanded() && q.mainRect().width() == 1600, "Layout object");
    CHECK(q.touchAt(30, 880)["inside"].toBool() == false && q.touchAt(30, 880)["touch"].toBool(), "Layout.touchAt");
}
static void run(InputManager& m, double s) { for (int i = 0; i < (int)std::lround(s / 0.004); i++) m.step(0.004); QCoreApplication::processEvents(); }
static void padTests(const QString& dir) {
    InputManager m; m.setDataDir(dir); Settings s; m.setSettings(s);
    PadState p;
    auto put = [&] { m.injectPad(p); };
    CHECK(held(m.current()) == 0 && !m.current().touching, "idle");
    struct { int b; uint32_t k; } mp[] = { {SDL_CONTROLLER_BUTTON_B, K_A}, {SDL_CONTROLLER_BUTTON_A, K_B}, {SDL_CONTROLLER_BUTTON_Y, K_X}, {SDL_CONTROLLER_BUTTON_X, K_Y}, {SDL_CONTROLLER_BUTTON_LEFTSHOULDER, K_L}, {SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, K_R},
        {SDL_CONTROLLER_BUTTON_START, K_START}, {SDL_CONTROLLER_BUTTON_BACK, K_SEL}, {SDL_CONTROLLER_BUTTON_DPAD_UP, K_UP}, {SDL_CONTROLLER_BUTTON_DPAD_DOWN, K_DOWN}, {SDL_CONTROLLER_BUTTON_DPAD_LEFT, K_LEFT}, {SDL_CONTROLLER_BUTTON_DPAD_RIGHT, K_RIGHT} };
    for (auto& e : mp) { p = {}; p.buttons = 1u << e.b; put(); m.step(.004); m.current(); CHECK(held(m.current()) == e.k, "button %d -> %x", e.b, held(m.current())); p = {}; put(); m.step(.004); m.current(); CHECK(held(m.current()) == 0, "release"); }
    p.buttons = 1u << SDL_CONTROLLER_BUTTON_B; put(); m.step(.002); p = {}; put(); m.step(.002); CHECK(held(m.current()) == K_A, "sub-frame tap latched"); CHECK(held(m.current()) == K_A, "a tap lasts two frames"); CHECK(held(m.current()) == 0, "and no longer");
    // left stick as D-pad
    p = {}; p.lx = 1; put(); m.step(.004); m.current(); CHECK(held(m.current()) == K_RIGHT, "ls right");
    p.lx = .7f; p.ly = -.7f; put(); m.step(.004); m.current(); CHECK(held(m.current()) == (K_RIGHT | K_UP), "ls diagonal");
    p.lx = .1f; p.ly = .1f; put(); m.step(.004); m.current(); CHECK(held(m.current()) == 0, "dead zone");
    // right stick stylus
    p = {}; put(); run(m, .1); const double x0 = m.stylusX(), y0 = m.stylusY(); CHECK(!m.stylusVisible(), "hidden at rest");
    p.rx = 1; put(); run(m, .1); const double v1 = (m.stylusX() - x0) / .1; const double xa = m.stylusX(); run(m, .3); const double v2 = (m.stylusX() - xa) / .3;
    CHECK(v1 > 40 && v2 > v1 * 1.2 && std::fabs(m.stylusY() - y0) < 1e-6, "acceleration %.1f -> %.1f px/s", v1, v2);
    CHECK(m.stylusVisible() && !m.stylusDown() && !m.current().touching, "aiming does not touch");
    p.rx = .1f; put(); run(m, .02); const double xb = m.stylusX(); run(m, .2); CHECK(m.stylusX() == xb, "stylus dead zone");
    p.rx = 0; p.rt = 1; put(); run(m, .03); InputFrame f = m.current(); CHECK(f.touching && std::abs(f.x - m.stylusX()) <= 1 && std::abs(f.y - m.stylusY()) <= 1 && m.stylusDown(), "RT presses at the cursor");
    p.ry = 1; put(); run(m, .2); InputFrame f2 = m.current(); CHECK(f2.touching && f2.y > f.y + 5, "RT held drags %d->%d", f.y, f2.y);
    run(m, 3); CHECK(m.stylusY() == 191 && m.current().y == 191, "clamped");
    p = {}; put(); run(m, .02); CHECK(!m.current().touching, "RT release"); run(m, 2.6); CHECK(!m.stylusVisible(), "cursor hides");
    std::printf("stylus speed: %.0f px/s at first, %.0f px/s held\n", v1, v2);
    // left stick simulated touch
    s.in_leftstick_touch = true; m.setSettings(s);
    p.lx = 1; put(); m.step(.004); f = m.current(); CHECK(f.touching && f.x > 145 && f.x < 165 && std::abs(f.y - 96) <= 1 && held(f) == 0, "pen lands near the centre: %d,%d", f.x, f.y);
    run(m, .3); f = m.current(); CHECK(f.touching && std::abs(f.x - 208) <= 2 && std::abs(f.y - 96) <= 1, "holds to the right: %d,%d", f.x, f.y);
    p.lx = 0; p.ly = -1; put(); run(m, .3); f = m.current(); CHECK(std::abs(f.x - 128) <= 2 && std::abs(f.y - 16) <= 2, "steers up without lifting: %d,%d", f.x, f.y);
    p.ly = 0; put(); m.step(.004); CHECK(!m.current().touching, "release lifts the pen");
    p.lx = -1; put(); m.step(.004); CHECK(!m.current().touching, "pen stays up between strokes"); run(m, .036); f = m.current(); CHECK(f.touching && f.x < 128 && f.x > 80, "re-centred: %d", f.x);
    p.rt = 1; put(); m.step(.004); CHECK(!m.current().touching, "source change lifts the pen"); run(m, .03); f = m.current(); CHECK(f.touching && std::abs(f.x - m.stylusX()) <= 1, "stylus has priority");
    m.setPointer(20, 30, true); f = m.current(); CHECK(f.touching && f.x == 20 && f.y == 30, "pointer has priority"); m.setPointer(0, 0, false); m.current(); m.current(); 
    p = {}; put(); run(m, .05); m.current(); CHECK(!m.current().touching, "all up");
    m.setPointer(77, 88, true); m.setPointer(77, 88, false); f = m.current(); CHECK(f.touching && f.x == 77 && f.y == 88, "quick click"); m.current(); m.current(); CHECK(!m.current().touching, "quick click ends");
    // game map
    m.setGameMap({ {"leftstick_touch", true}, {"touch_center", QVariantList{ 128, 110 }}, {"touch_radius", 50}, {"bindings", QVariantMap{ {"a", QVariantMap{ {"pad", "x"} }}, {"y", QVariantMap{ {"pad", "b"} }} }} });
    s.in_leftstick_touch = false; m.setSettings(s); p = {}; p.ly = -1; p.buttons = 1u << SDL_CONTROLLER_BUTTON_X; put(); run(m, .3); m.current(); f = m.current(); CHECK(held(f) == K_A && std::abs(f.y - 60) <= 2, "profile map keys %x y %d", held(f), f.y);
    m.setGameMap({}); p = {}; put(); run(m, .05); m.current();
    // hotkeys
    SignalLog hk(&m, &InputManager::hotkey), mn(&m, &InputManager::menu), nav(&m, &InputManager::navigate), acc(&m, &InputManager::accept), bk(&m, &InputManager::back), tb(&m, &InputManager::tab);
    p.buttons = 1u << SDL_CONTROLLER_BUTTON_LEFTSTICK; put(); run(m, .1); CHECK(hk.count() == 1 && hk[0][0] == "expand", "L3 enlarges once"); hk.clear();
    p = {}; p.lt = 1; put(); run(m, .05); p = {}; put(); run(m, .05); CHECK(hk.count() == 2 && hk[0][0] == "fastforward" && hk[0][1].toBool() && !hk[1][1].toBool(), "LT hold");
    p.buttons = 1u << SDL_CONTROLLER_BUTTON_GUIDE; put(); run(m, .02); p = {}; put(); run(m, .02); CHECK(mn.count() == 1, "guide");
    p.buttons = 1u << SDL_CONTROLLER_BUTTON_BACK | 1u << SDL_CONTROLLER_BUTTON_START; put(); run(m, .02); CHECK(mn.count() == 2, "View+Menu"); p = {}; put(); run(m, .02); m.current();
    // menu navigation
    p.buttons = 1u << SDL_CONTROLLER_BUTTON_A; put(); m.step(.004); m.setMenuOpen(true); run(m, .1); CHECK(acc.count() == 0, "button held while opening does not accept"); CHECK(held(m.current()) == 0, "menu blocks the game");
    p = {}; put(); run(m, .02); p.buttons = 1u << SDL_CONTROLLER_BUTTON_A; put(); run(m, .1); CHECK(acc.count() == 1, "accept once");
    p.buttons = 1u << SDL_CONTROLLER_BUTTON_B; put(); run(m, .02); CHECK(bk.count() == 1, "back");
    p.buttons = 1u << SDL_CONTROLLER_BUTTON_LEFTSHOULDER; put(); run(m, .02); p.buttons = 1u << SDL_CONTROLLER_BUTTON_RIGHTSHOULDER; put(); run(m, .02); CHECK(tb.count() == 2 && tb[0][0].toInt() == -1 && tb[1][0].toInt() == 1, "tabs");
    p.buttons = 1u << SDL_CONTROLLER_BUTTON_DPAD_DOWN; put(); run(m, .3); CHECK(nav.count() == 1 && nav[0][0] == "down", "one step before the repeat"); run(m, .5); CHECK(nav.count() >= 5 && nav.count() <= 7, "auto repeat %d", (int)nav.count()); nav.clear();
    p = {}; p.lx = -1; put(); run(m, .02); CHECK(nav.count() == 1 && nav[0][0] == "left", "stick navigation");
    p = {}; p.buttons = 1u << SDL_CONTROLLER_BUTTON_START; put(); run(m, .02); CHECK(mn.count() == 3, "start closes the menu"); m.setMenuOpen(false); run(m, .05); m.current(); CHECK(held(m.current()) == 0, "held start is not passed to the game"); p = {}; put(); run(m, .02);
    // keyboard
    CHECK(m.handleKey(Qt::Key_X, true, 0)["consumed"].toBool(), "key"); m.handleKey(Qt::Key_Left, true, 0); m.current(); CHECK(held(m.current()) == (K_A | K_LEFT), "keys");
    m.handleKey(Qt::Key_X, false, 0); m.handleKey(Qt::Key_Left, false, 0); CHECK(held(m.current()) == 0, "key release");
    QVariantMap r = m.handleKey(Qt::Key_F6, true, Qt::ShiftModifier); CHECK(r["action"] == "quickslot" && r["slot"].toInt() == 2 && r["save"].toBool(), "shift+F6"); r = m.handleKey(Qt::Key_F5, true, 0); CHECK(r["slot"].toInt() == 1 && !r["save"].toBool(), "F5");
    CHECK(m.handleKey(Qt::Key_Period, true, 0)["action"] == "framestep" && m.handleKey(Qt::Key_Escape, true, 0)["action"] == "menu", "period, escape"); CHECK(!m.handleKey(Qt::Key_X, true, Qt::ControlModifier)["consumed"].toBool(), "ctrl+x free");
    m.handleKey(Qt::Key_X, true, 0); m.releaseAll(); CHECK(held(m.current()) == 0, "focus loss");
    m.press("up", true); CHECK(held(m.current()) == K_UP, "on-screen pad"); m.press("up", false); CHECK(held(m.current()) == K_UP, "a tap lasts two frames"); CHECK(held(m.current()) == 0, "on-screen release");
    // capture, swap, persistence
    SignalLog sw(&m, &InputManager::bindingSwapped);
    m.beginCapture("a", "key"); CHECK(m.capturing(), "capturing"); m.handleKey(Qt::Key_Z, true, 0); CHECK(!m.capturing() && sw.count() == 1 && sw[0][1] == "b", "conflict is swapped");
    m.handleKey(Qt::Key_Z, false, 0);
    p.buttons = 1u << SDL_CONTROLLER_BUTTON_DPAD_UP; put(); m.beginCapture("pause", "pad"); run(m, .05); CHECK(m.capturing(), "held button ignored"); p = {}; put(); run(m, .02); p.rt = 1; put(); run(m, .02); CHECK(!m.capturing() && sw.count() == 2 && sw[1][1] == "stylus", "pad capture RT");
    p = {}; put(); run(m, .02);
    m.beginCapture("x", "key"); m.handleKey(Qt::Key_Escape, true, 0); CHECK(!m.capturing(), "escape cancels");
    m.setBinding("l", "key", "Shift+Q"); m.setBinding("record", "pad", "misc1");
    InputManager n; n.setDataDir(dir); CHECK(n.bindings() == m.bindings(), "bindings persist"); n.handleKey(Qt::Key_Z, true, 0); CHECK(held(n.current()) == K_A, "restored Z = A");
    int conf = 0; for (const auto& b : n.bindings()) conf += !b.toMap()["conflict"].toString().isEmpty(); CHECK(conf == 0, "no conflicts");
    n.resetBindings(); InputManager o; o.setDataDir(dir); o.handleKey(Qt::Key_X, true, 0); CHECK(held(o.current()) == K_A, "reset persists");
}
// Real SDL device path: a virtual controller is attached to SDL and read back through hotplug + polling.
static void sdlTests(const QString& dir) {
    InputManager m; m.setDataDir(dir); m.setSettings(Settings());
    CHECK(m.initSdl(), "SDL: %s", SDL_GetError());
    SDL_VirtualJoystickDesc d; SDL_zero(d); d.version = SDL_VIRTUAL_JOYSTICK_DESC_VERSION; d.type = SDL_JOYSTICK_TYPE_GAMECONTROLLER; d.naxes = SDL_CONTROLLER_AXIS_MAX; d.nbuttons = SDL_CONTROLLER_BUTTON_MAX; d.vendor_id = 0x1209; d.product_id = 0xD501; d.name = "Duolume Test Pad";
    d.button_mask = (1u << SDL_CONTROLLER_BUTTON_MAX) - 1; d.axis_mask = 0x3F;
    const int before = SDL_NumJoysticks(), ix = SDL_JoystickAttachVirtualEx(&d);
    if (ix < 0) { std::printf("SDL virtual joystick NOT AVAILABLE: %s\n", SDL_GetError()); g_bad++; return; }
    auto poll = [&] { SDL_JoystickUpdate(); m.pollHardware(); m.step(.004); QCoreApplication::processEvents(); };
    poll(); CHECK(m.connected(), "hotplug attach"); std::printf("SDL: %d physical, virtual index %d, name '%s'\n", before, ix, qPrintable(m.name()));
    SDL_Joystick* j = SDL_JoystickOpen(ix);
    for (int a = 4; a < 6; a++) SDL_JoystickSetVirtualAxis(j, a, -32768);
    poll(); m.current(); CHECK(held(m.current()) == 0 && !m.current().touching, "rest %x", held(m.current()));
    SDL_JoystickSetVirtualButton(j, SDL_CONTROLLER_BUTTON_B, 1); poll(); m.current(); CHECK(held(m.current()) == K_A, "virtual B -> DS A: %x", held(m.current())); SDL_JoystickSetVirtualButton(j, SDL_CONTROLLER_BUTTON_B, 0);
    SDL_JoystickSetVirtualAxis(j, SDL_CONTROLLER_AXIS_LEFTX, 32767); poll(); m.current(); CHECK(held(m.current()) == K_RIGHT, "virtual stick %x", held(m.current())); SDL_JoystickSetVirtualAxis(j, SDL_CONTROLLER_AXIS_LEFTX, 0);
    const double x = m.stylusX(); SDL_JoystickSetVirtualAxis(j, SDL_CONTROLLER_AXIS_RIGHTX, 32767); SDL_JoystickSetVirtualAxis(j, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, 32767); for (int i = 0; i < 25; i++) poll();
    CHECK(m.stylusX() > x + 3 && m.current().touching, "virtual right stick + RT"); m.rumble(.5, .5, 50);
    SDL_JoystickClose(j); SDL_JoystickDetachVirtual(ix); poll(); poll(); CHECK(before > 0 || !m.connected(), "hotplug detach");
    m.stop();
    InputManager t; t.setDataDir(dir); t.start(); PadState p; p.buttons = 1u << SDL_CONTROLLER_BUTTON_B; t.injectPad(p); SDL_Delay(400); t.current(); CHECK(held(t.current()) == K_A, "polling thread"); t.stop();
}
int main(int c, char** v) {
    QCoreApplication app(c, v); QTemporaryDir d, e;
    layoutTests(); padTests(d.path()); sdlTests(e.path());
    std::printf("test_input: %d passed, %d failed\n", g_ok, g_bad); return g_bad != 0;
}
