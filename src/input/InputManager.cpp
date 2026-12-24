#include "InputManager.h"
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeySequence>
#include <QMetaObject>
#include <QSaveFile>
#include <QDir>
#include <algorithm>
#include <chrono>
#include <cmath>
namespace duo {
struct PadDevice { SDL_GameController* gc; SDL_JoystickID id; };
namespace {
// DS key bits (melonDS order)
constexpr int kDsCount = 12;                       // actions 0..11 are the DS buttons, bit == index
enum : int { AX_LT = 100, AX_RT, AX_LXN = 110, AX_LXP, AX_LYN, AX_LYP, AX_RXN, AX_RXP, AX_RYN, AX_RYP };
struct ActDef { const char* id; const char* label; const char* group; int key; int pad; };
const ActDef kActs[] = {
    {"a", "A", "Buttons", Qt::Key_X, SDL_CONTROLLER_BUTTON_B}, {"b", "B", "Buttons", Qt::Key_Z, SDL_CONTROLLER_BUTTON_A},
    {"select", "Select", "Buttons", Qt::Key_Backspace, SDL_CONTROLLER_BUTTON_BACK}, {"start", "Start", "Buttons", Qt::Key_Return, SDL_CONTROLLER_BUTTON_START},
    {"right", "Right", "D-pad", Qt::Key_Right, SDL_CONTROLLER_BUTTON_DPAD_RIGHT}, {"left", "Left", "D-pad", Qt::Key_Left, SDL_CONTROLLER_BUTTON_DPAD_LEFT},
    {"up", "Up", "D-pad", Qt::Key_Up, SDL_CONTROLLER_BUTTON_DPAD_UP}, {"down", "Down", "D-pad", Qt::Key_Down, SDL_CONTROLLER_BUTTON_DPAD_DOWN},
    {"r", "R", "Buttons", Qt::Key_W, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER}, {"l", "L", "Buttons", Qt::Key_Q, SDL_CONTROLLER_BUTTON_LEFTSHOULDER},
    {"x", "X", "Buttons", Qt::Key_S, SDL_CONTROLLER_BUTTON_Y}, {"y", "Y", "Buttons", Qt::Key_A, SDL_CONTROLLER_BUTTON_X},
    {"stylus", "Press the stylus", "Touch", Qt::Key_Space, AX_RT},
    {"expand", "Enlarge the second screen", "Shortcuts", Qt::Key_C, SDL_CONTROLLER_BUTTON_LEFTSTICK},
    {"swap", "Swap screens", "Shortcuts", Qt::Key_V, SDL_CONTROLLER_BUTTON_RIGHTSTICK},
    {"menu", "Open the menu", "Shortcuts", Qt::Key_Escape, SDL_CONTROLLER_BUTTON_GUIDE},
    {"fastforward", "Fast forward (hold)", "Shortcuts", Qt::Key_Tab, AX_LT},
    {"pause", "Pause", "Shortcuts", Qt::Key_P, -1},
    {"framestep", "Advance one frame", "Shortcuts", Qt::Key_Period, -1},
    {"record", "Record a clip", "Shortcuts", Qt::Key_F4, -1},
    {"screenshot", "Screenshot", "Shortcuts", Qt::Key_F12, -1},
    {"fullscreen", "Full screen", "Shortcuts", Qt::Key_F11, -1},
    {"overlay", "Settings beside the game", "Shortcuts", Qt::Key_F3, -1},
    {"compare", "Compare with the original (tap or hold)", "Shortcuts", Qt::Key_F2, SDL_CONTROLLER_BUTTON_MISC1},
    {"slot1", "Quick slot 1 (Shift saves)", "Quick slots", Qt::Key_F5, -1}, {"slot2", "Quick slot 2 (Shift saves)", "Quick slots", Qt::Key_F6, -1},
    {"slot3", "Quick slot 3 (Shift saves)", "Quick slots", Qt::Key_F7, -1}, {"slot4", "Quick slot 4 (Shift saves)", "Quick slots", Qt::Key_F8, -1},
    {"slot5", "Quick slot 5 (Shift saves)", "Quick slots", Qt::Key_F9, -1}, {"slot6", "Quick slot 6 (Shift saves)", "Quick slots", Qt::Key_F10, -1},
    {"blow", "Blow into the microphone (hold)", "Microphone", Qt::Key_B, -1},
};
constexpr int kActCount = (int)(sizeof(kActs) / sizeof(kActs[0]));
constexpr int A_STYLUS = 12, A_EXPAND = 13, A_MENU = 15, A_FF = 16, A_FULLSCREEN = 21, A_SCREENSHOT = 20, A_OVERLAY = 22, A_COMPARE = 23, A_SLOT1 = 24, A_BLOW = 30;
enum { SRC_NONE = 0, SRC_PTR, SRC_STYLUS, SRC_LSTICK };

struct PadName { int code; const char* id; const char* label; };
const PadName kPads[] = {
    {SDL_CONTROLLER_BUTTON_A, "a", "A"}, {SDL_CONTROLLER_BUTTON_B, "b", "B"}, {SDL_CONTROLLER_BUTTON_X, "x", "X"}, {SDL_CONTROLLER_BUTTON_Y, "y", "Y"},
    {SDL_CONTROLLER_BUTTON_BACK, "back", "View"}, {SDL_CONTROLLER_BUTTON_GUIDE, "guide", "Guide"}, {SDL_CONTROLLER_BUTTON_START, "start", "Menu"},
    {SDL_CONTROLLER_BUTTON_LEFTSTICK, "leftstick", "L3"}, {SDL_CONTROLLER_BUTTON_RIGHTSTICK, "rightstick", "R3"},
    {SDL_CONTROLLER_BUTTON_LEFTSHOULDER, "leftshoulder", "LB"}, {SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, "rightshoulder", "RB"},
    {SDL_CONTROLLER_BUTTON_DPAD_UP, "dpup", "D-pad up"}, {SDL_CONTROLLER_BUTTON_DPAD_DOWN, "dpdown", "D-pad down"},
    {SDL_CONTROLLER_BUTTON_DPAD_LEFT, "dpleft", "D-pad left"}, {SDL_CONTROLLER_BUTTON_DPAD_RIGHT, "dpright", "D-pad right"},
    {SDL_CONTROLLER_BUTTON_MISC1, "misc1", "Share"}, {SDL_CONTROLLER_BUTTON_PADDLE1, "paddle1", "P1"}, {SDL_CONTROLLER_BUTTON_PADDLE2, "paddle2", "P2"},
    {SDL_CONTROLLER_BUTTON_PADDLE3, "paddle3", "P3"}, {SDL_CONTROLLER_BUTTON_PADDLE4, "paddle4", "P4"}, {SDL_CONTROLLER_BUTTON_TOUCHPAD, "touchpad", "Touchpad"},
    {AX_LT, "lefttrigger", "LT"}, {AX_RT, "righttrigger", "RT"},
    {AX_LXN, "leftx-", "Left stick left"}, {AX_LXP, "leftx+", "Left stick right"}, {AX_LYN, "lefty-", "Left stick up"}, {AX_LYP, "lefty+", "Left stick down"},
    {AX_RXN, "rightx-", "Right stick left"}, {AX_RXP, "rightx+", "Right stick right"}, {AX_RYN, "righty-", "Right stick up"}, {AX_RYP, "righty+", "Right stick down"},
};
int padFromId(const QString& s) { for (auto& p : kPads) if (s.compare(QLatin1String(p.id), Qt::CaseInsensitive) == 0) return p.code; return -1; }
QString padId(int c) { for (auto& p : kPads) if (p.code == c) return QString::fromLatin1(p.id); return {}; }
QString padLabel(int c) { for (auto& p : kPads) if (p.code == c) return QString::fromLatin1(p.label); return {}; }
// Mouse buttons share the keyboard column: code = kMouse | Qt::MouseButton (above Unicode, below Qt's special keys). The left button is always the stylus.
constexpr int kMouse = 0x200000;
struct MouseName { int code; const char* id; const char* label; };
const MouseName kMice[] = { {kMouse | Qt::RightButton, "Mouse Right", "Right click"}, {kMouse | Qt::MiddleButton, "Mouse Middle", "Middle click"},
                            {kMouse | Qt::BackButton, "Mouse Back", "Mouse back"}, {kMouse | Qt::ForwardButton, "Mouse Forward", "Mouse forward"} };
QString keyId(int k) { for (auto& m : kMice) if (m.code == k) return QString::fromLatin1(m.id); return k ? QKeySequence(k).toString(QKeySequence::PortableText) : QString(); }
int keyFromId(const QString& s) { if (s.isEmpty()) return 0; for (auto& m : kMice) if (s == QLatin1String(m.id)) return m.code; QKeySequence q = QKeySequence::fromString(s, QKeySequence::PortableText); return q.isEmpty() ? 0 : (int)q[0].key(); }
QString keyLabel(int k) { for (auto& m : kMice) if (m.code == k) return QString::fromLatin1(m.label); return k == Qt::Key_Backspace ? QStringLiteral("Backspace") : k == Qt::Key_Return ? QStringLiteral("Enter") : (k ? QKeySequence(k).toString(QKeySequence::NativeText) : QString()); }
double clampd(double v, double a, double b) { return v < a ? a : (v > b ? b : v); }
bool pct(const std::set<int>& s, int v) { return s.find(v) != s.end(); }
}

template <class F> void InputManager::post(F&& f) { QMetaObject::invokeMethod(this, std::forward<F>(f), Qt::AutoConnection); }

InputManager::InputManager(QObject* parent) : QObject(parent) {
    for (auto& a : kActs) { Binding b; b.id = a.id; b.label = a.label; b.group = a.group; b.key = b.defKey = a.key; b.pad = b.defPad = a.pad; b_.push_back(b); }
    actPrev_.assign(b_.size(), 0);
}
InputManager::~InputManager() { stop(); }
int InputManager::find(const std::string& id) const { for (size_t i = 0; i < b_.size(); i++) if (b_[i].id == id) return (int)i; return -1; }
int InputManager::effKey(int i) const { auto it = gameB_.find(i); return it != gameB_.end() && it->second.first != -2 && b_[i].key == b_[i].defKey ? it->second.first : b_[i].key; }
int InputManager::effPad(int i) const { auto it = gameB_.find(i); return it != gameB_.end() && it->second.second != -2 && b_[i].pad == b_[i].defPad ? it->second.second : b_[i].pad; }

bool InputManager::padActive(const PadState& s, int c, double dz) {
    if (c < 0) return false;
    if (c < 32) return s.buttons >> c & 1;
    const float t = (float)std::max(0.5, dz);
    switch (c) {
    case AX_LT: return s.lt > 0.35f; case AX_RT: return s.rt > 0.35f;
    case AX_LXN: return s.lx < -t; case AX_LXP: return s.lx > t; case AX_LYN: return s.ly < -t; case AX_LYP: return s.ly > t;
    case AX_RXN: return s.rx < -t; case AX_RXP: return s.rx > t; case AX_RYN: return s.ry < -t; case AX_RYP: return s.ry > t;
    }
    return false;
}
int InputManager::firstActive(const PadState& s) { for (auto& p : kPads) if (padActive(s, p.code, 0.6)) return p.code; return -1; }

// ---------------------------------------------------------------- devices
bool InputManager::initSdl() {
    if (sdl_) return true;
    SDL_SetMainReady();
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    SDL_SetHint(SDL_HINT_JOYSTICK_THREAD, "1");             // own message pump: we are not on the GUI thread
    SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
    if (SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) != 0) return false;
    SDL_AddEventWatch([](void* p, SDL_Event* e) { if (e->type == SDL_CONTROLLERBUTTONDOWN && e->cbutton.button < 32) static_cast<InputManager*>(p)->hwLatch_ |= 1u << e->cbutton.button; return 0; }, this); // sees a press that is over before the next poll
    return sdl_ = true;
}
void InputManager::setDevice(bool c, const QString& n) {
    post([this, c, n] { if (c == connected_ && n == name_) return; connected_ = c; name_ = n; emit deviceChanged(); });
}
void InputManager::pollHardware() {
    if (!sdl_) return;
    SDL_GameControllerUpdate();
    // hotplug by diffing (does not consume SDL's event queue, which other modules may use)
    bool changed = false;
    for (size_t i = 0; i < devs_.size();) {
        if (!SDL_GameControllerGetAttached(devs_[i]->gc)) {
            std::lock_guard<std::mutex> g(m_);
            SDL_GameControllerClose(devs_[i]->gc); delete devs_[i]; devs_.erase(devs_.begin() + i); changed = true;
        } else i++;
    }
    const int n = SDL_NumJoysticks();
    if (n != (int)devs_.size()) for (int i = 0; i < n; i++) {
        if (!SDL_IsGameController(i)) continue;
        const SDL_JoystickID id = SDL_JoystickGetDeviceInstanceID(i);
        if (std::any_of(devs_.begin(), devs_.end(), [&](PadDevice* d) { return d->id == id; })) continue;
        if (SDL_GameController* gc = SDL_GameControllerOpen(i)) {
            std::lock_guard<std::mutex> g(m_);
            devs_.push_back(new PadDevice{ gc, SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(gc)) }); changed = true;
        }
    }
    if (changed) {
        const char* nm = devs_.empty() ? nullptr : SDL_GameControllerName(devs_.back()->gc);
        setDevice(!devs_.empty(), QString::fromUtf8(nm ? nm : (devs_.empty() ? "" : "Controller")));
    }
    PadState s;                                              // all pads act as player 1
    auto big = [](float a, float b) { return std::fabs(b) > std::fabs(a) ? b : a; };
    for (auto* d : devs_) {
        auto ax = [&](SDL_GameControllerAxis a) { return std::max(-1.f, SDL_GameControllerGetAxis(d->gc, a) / 32767.f); };
        for (int b = 0; b < SDL_CONTROLLER_BUTTON_MAX; b++) if (SDL_GameControllerGetButton(d->gc, (SDL_GameControllerButton)b)) s.buttons |= 1u << b;
        s.lx = big(s.lx, ax(SDL_CONTROLLER_AXIS_LEFTX)); s.ly = big(s.ly, ax(SDL_CONTROLLER_AXIS_LEFTY));
        s.rx = big(s.rx, ax(SDL_CONTROLLER_AXIS_RIGHTX)); s.ry = big(s.ry, ax(SDL_CONTROLLER_AXIS_RIGHTY));
        s.lt = std::max(s.lt, ax(SDL_CONTROLLER_AXIS_TRIGGERLEFT)); s.rt = std::max(s.rt, ax(SDL_CONTROLLER_AXIS_TRIGGERRIGHT));
    }
    std::lock_guard<std::mutex> g(m_); hw_ = s; hwLatch_ |= s.buttons;
}
bool InputManager::start() {
    if (run_) return true;
    run_ = true;
    // Devices have their own thread: opening them can take seconds, and keyboard, mouse and menu input must not wait for it.
    dev_ = std::thread([this] {
        SDL_SetThreadPriority(SDL_THREAD_PRIORITY_HIGH); if (initSdl()) while (run_) { pollHardware(); std::this_thread::sleep_for(std::chrono::milliseconds(4)); }
        closeDevices();
    });
    th_ = std::thread([this] {
        SDL_SetThreadPriority(SDL_THREAD_PRIORITY_HIGH); // a busy PC must not delay a press
        auto last = std::chrono::steady_clock::now();
        while (run_) {
            auto now = std::chrono::steady_clock::now();
            step(std::min(0.05, std::chrono::duration<double>(now - last).count())); last = now;
            std::this_thread::sleep_for(std::chrono::milliseconds(4));
        }
    });
    return true;
}
void InputManager::stop() { run_ = false; if (th_.joinable()) th_.join(); if (dev_.joinable()) dev_.join(); closeDevices(); }
void InputManager::closeDevices() {
    std::lock_guard<std::mutex> g(m_);
    for (auto* d : devs_) { SDL_GameControllerClose(d->gc); delete d; }
    devs_.clear();
    if (sdl_) { SDL_QuitSubSystem(SDL_INIT_GAMECONTROLLER); sdl_ = false; }
}
void InputManager::rumble(double lo, double hi, int ms) {
    std::lock_guard<std::mutex> g(m_);
    if (!s_.in_rumble) return;
    for (auto* d : devs_) SDL_GameControllerRumble(d->gc, (Uint16)(clampd(lo, 0, 1) * 65535), (Uint16)(clampd(hi, 0, 1) * 65535), (Uint32)std::max(0, ms));
}
void InputManager::injectPad(const PadState& s) { { std::lock_guard<std::mutex> g(m_); inj_ = s; injected_ = true; injLatch_ |= s.buttons; } setDevice(true, QStringLiteral("Virtual controller")); }
void InputManager::clearInjectedPad() { { std::lock_guard<std::mutex> g(m_); injected_ = false; inj_ = {}; } setDevice(false, {}); }

