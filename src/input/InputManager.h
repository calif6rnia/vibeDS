// Controller + keyboard + pointer -> DS input, and controller menu navigation. QML name: `Pad`.
#pragma once
#include "../shared/Settings.h"
#include "../core/EmuSession.h"
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>
#include <atomic>
#include <functional>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>
namespace duo {
// Raw controller state. buttons: bit = SDL_GameControllerButton. Axes -1..1 (y down), triggers 0..1.
struct PadState { uint32_t buttons = 0; float lx = 0, ly = 0, rx = 0, ry = 0, lt = 0, rt = 0; };
struct PadDevice;

class InputManager : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool connected READ connected NOTIFY deviceChanged)
    Q_PROPERTY(QString name READ name NOTIFY deviceChanged)
    Q_PROPERTY(QVariantList bindings READ bindings NOTIFY bindingsChanged)      // {action,label,group,key,pad,conflict}
    Q_PROPERTY(bool capturing READ capturing NOTIFY capturingChanged)
    Q_PROPERTY(QString captureAction READ captureAction NOTIFY capturingChanged)
    Q_PROPERTY(QString captureDevice READ captureDevice NOTIFY capturingChanged)
    Q_PROPERTY(double stylusX READ stylusX NOTIFY stylusChanged)                // DS touch pixels 0..255
    Q_PROPERTY(double stylusY READ stylusY NOTIFY stylusChanged)                // 0..191
    Q_PROPERTY(bool stylusVisible READ stylusVisible NOTIFY stylusChanged)
    Q_PROPERTY(bool stylusDown READ stylusDown NOTIFY stylusChanged)
    Q_PROPERTY(double leftX READ leftX NOTIFY sticksChanged) Q_PROPERTY(double leftY READ leftY NOTIFY sticksChanged)      // raw sticks -1..1 for the replay camera
    Q_PROPERTY(double rightX READ rightX NOTIFY sticksChanged) Q_PROPERTY(double rightY READ rightY NOTIFY sticksChanged)
    Q_PROPERTY(bool menuOpen READ menuOpen WRITE setMenuOpen NOTIFY menuOpenChanged)
public:
    explicit InputManager(QObject* parent = nullptr);
    ~InputManager() override;
    void setDataDir(const QString& dir);        // loads <dir>/controls.json; changes are saved there
    bool start();                               // opens SDL controllers and starts the 250 Hz polling thread
    void stop();
    // --- emulation side (any thread) ---
    InputFrame current();                       // call once per emulated frame; short taps between calls are latched
    InputFrame peek() const;                    // no latch consumption
    // --- UI side ---
    Q_INVOKABLE void setPointer(double xDs, double yDs, bool down);             // mouse/finger on the touch screen
    Q_INVOKABLE void press(const QString& action, bool down);                   // on-screen buttons
    // Returns {consumed, action, down, slot, save}. DS buttons are applied internally (action empty); for hotkeys the caller
    // performs `action` when down==true. Controller hotkeys arrive through the hotkey() signal with the same fields.
    Q_INVOKABLE QVariantMap handleKey(int qtKey, bool down, int modifiers, bool autoRepeat = false);
    Q_INVOKABLE void releaseAll();              // focus lost
    Q_INVOKABLE void beginCapture(const QString& action, const QString& device); // device: "key" | "pad"
    Q_INVOKABLE void cancelCapture();
    Q_INVOKABLE void clearBinding(const QString& action, const QString& device);
    Q_INVOKABLE QString setBinding(const QString& action, const QString& device, const QString& code); // returns action that was swapped
    Q_INVOKABLE void resetBindings();
    Q_INVOKABLE void rumble(double low, double high, int ms);
    // Per-game map from the profile: {bindings:{action:{key,pad}}, leftstick_touch:bool, touch_center:[x,y], touch_radius:px}. Empty clears.
    void setGameMap(const QVariantMap& map);
    // --- tests / automation: replaces hardware, runs through the same pipeline ---
    void injectPad(const PadState& s);
    uint32_t pressesOfA() const { return downs_; }           // how often the game was told that A went down
    void clearInjectedPad();
    void pollHardware();                        // done by the thread
    void step(double dtSeconds);                // done by the thread
    bool initSdl();

    bool blowing() const;                       // the blow key or button is held (any thread)
    bool connected() const { return connected_; } QString name() const { return name_; }
    QVariantList bindings() const; bool capturing() const { return capturing_; }
    QString captureAction() const { return capAction_; } QString captureDevice() const { return capDevice_; }
    double leftX() const; double leftY() const; double rightX() const; double rightY() const;
    double stylusX() const; double stylusY() const; bool stylusVisible() const; bool stylusDown() const;
    bool menuOpen() const { return menuOpen_; } void setMenuOpen(bool);
