// QML `Session`: owns the emulation thread, pacing, audio output and the packet pair used for presentation.
#pragma once
#include <QObject>
#include <QUrl>
#include <QVariantMap>
#include <atomic>
#include <functional>
#include <memory>
#include <vector>
#include "EmuSession.h"
namespace duo {
class SessionController : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString state READ state NOTIFY stateChanged)
    Q_PROPERTY(double loadProgress READ loadProgress NOTIFY loadChanged)
    Q_PROPERTY(QString loadStage READ loadStage NOTIFY loadChanged)
    Q_PROPERTY(QString error READ error NOTIFY stateChanged)
    Q_PROPERTY(QString title READ title NOTIFY titleChanged)
    Q_PROPERTY(QString subtitle READ subtitle NOTIFY titleChanged)
    Q_PROPERTY(QString gameCode READ gameCode NOTIFY titleChanged)
    Q_PROPERTY(QString icon READ icon NOTIFY titleChanged)
    Q_PROPERTY(double fps READ fps NOTIFY statsChanged)        // presented frames per second (reported by GameView)
    Q_PROPERTY(double emuFps READ emuFps NOTIFY statsChanged)  // emulated frames per second
    Q_PROPERTY(double speed READ speed NOTIFY statsChanged)    // 1.0 = full DS speed
    Q_PROPERTY(bool fastForward READ fastForward WRITE setFastForward NOTIFY fastForwardChanged)
public:
    explicit SessionController(const QString& dataDir, QObject* parent = nullptr);
    ~SessionController() override;
    QString state() const; double loadProgress() const; QString loadStage() const; QString error() const;
    QString title() const, subtitle() const, gameCode() const, icon() const;
    double fps() const, emuFps() const, speed() const; bool fastForward() const; void setFastForward(bool);

    Q_INVOKABLE bool launch(const QString& path);              // false: refused by romCheck (notice() says why); a running game goes on
    Q_INVOKABLE void stop();
    Q_INVOKABLE void togglePause();
    Q_INVOKABLE void setPaused(bool);
    Q_INVOKABLE void reset();
    Q_INVOKABLE void stepFrame();
    Q_INVOKABLE bool importSave(const QUrl& url);
    Q_INVOKABLE QVariantMap audioStats() const; // sound buffer counters and measured picture / sound delay in ms
    Q_INVOKABLE QString screenshot();       // native resolution PNG of both screens; returns its path

    // ---- C++ API, thread safe ----
    void setSettings(const Settings&);
    void setInput(const InputFrame&);       // atomic snapshot, sampled once per emulated frame (when no provider is set)
    // render thread. prev = previous distinct 3D scene (or cur). ahead: takes the scene the console shows one frame later; when it is set, the picture
    // moves from prev to ahead and only the 2D layers come from cur. That makes smoothing one game frame shorter.
    void latestPackets(PacketPtr& prev, PacketPtr& cur, double& phase, PacketPtr* ahead = nullptr);
    static inline std::atomic<bool> oldPacing{false};          // measuring only: scenes and times as they were before `ahead`
    void setPacketSource(std::function<bool(PacketPtr&, PacketPtr&, double&)> f); // nullptr restores live packets
    void setMeta(const QString& title, const QString& subtitle, const QString& icon); // from the library
    void setPatches(const std::vector<std::array<uint32_t, 2>>& codes);
    void invokeOnEmu(std::function<void(EmuSession&)> f);      // queued, runs between frames (also while paused)
    bool invokeOnEmuSync(std::function<void(EmuSession&)> f);  // waits; false if no game is running. Never call from the emu thread
    // Exactly once per emulated frame, on the emu thread; overrides setInput(). nullptr removes it. The callback must not call back into Session.
    void setInputProvider(std::function<InputFrame()> f);
    // Right AFTER each emulated frame, on the emu thread. Thread safe; nullptr clears (a call already in flight may still finish).
    void setOnFrame(std::function<void(EmuSession&, const InputFrame&, const PacketPtr&)> f);
    // Right BEFORE each frame, emu thread. Not synchronised: assign it only from the emu thread (invokeOnEmu) or while no game is running.
    std::function<void(uint64_t frame, const InputFrame&)> onFrame;
    // Set the next two before launch(). beforeBoot runs on the loading worker between ROM read and boot and owns 35..85 % of the bar.
    // Returning false does not stop the launch: the game then simply starts without the prepared data.
    std::function<bool(const QString& romPath, std::function<void(float, const char*)> progress)> beforeBoot;
    std::function<QString(const QString& rom)> romCheck;       // GUI thread, first thing in launch(): why this file cannot be played, empty when it can
    std::function<QString(const QString& rom)> savePathProvider; // GUI thread, inside launch()
    std::function<GbaCard(const QString& rom)> gbaCardProvider;   // GUI thread, inside launch(): the card for the GBA slot
    GbaCard gbaCard() const;                                   // the card in the slot of the loaded game
    std::function<void(int ms)> onRumble;                      // emu thread
    void pushAudio(const int16_t* stereo, int frames);         // replay playback; ignored while the live game is running
    struct AudioStats { long underruns = 0, droppedFrames = 0, playedFrames = 0; int minLevel = 0, maxLevel = 0; double ratio = 1; };
    AudioStats audioCounters() const;                           // since launch / the last state load
    void reportPresented();                                    // GameView: once per presented frame
    QString dataDir() const; QString romPath() const; QString statesDir() const; QString savePath() const;
    bool running() const;                                      // game loaded (running or paused)
    double sceneRate() const;                                  // distinct 3D scenes per second
signals:
    void stateChanged(); void loadChanged(); void titleChanged(); void statsChanged(); void fastForwardChanged();
    void launched(); void aboutToStop(); void stopped(); void notice(const QString& text);
private:
    struct Impl; std::unique_ptr<Impl> d;
};
}