// ---------------------------------------------------------------- mixer
void InputManager::step(double dt) {
    std::vector<std::function<void()>> out;                  // signals, sent after unlocking
    bool styChanged = false, stickChanged = false;
    {
        std::lock_guard<std::mutex> g(m_);
        pad_ = injected_ ? inj_ : hw_; { const uint32_t hw = hwLatch_.exchange(0); pad_.buttons |= injected_ ? injLatch_ : hw; injLatch_ = 0; }
        const PadState p = pad_;
        stickChanged = p.lx != sentPad_.lx || p.ly != sentPad_.ly || p.rx != sentPad_.rx || p.ry != sentPad_.ry; if (stickChanged) sentPad_ = p;
        const double dz = clampd(s_.in_deadzone, 0.02, 0.8);
        if (capturing_) {
            if (capDevice_ == "pad") {
                const int c = firstActive(p);
                if (c < 0) capArmed_ = true;                 // what was held when capture began does not count
                else if (capArmed_) {
                    const int i = find(capAction_.toStdString()); const QString act = capAction_;
                    const QString other = i >= 0 ? applyBinding(i, true, c) : QString();
                    capturing_ = false; suppressed_.insert(c);
                    out.push_back([this, act, other, c] { finishCapture(true, act, other, padId(c)); });
                }
            }
            padKeys_ = 0; std::fill(actPrev_.begin(), actPrev_.end(), 0); prevPad_ = p;
        } else {
            for (auto it = suppressed_.begin(); it != suppressed_.end();) it = padActive(p, *it, dz) ? std::next(it) : suppressed_.erase(it);
            auto on = [&](int code) { return code >= 0 && !pct(suppressed_, code) && padActive(p, code, dz); };
            auto edge = [&](int code) { return on(code) && !padActive(prevPad_, code, dz); };
            const bool lsTouch = gameLsTouch_ >= 0 ? gameLsTouch_ != 0 : s_.in_leftstick_touch;
            if (menuOpen_) {
                padKeys_ = 0; std::fill(actPrev_.begin(), actPrev_.end(), 0); lsOn_ = false; sDown_ = false; navT_ -= dt;
                int d = 0;                                   // 1 up 2 down 3 left 4 right
                if (on(SDL_CONTROLLER_BUTTON_DPAD_UP)) d = 1; else if (on(SDL_CONTROLLER_BUTTON_DPAD_DOWN)) d = 2;
                else if (on(SDL_CONTROLLER_BUTTON_DPAD_LEFT)) d = 3; else if (on(SDL_CONTROLLER_BUTTON_DPAD_RIGHT)) d = 4;
                else if (!pct(suppressed_, AX_LXN) && std::max(std::fabs(p.lx), std::fabs(p.ly)) > (navDir_ ? 0.45f : 0.6f))
                    d = std::fabs(p.lx) > std::fabs(p.ly) ? (p.lx < 0 ? 3 : 4) : (p.ly < 0 ? 1 : 2);
                if (d != navDir_) { navDir_ = d; navT_ = 0.38; }
                else if (d && navT_ <= 0) navT_ = 0.085;
                else d = 0;
                if (d) { static const char* n[] = {"", "up", "down", "left", "right"}; const QString s = n[d]; out.push_back([this, s] { emit navigate(s); }); }
                if (edge(SDL_CONTROLLER_BUTTON_A)) out.push_back([this] { emit accept(); });
                if (edge(SDL_CONTROLLER_BUTTON_B)) out.push_back([this] { emit back(); });
                if (edge(SDL_CONTROLLER_BUTTON_LEFTSHOULDER)) out.push_back([this] { emit tab(-1); });
                if (edge(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER)) out.push_back([this] { emit tab(1); });
                if (edge(SDL_CONTROLLER_BUTTON_START) || edge(SDL_CONTROLLER_BUTTON_GUIDE) || edge(effPad(A_MENU))) out.push_back([this] { emit menu(); });
            } else {
                navDir_ = 0;
                uint32_t k = 0;
                for (int i = 0; i < kDsCount; i++) if (on(effPad(i))) k |= 1u << i;
                // left stick
                const double lm = std::min(1.0, std::hypot((double)p.lx, (double)p.ly));
                if (!lsTouch) {
                    lsOn_ = false;
                    if (lm > dz) {                           // 8-way with equal 45 degree sectors
                        const double ax = std::fabs(p.lx) / lm, ay = std::fabs(p.ly) / lm;
                        if (ax > 0.3827) k |= p.lx > 0 ? 1u << 4 : 1u << 5;
                        if (ay > 0.3827) k |= p.ly > 0 ? 1u << 7 : 1u << 6;
                    }
                } else {
                    lsCool_ = std::max(0.0, lsCool_ - dt);
                    if (lsOn_ ? lm < dz * 0.8 : lm < dz) {
                        if (lsOn_) { lsOn_ = false; lsCool_ = 0.034; }   // pen up for two frames, the next push starts at the centre again
                    } else if (lsOn_ || lsCool_ <= 0) {
                        const double mag = clampd((lm - dz) / (0.95 - dz), 0, 1), ux = p.lx / lm, uy = p.ly / lm;
                        const double r = 22 + (radius_ - 22) * mag;
                        double gx = cx_ + ux * r, gy = cy_ + uy * r;
                        const double k2 = std::min({ 1.0, ux > 0 ? (249 - cx_) / std::max(1e-6, gx - cx_) : ux < 0 ? (cx_ - 6) / std::max(1e-6, cx_ - gx) : 1.0,
                                                     uy > 0 ? (185 - cy_) / std::max(1e-6, gy - cy_) : uy < 0 ? (cy_ - 6) / std::max(1e-6, cy_ - gy) : 1.0 });
                        gx = cx_ + (gx - cx_) * k2; gy = cy_ + (gy - cy_) * k2;      // keep the direction when the edge is reached
                        if (!lsOn_) { lsOn_ = true; lsAge_ = 0; lsX_ = cx_ + ux * 22; lsY_ = cy_ + uy * 22; }
                        lsAge_ += dt;
                        const double f = 1 - std::exp(-dt / 0.03); lsX_ += (gx - lsX_) * f; lsY_ += (gy - lsY_) * f;
                    }
                }
                // View+Menu together (without L/R, so the usual reset combination still reaches the game) opens the menu
                const uint32_t ss = (1u << SDL_CONTROLLER_BUTTON_BACK) | (1u << SDL_CONTROLLER_BUTTON_START), sh = (1u << SDL_CONTROLLER_BUTTON_LEFTSHOULDER) | (1u << SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);
                if ((p.buttons & ss) == ss && (prevPad_.buttons & ss) != ss && !(p.buttons & sh)) {
                    suppressed_.insert(SDL_CONTROLLER_BUTTON_BACK); suppressed_.insert(SDL_CONTROLLER_BUTTON_START); k &= ~0xCu;
                    out.push_back([this] { emit menu(); });
                }
                latch_ |= k & ~padKeys_; padKeys_ = k;
                // hotkeys
                for (int i = A_STYLUS + 1; i < kActCount; i++) {
                    const uint8_t a = on(effPad(i));
                    if (a == actPrev_[i]) continue;
                    actPrev_[i] = a;
                    if (i == A_BLOW) { padBlow_ = a; continue; }
                    if (i == A_MENU) { if (a) out.push_back([this] { emit menu(); }); continue; }
                    if (!a && i != A_FF && i != A_COMPARE) continue;
                    const bool slot = i >= A_SLOT1; const QString id = slot ? QStringLiteral("quickslot") : QString::fromStdString(b_[i].id);
                    const int n = slot ? i - A_SLOT1 + 1 : 0;
                    out.push_back([this, id, a, n] { emit hotkey(id, a, n, false); });
                }
                // right stick -> stylus cursor
                const double rm = std::min(1.0, std::hypot((double)p.rx, (double)p.ry));
                const bool press = on(effPad(A_STYLUS)) || kbStylus_;
                const double ox = sx_, oy = sy_; const bool od = sDown_, ov = sVisible_;
                if (s_.in_rightstick_stylus && rm > dz) {
                    sHeld_ += dt; sIdle_ = 0;
                    const double mag = clampd((rm - dz) / (0.98 - dz), 0, 1), acc = 0.45 + 0.55 * std::min(1.0, sHeld_ / 0.25) + 0.6 * clampd((sHeld_ - 0.6) / 0.6, 0, 1);
                    const double v = 210 * clampd(s_.in_stylus_speed, 0.1, 5) * std::pow(mag, 1.7) * acc * dt;
                    sx_ = clampd(sx_ + p.rx / rm * v, 0, 255); sy_ = clampd(sy_ + p.ry / rm * v, 0, 191);
                } else { sHeld_ = 0; sIdle_ += dt; }
                if (press) sIdle_ = 0;
                sDown_ = press; sVisible_ = sIdle_ < 2.5;
                styChanged = ox != sx_ || oy != sy_ || od != sDown_ || ov != sVisible_;
            }
            prevPad_ = p;
        }
        // one touch panel: pick the source; changing source lifts the pen for a frame so the game sees a new touch
        const int want = menuOpen_ || capturing_ ? SRC_NONE : ptrDown_ ? SRC_PTR : sDown_ ? SRC_STYLUS : lsOn_ ? SRC_LSTICK : SRC_NONE;
        gap_ = std::max(0.0, gap_ - dt);
        if (want != src_) { if (src_ && want) gap_ = 0.02; src_ = want; }
        touching_ = want != SRC_NONE && gap_ <= 0;
        if (want == SRC_PTR) { tx_ = ptrX_; ty_ = ptrY_; } else if (want == SRC_STYLUS) { tx_ = sx_; ty_ = sy_; } else if (want == SRC_LSTICK) { tx_ = lsX_; ty_ = lsY_; }
    }
    if (stickChanged) out.push_back([this] { emit sticksChanged(); });
    if (styChanged) out.push_back([this] { emit stylusChanged(); });
    if (!out.empty()) post([v = std::move(out)] { for (auto& f : v) f(); });
}
InputFrame InputManager::compose(bool consume) {
    InputFrame f; uint32_t k = 0;
    if (!menuOpen_) {
        k = padKeys_ | uiKeys_ | latch_ | held_;
        for (int i = 0; i < kDsCount; i++) if (pct(keysDown_, i)) k |= 1u << i;
        // a real D-pad cannot press opposite directions
        if ((k & 0x30) == 0x30) k &= ~0x30u;
        if ((k & 0xC0) == 0xC0) k &= ~0xC0u;
        bool t = touching_; double x = tx_, y = ty_;
        if (ptrDown_ || ptrLatch_ > 0) { t = true; x = ptrX_; y = ptrY_; }      // the pointer never waits for the polling thread
        if (consume && ptrLatch_ > 0) ptrLatch_--;
        f.touching = t; if (t) { f.x = (uint8_t)clampd(std::lround(x), 0, 255); f.y = (uint8_t)clampd(std::lround(y), 0, 191); }
    } else if (ptrDown_ || ptrLatch_ > 0) {       // settings beside the game: the uncovered part of the touch screen still works
        f.touching = true; f.x = (uint8_t)clampd(std::lround(ptrX_), 0, 255); f.y = (uint8_t)clampd(std::lround(ptrY_), 0, 191);
        if (consume && ptrLatch_ > 0) ptrLatch_--;
    }
    if (consume) { if (k & ~given_ & 1u) downs_++; given_ = k; held_ = latch_; latch_ = 0; } // a tap lasts two frames: many games read the buttons every other frame
    f.keys = 0xFFF & ~k;
    return f;
}
InputFrame InputManager::current() { std::lock_guard<std::mutex> g(m_); return compose(true); }
bool InputManager::blowing() const { std::lock_guard<std::mutex> g(m_); return !menuOpen_ && (kbBlow_ || padBlow_ || uiBlow_); }
InputFrame InputManager::peek() const { std::lock_guard<std::mutex> g(m_); return const_cast<InputManager*>(this)->compose(false); }

