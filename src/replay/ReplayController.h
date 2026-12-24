// QML `Replay`: clip library, recorder, replay editor, camera keys and video export. OWNER: replay.
#pragma once
#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <QAbstractListModel>
#include <QDateTime>
#include <QTimer>
#include <QUrl>
#include <QVariant>
#include "ReplayFile.h"
namespace duo {
class SessionController; class ProfileRuntime; class ReplayRecorder; class ReplayPlayer; class ReplayExporter; struct VerifyReport;

class ReplayCamera : public QObject {               // Replay.cam : live edit. Setting a property switches to freeCamera.
    Q_OBJECT
#define DUO_CAM(X) X(zoom) X(perspective) X(yaw) X(pitch) X(roll) X(panX) X(panY) X(dolly)
    Q_PROPERTY(double zoom READ zoom WRITE setZoom NOTIFY zoomChanged)
    Q_PROPERTY(double perspective READ perspective WRITE setPerspective NOTIFY perspectiveChanged)
    Q_PROPERTY(double yaw READ yaw WRITE setYaw NOTIFY yawChanged)
    Q_PROPERTY(double pitch READ pitch WRITE setPitch NOTIFY pitchChanged)
    Q_PROPERTY(double roll READ roll WRITE setRoll NOTIFY rollChanged)
    Q_PROPERTY(double panX READ panX WRITE setPanX NOTIFY panXChanged)
    Q_PROPERTY(double panY READ panY WRITE setPanY NOTIFY panYChanged)
    Q_PROPERTY(double dolly READ dolly WRITE setDolly NOTIFY dollyChanged)
public:
    using QObject::QObject;
    double zoom() const { return p.zoom; }   double perspective() const { return p.perspective; }
    double yaw() const { return p.yaw; }     double pitch() const { return p.pitch; }  double roll() const { return p.roll; }
    double panX() const { return p.panX; }   double panY() const { return p.panY; }    double dolly() const { return p.dolly; }
    void setZoom(double v); void setPerspective(double v); void setYaw(double v); void setPitch(double v); void setRoll(double v);
    void setPanX(double v); void setPanY(double v); void setDolly(double v);
    const CameraParams& params() const { return p; }
    void assign(const CameraParams& v);              // programmatic update: notifies, does not emit edited()
signals:
    void zoomChanged(); void perspectiveChanged(); void yawChanged(); void pitchChanged(); void rollChanged();
    void panXChanged(); void panYChanged(); void dollyChanged();
    void edited();
private:
    CameraParams p;
};

class ReplayController : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(bool recording READ recording NOTIFY recordingChanged)
    Q_PROPERTY(double recordSeconds READ recordSeconds NOTIFY recordSecondsChanged)
    Q_PROPERTY(bool active READ active NOTIFY activeChanged)
    Q_PROPERTY(bool ready READ ready NOTIFY readyChanged)                // the replay session finished loading
    Q_PROPERTY(QString name READ name NOTIFY activeChanged)              // open clip
    Q_PROPERTY(int openIndex READ openIndex NOTIFY activeChanged)
    Q_PROPERTY(bool playing READ playing NOTIFY playingChanged)
    Q_PROPERTY(bool seeking READ seeking NOTIFY seekingChanged)
    Q_PROPERTY(int frame READ frame WRITE seek NOTIFY frameChanged)      // 0 .. frameCount-1
    Q_PROPERTY(int frameCount READ frameCount NOTIFY activeChanged)
    Q_PROPERTY(double position READ position NOTIFY frameChanged)        // seconds
    Q_PROPERTY(double duration READ duration NOTIFY activeChanged)       // seconds
    Q_PROPERTY(QObject* cam READ cam CONSTANT)
    Q_PROPERTY(bool freeCamera READ freeCamera WRITE setFreeCamera NOTIFY freeCameraChanged) // true: view uses cam, false: view follows the keys
    Q_PROPERTY(QVariantList keys READ keys NOTIFY keysChanged)           // [{frame,time,zoom,...}]
    Q_PROPERTY(int keyCount READ keyCount NOTIFY keysChanged)
    Q_PROPERTY(bool exporting READ exporting NOTIFY exportingChanged)
    Q_PROPERTY(double exportProgress READ exportProgress NOTIFY exportProgressChanged)
    Q_PROPERTY(QString exportStage READ exportStage NOTIFY exportStageChanged)
    Q_PROPERTY(QString exportResult READ exportResult NOTIFY exportResultChanged)  // "" while running
    Q_PROPERTY(bool exportOk READ exportOk NOTIFY exportResultChanged)
    Q_PROPERTY(QString exportPath READ exportPath NOTIFY exportResultChanged)
    Q_PROPERTY(bool verifying READ verifying NOTIFY verifyChanged)
    Q_PROPERTY(QString verifyResult READ verifyResult NOTIFY verifyChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
public:
    enum Roles { NameRole = Qt::UserRole + 1, DurationRole, FramesRole, ThumbRole, PathRole, GameCodeRole, GameTitleRole, DateRole, KeyCountRole, ValidRole };
    // session may be null (tests). dataDir: clips are kept in <dataDir>/clips
    ReplayController(SessionController* session, const QString& dataDir, QObject* parent = nullptr);
    ~ReplayController() override;
    QString romPath() const { return m_romPath; }    // the game file of the open clip
    // Lead wires these once at startup (all optional)
    std::function<Settings()> settingsProvider;
    std::function<std::shared_ptr<const ProfileRuntime>()> profileProvider;
    std::function<QString(const QString& gameCode, const QString& sha1)> romResolver;    // used when the original path is gone

    int rowCount(const QModelIndex& = {}) const override; QVariant data(const QModelIndex&, int role) const override; QHash<int,QByteArray> roleNames() const override;
    int count() const { return rowCount(); }
    bool recording() const; double recordSeconds() const;
    bool active() const { return m_player != nullptr; } bool ready() const; QString name() const { return m_clip ? m_clip->name : QString(); }
    int openIndex() const; bool playing() const; bool seeking() const; int frame() const; int frameCount() const; double position() const; double duration() const;
    QObject* cam() { return &m_cam; } bool freeCamera() const; void setFreeCamera(bool);
    QVariantList keys() const; int keyCount() const { return m_clip ? int(m_clip->camera.size()) : 0; }
    bool exporting() const; double exportProgress() const { return m_exportProgress; } QString exportStage() const { return m_exportStage; }
    QString exportResult() const { return m_exportResult; } bool exportOk() const { return m_exportOk; } QString exportPath() const { return m_exportPath; }
    bool verifying() const { return m_verifying; } QString verifyResult() const { return m_verifyResult; } QString error() const { return m_error; }

    // The view uses effectiveCamera() while active() is true, else identity. The renderer combines it with cam_zoom/cam_perspective of the settings.
    // Camera for the view at a (fractional) replay frame. Thread safe. Identity when no clip is open.
    CameraParams effectiveCamera(double frame) const;
    CameraParams effectiveCamera() const;            // at the frame being shown right now

    // recording
    Q_INVOKABLE bool startRecording();
    Q_INVOKABLE void stopRecording(const QString& name = {});     // saves the clip in the library, signal clipSaved(index)
    Q_INVOKABLE void discardRecording();
    // library
    Q_INVOKABLE void refresh();
    Q_INVOKABLE bool rename(int index, const QString& name);
    Q_INVOKABLE bool remove(int index);
    Q_INVOKABLE bool importClip(const QUrl& url);
    // editor
    Q_INVOKABLE bool open(int index);
    Q_INVOKABLE bool openPath(const QString& path);
    Q_INVOKABLE void close();
    Q_INVOKABLE void play(); Q_INVOKABLE void pause(); Q_INVOKABLE void togglePlay();
    Q_INVOKABLE void seek(int frame); Q_INVOKABLE void step(int n);
    Q_INVOKABLE int  addKey(); Q_INVOKABLE void removeKey(int i); Q_INVOKABLE void moveKey(int i, int frame); Q_INVOKABLE void goToKey(int i);
    Q_INVOKABLE void clearKeys(); Q_INVOKABLE void resetCamera();
    Q_INVOKABLE QString verify();                                 // starts a background check; result in verifyResult + verifyFinished(text)
    QString verifyBlocking();                                     // same check on the calling thread
    // export. url: file url or path ("" = Videos folder with the clip's name). options {width,height,fps,ui,picture:"remastered"|"standard"}
    Q_INVOKABLE bool exportVideo(const QUrl& url, const QVariantMap& options);
    Q_INVOKABLE void cancelExport();
    Q_INVOKABLE QUrl suggestedExportUrl() const;
    Q_INVOKABLE QString stateHash();                              // tests: hash of the emulated state at the shown frame (paused)
signals:
    void countChanged(); void recordingChanged(); void recordSecondsChanged(); void activeChanged(); void readyChanged(); void playingChanged();
    void seekingChanged(); void frameChanged(); void freeCameraChanged(); void keysChanged(); void exportingChanged(); void exportProgressChanged();
    void exportStageChanged(); void exportResultChanged(); void verifyChanged(); void errorChanged();
    void notice(const QString& text); void clipSaved(int index); void exportFinished(bool ok, const QString& text); void verifyFinished(const QString& text);
private:
    struct Item { QString path, name, gameCode, gameTitle, date, thumb, error; double duration = 0; int frames = 0, keys = 0; bool valid = true; };
    void poll(); void fail(const QString& text); void finishRecording(const QString& name, bool save); void saveMeta(); void publishCamera(); void followCamera();
    bool resolveRom(ReplayClip& clip, QString* path); Settings settings() const; bool readItem(const QString& path, Item& it); QUrl thumbUrl(const Item&) const;
       SessionController* m_session; QString m_dir;
    QList<Item> m_items;
    std::shared_ptr<ReplayRecorder> m_recorder;
    std::shared_ptr<ReplayPlayer> m_player, m_dying; std::unique_ptr<ReplayExporter> m_exporter;
    std::shared_ptr<ReplayClip> m_clip; QString m_clipPath, m_romPath; bool m_livePaused = false;
    ReplayCamera m_cam;
    mutable std::mutex m_camMutex; CameraParams m_camNow; std::vector<CameraKey> m_camKeys; bool m_free = false;
    QTimer m_poll, m_metaTimer;
    int m_lastFrame = -1, m_lastRecSec = -1; bool m_lastPlaying = false, m_lastSeeking = false, m_lastReady = false, m_verifying = false, m_exportOk = false, m_metaDirty = false;
    double m_exportProgress = 0; QString m_exportStage, m_exportResult, m_exportPath, m_verifyResult, m_error;
    std::thread m_verifyThread; std::shared_ptr<std::atomic<bool>> m_verifyCancel;
};
}