public slots:
    void setSettings(const duo::Settings& s);
signals:
    void navigate(QString dir); void accept(); void back(); void menu(); void tab(int delta);
    // fastforward (down=true/false: hold), pause, framestep, quickslot (slot, save), swap, expand, record, screenshot, fullscreen
    void hotkey(QString action, bool down, int slot, bool save);
    void deviceChanged(); void bindingsChanged(); void capturingChanged(); void stylusChanged(); void sticksChanged(); void menuOpenChanged();
    void bindingSwapped(QString action, QString otherAction, QString code);
private:
    struct Binding { std::string id; QString label, group; int key = 0, pad = -1, defKey = 0, defPad = -1; };
    template <class F> void post(F&& f);
    int  find(const std::string& id) const;
    int  effKey(int i) const; int effPad(int i) const;
    static bool padActive(const PadState& s, int code, double dz);
    static int  firstActive(const PadState& s);
    QString applyBinding(int i, bool pad, int code);          // mutex held
    void finishCapture(bool changed, const QString& action, const QString& other, const QString& code);
    void load(); void save();
    InputFrame compose(bool consume);
    void closeDevices();
    void setDevice(bool c, const QString& n);
    mutable std::mutex m_;
    std::vector<Binding> b_;
    std::map<int, std::pair<int,int>> gameB_;                 // index -> key,pad (-2 = not overridden)
    Settings s_;
    QString file_;
    // device
    std::vector<PadDevice*> devs_; bool sdl_ = false; std::atomic<bool> run_{false}; std::thread th_, dev_;
    bool connected_ = false; QString name_;
    PadState hw_, inj_, pad_, prevPad_, sentPad_; bool injected_ = false;
    // state
    std::set<int> keysDown_; uint32_t uiKeys_ = 0, padKeys_ = 0, latch_ = 0, held_ = 0; /* held_: second frame of a short tap */ uint32_t injLatch_ = 0; std::atomic<uint32_t> hwLatch_{0}, downs_{0}; uint32_t given_ = 0; /* buttons that went down since the last step(), even if they are up again */ std::set<int> suppressed_;
    std::vector<uint8_t> actPrev_;
    bool kbBlow_ = false, padBlow_ = false, uiBlow_ = false;
    bool ptrDown_ = false, kbStylus_ = false; double ptrX_ = 0, ptrY_ = 0; int ptrLatch_ = 0;
    double sx_ = 128, sy_ = 96, sHeld_ = 0, sIdle_ = 1e9; bool sDown_ = false, sVisible_ = false;
    bool lsOn_ = false; double lsX_ = 128, lsY_ = 96, lsCool_ = 0, lsAge_ = 0;
    double cx_ = 128, cy_ = 96, radius_ = 80; int gameLsTouch_ = -1;
    int src_ = 0; double gap_ = 0; bool touching_ = false; double tx_ = 0, ty_ = 0;
    std::atomic<bool> menuOpen_{false};
    int navDir_ = 0; double navT_ = 0;
    bool capturing_ = false, capArmed_ = false; QString capAction_, capDevice_;
};
}