void InputManager::setPointer(double x, double y, bool down) {
    std::lock_guard<std::mutex> g(m_);
    if (down) { ptrX_ = clampd(x, 0, 255); ptrY_ = clampd(y, 0, 191); if (!ptrDown_) ptrLatch_ = 3; }   // a quick click lasts 3 frames
    ptrDown_ = down;
}
void InputManager::press(const QString& action, bool down) {
    const int i = find(action.toLower().toStdString()); if (i < 0) return;
    if (i < kDsCount) { std::lock_guard<std::mutex> g(m_); if (down) { uiKeys_ |= 1u << i; latch_ |= 1u << i; } else uiKeys_ &= ~(1u << i); return; }
    if (i == A_STYLUS) { std::lock_guard<std::mutex> g(m_); kbStylus_ = down; return; }
    if (i == A_BLOW) { std::lock_guard<std::mutex> g(m_); uiBlow_ = down; return; }
    if (i == A_MENU) { if (down) emit menu(); return; }
    if (down || i == A_FF || i == A_COMPARE) emit hotkey(i >= A_SLOT1 ? QStringLiteral("quickslot") : action.toLower(), down, i >= A_SLOT1 ? i - A_SLOT1 + 1 : 0, false);
}
QVariantMap InputManager::handleKey(int key, bool down, int mods, bool autoRepeat) {
    QVariantMap r{ {"consumed", false}, {"action", QString()}, {"down", down}, {"slot", 0}, {"save", false} };
    if (key == Qt::Key_Enter) key = Qt::Key_Return;
    if (key == Qt::Key_Backtab) key = Qt::Key_Tab;
    std::unique_lock<std::mutex> g(m_);
    if (capturing_ && capDevice_ == "key") {
        r["consumed"] = true;
        if (!down || autoRepeat) return r;
        if (key == Qt::Key_Escape && capAction_ != "menu") { g.unlock(); cancelCapture(); return r; }
        if (key == Qt::Key_Shift || key == Qt::Key_Control || key == Qt::Key_Alt || key == Qt::Key_Meta || key == Qt::Key_unknown || key == 0) return r;
        const QString act = capAction_; const int i = find(act.toStdString());
        const QString other = i >= 0 ? applyBinding(i, false, key) : QString();
        capturing_ = false; g.unlock();
        finishCapture(true, act, other, keyId(key));
        return r;
    }
    int hit = -1;
    for (int i = 0; i < kActCount; i++) if (effKey(i) == key) { hit = i; break; }
    if (hit < 0) return r;
    if (hit == A_BLOW) {
        if (!down) { kbBlow_ = false; r["consumed"] = !menuOpen_; return r; }
        if (menuOpen_ || (mods & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier))) return r;
        kbBlow_ = true; r["consumed"] = true; return r;
    }
    if (hit < kDsCount || hit == A_STYLUS) {
        // releases are always honoured; presses only while the game has the input and no command modifier is held
        if (!down) { if (hit == A_STYLUS) kbStylus_ = false; else keysDown_.erase(hit); r["consumed"] = !menuOpen_; return r; }
        if (menuOpen_ || (mods & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier))) return r;
        if (!autoRepeat) { if (hit == A_STYLUS) kbStylus_ = true; else { keysDown_.insert(hit); latch_ |= 1u << hit; } }
        r["consumed"] = true; return r;
    }
    if (menuOpen_ && hit != A_MENU && hit != A_FULLSCREEN && hit != A_OVERLAY && hit != A_SCREENSHOT && hit != A_COMPARE && !(hit == A_FF && !down)) return r;
    if (down && (mods & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier))) return r;
    r["consumed"] = true;
    if (autoRepeat && b_[hit].id != "framestep") return r;
    r["action"] = hit >= A_SLOT1 ? QStringLiteral("quickslot") : QString::fromStdString(b_[hit].id);
    if (hit >= A_SLOT1) { r["slot"] = hit - A_SLOT1 + 1; r["save"] = bool(mods & Qt::ShiftModifier); }
    return r;
}
void InputManager::releaseAll() {
    std::lock_guard<std::mutex> g(m_);
    keysDown_.clear(); kbBlow_ = padBlow_ = uiBlow_ = false; uiKeys_ = 0; kbStylus_ = false; ptrDown_ = false; ptrLatch_ = 0; latch_ = held_ = 0;
}
void InputManager::setMenuOpen(bool v) {
    {
        std::lock_guard<std::mutex> g(m_);
        if (menuOpen_ == v) return;
        menuOpen_ = v; kbBlow_ = padBlow_ = uiBlow_ = false; navDir_ = 0; latch_ = held_ = 0; padKeys_ = 0; ptrDown_ = false; ptrLatch_ = 0; uiKeys_ = 0; keysDown_.clear(); kbStylus_ = false; lsOn_ = false; sDown_ = false; touching_ = false; src_ = 0;
        const PadState& p = injected_ ? inj_ : hw_;          // buttons held across the switch must be released before they count
        for (auto& c : kPads) if (c.code < AX_LXN && padActive(p, c.code, 0.5)) suppressed_.insert(c.code);
        std::fill(actPrev_.begin(), actPrev_.end(), 0);
    }
    emit menuOpenChanged(); emit stylusChanged();
}
void InputManager::setSettings(const Settings& s) { std::lock_guard<std::mutex> g(m_); s_ = s; }
double InputManager::leftX() const { std::lock_guard<std::mutex> g(m_); return pad_.lx; }
double InputManager::leftY() const { std::lock_guard<std::mutex> g(m_); return pad_.ly; }
double InputManager::rightX() const { std::lock_guard<std::mutex> g(m_); return pad_.rx; }
double InputManager::rightY() const { std::lock_guard<std::mutex> g(m_); return pad_.ry; }
double InputManager::stylusX() const { std::lock_guard<std::mutex> g(m_); return sx_; }
double InputManager::stylusY() const { std::lock_guard<std::mutex> g(m_); return sy_; }
bool InputManager::stylusVisible() const { std::lock_guard<std::mutex> g(m_); return sVisible_ && !menuOpen_; }
bool InputManager::stylusDown() const { std::lock_guard<std::mutex> g(m_); return sDown_; }

// ---------------------------------------------------------------- bindings
QVariantList InputManager::bindings() const {
    std::lock_guard<std::mutex> g(m_); QVariantList l;
    for (int i = 0; i < kActCount; i++) {
        QStringList c;
        for (int j = 0; j < kActCount; j++) if (j != i && ((effKey(i) && effKey(i) == effKey(j)) || (effPad(i) >= 0 && effPad(i) == effPad(j)))) c << b_[j].label;
        l << QVariantMap{ {"action", QString::fromStdString(b_[i].id)}, {"label", b_[i].label}, {"group", b_[i].group}, {"key", keyLabel(effKey(i))}, {"pad", padLabel(effPad(i))},
                          {"conflict", c.join(", ")}, {"game", gameB_.count(i) > 0} };
    }
    return l;
}
QString InputManager::applyBinding(int i, bool pad, int code) {
    QString other;                                           // the action that had this input receives the previous one
    int Binding::*f = pad ? &Binding::pad : &Binding::key;
    const int none = pad ? -1 : 0, old = b_[i].*f;
    if (code != none) for (int j = 0; j < kActCount; j++) if (j != i && b_[j].*f == code) { b_[j].*f = old; other = QString::fromStdString(b_[j].id); }
    b_[i].*f = code;
    if (auto it = gameB_.find(i); it != gameB_.end()) (pad ? it->second.second : it->second.first) = -2;  // an explicit user change wins over the profile
    return other;
}
void InputManager::finishCapture(bool changed, const QString& action, const QString& other, const QString& code) {
    if (changed) { save(); emit bindingsChanged(); }
    emit capturingChanged();
    if (!other.isEmpty()) emit bindingSwapped(action, other, code);
}
void InputManager::beginCapture(const QString& action, const QString& device) {
    { std::lock_guard<std::mutex> g(m_); if (find(action.toStdString()) < 0) return;
      capturing_ = true; capArmed_ = false; capAction_ = action; capDevice_ = device.startsWith("key") ? QStringLiteral("key") : QStringLiteral("pad"); }
    emit capturingChanged();
}
void InputManager::cancelCapture() { { std::lock_guard<std::mutex> g(m_); if (!capturing_) return; capturing_ = false; } emit capturingChanged(); }
QString InputManager::setBinding(const QString& action, const QString& device, const QString& code) {
    QString other;
    { std::lock_guard<std::mutex> g(m_); const int i = find(action.toStdString()); const bool pad = !device.startsWith("key");
      const int c = pad ? padFromId(code) : keyFromId(code);
      if (i < 0 || (!code.isEmpty() && (pad ? c < 0 : c == 0))) return {};
      other = applyBinding(i, pad, c); }
    save(); emit bindingsChanged(); if (!other.isEmpty()) emit bindingSwapped(action, other, code);
    return other;
}
void InputManager::clearBinding(const QString& action, const QString& device) { setBinding(action, device, {}); }
void InputManager::resetBindings() { { std::lock_guard<std::mutex> g(m_); for (auto& b : b_) { b.key = b.defKey; b.pad = b.defPad; } } save(); emit bindingsChanged(); }
void InputManager::setGameMap(const QVariantMap& m) {
    {
        std::lock_guard<std::mutex> g(m_);
        gameB_.clear(); gameLsTouch_ = -1; cx_ = 128; cy_ = 96; radius_ = 80;
        const QVariantMap bs = m.value("bindings").toMap();
        for (auto it = bs.begin(); it != bs.end(); ++it) {
            const int i = find(it.key().toStdString()); if (i < 0) continue;
            const QVariantMap v = it.value().toMap(); std::pair<int,int> e{ -2, -2 };
            if (v.contains("key")) e.first = keyFromId(v["key"].toString());
            if (v.contains("pad")) e.second = padFromId(v["pad"].toString());
            gameB_[i] = e;
        }
        if (m.contains("leftstick_touch")) gameLsTouch_ = m["leftstick_touch"].toBool() ? 1 : -1;   // a profile can switch it on; "false" leaves the choice to the user
        const QVariantList c = m.value("touch_center").toList();
        if (c.size() == 2) { cx_ = clampd(c[0].toDouble(), 30, 225); cy_ = clampd(c[1].toDouble(), 30, 161); }
        if (m.contains("touch_radius")) radius_ = clampd(m["touch_radius"].toDouble(), 24, 128);
    }
    emit bindingsChanged();
}
void InputManager::setDataDir(const QString& dir) { QDir().mkpath(dir); file_ = dir + "/controls.json"; load(); emit bindingsChanged(); }
void InputManager::load() {
    QFile f(file_); if (!f.open(QIODevice::ReadOnly)) return;
    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object(), k = o["key"].toObject(), p = o["pad"].toObject();
    std::lock_guard<std::mutex> g(m_);
    for (auto& b : b_) {
        const QString id = QString::fromStdString(b.id);
        if (k.contains(id)) { const QString s = k[id].toString(); const int c = keyFromId(s); if (c || s.isEmpty()) b.key = c; }
        if (p.contains(id)) { const QString s = p[id].toString(); const int c = padFromId(s); if (c >= 0 || s.isEmpty()) b.pad = c; }
    }
}
void InputManager::save() {
    if (file_.isEmpty()) return;
    QJsonObject k, p;
    { std::lock_guard<std::mutex> g(m_); for (auto& b : b_) { const QString id = QString::fromStdString(b.id); k[id] = keyId(b.key); p[id] = padId(b.pad); } }
    QSaveFile f(file_); if (!f.open(QIODevice::WriteOnly)) return;
    f.write(QJsonDocument(QJsonObject{ {"version", 1}, {"key", k}, {"pad", p} }).toJson()); f.commit();
}
}
