#include "ReplayController.h"
#include "CameraTrack.h"
#include "ReplayExporter.h"
#include "ReplayPlayer.h"
#include "ReplayRecorder.h"
#include "core/SessionController.h"
#include <algorithm>
#include <cmath>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>
namespace duo {
static QString cleanName(QString s) { s = s.simplified().left(80); return s; }
static QString fileName(QString s) { s = cleanName(s); s.replace(QRegularExpression("[\\\\/:*?\"<>|\\x00-\\x1f]"), "_"); while (s.endsWith('.') || s.endsWith(' ')) s.chop(1); return s.isEmpty() ? QString("Clip") : s; }
static QString freePath(const QString& dir, const QString& base, const QString& ext) { QString p = dir + '/' + base + ext; for (int i = 2; QFile::exists(p); i++) p = QString("%1/%2 (%3)%4").arg(dir, base).arg(i).arg(ext); return p; }
static QString localPath(const QUrl& u) { return u.isLocalFile() ? u.toLocalFile() : u.scheme().size() <= 1 ? u.toString() : QString(); }     // "C:/x" parses with scheme "c"
static QString mmss(double s) { return QString("%1:%2").arg(int(s) / 60).arg(std::fmod(s, 60.0), 5, 'f', 2, QChar('0')); }

// ---- ReplayCamera
#define SETTER(n, N, lo, hi) void ReplayCamera::set##N(double v) { if (!std::isfinite(v)) return; float f = float(std::clamp(v, double(lo), double(hi))); if (p.n == f) return; p.n = f; emit n##Changed(); emit edited(); }
SETTER(zoom, Zoom, 0.1, 10) SETTER(perspective, Perspective, 0, 1) SETTER(yaw, Yaw, -3600, 3600) SETTER(pitch, Pitch, -89, 89) SETTER(roll, Roll, -3600, 3600)
SETTER(panX, PanX, -4096, 4096) SETTER(panY, PanY, -4096, 4096) SETTER(dolly, Dolly, -4096, 4096)
#undef SETTER
void ReplayCamera::assign(const CameraParams& v) {
    CameraParams o = p; p = v;
#define X(n) if (o.n != v.n) emit n##Changed();
    DUO_CAM(X)
#undef X
}

ReplayController::ReplayController(SessionController* s, const QString& dataDir, QObject* parent) : QAbstractListModel(parent), m_session(s), m_dir(dataDir + "/clips") {
    QDir().mkpath(m_dir);
    connect(&m_cam, &ReplayCamera::edited, this, [this] { if (m_player && !m_free) { m_free = true; emit freeCameraChanged(); } publishCamera(); });
    m_poll.setInterval(16); connect(&m_poll, &QTimer::timeout, this, &ReplayController::poll);
    m_metaTimer.setSingleShot(true); m_metaTimer.setInterval(400); connect(&m_metaTimer, &QTimer::timeout, this, &ReplayController::saveMeta);
    if (m_session) connect(m_session, &SessionController::aboutToStop, this, [this] { if (m_recorder) finishRecording({}, true); }, Qt::DirectConnection);
    refresh();
}
ReplayController::~ReplayController() {
    if (m_recorder) finishRecording({}, true);                       // closing the app keeps what was recorded
    if (m_verifyCancel) *m_verifyCancel = true;
    if (m_verifyThread.joinable()) m_verifyThread.join();
    m_exporter.reset(); close();
}
Settings ReplayController::settings() const { return settingsProvider ? settingsProvider() : Settings{}; }
void ReplayController::fail(const QString& t) { m_error = t; emit errorChanged(); emit notice(t); }

// ---- library -------------------------------------------------------------------------------------------------------------------------
int ReplayController::rowCount(const QModelIndex& p) const { return p.isValid() ? 0 : int(m_items.size()); }
QHash<int, QByteArray> ReplayController::roleNames() const {
    return {{NameRole, "name"}, {DurationRole, "duration"}, {FramesRole, "frames"}, {ThumbRole, "thumb"}, {PathRole, "path"}, {GameCodeRole, "gameCode"}, {GameTitleRole, "gameTitle"}, {DateRole, "date"}, {KeyCountRole, "keyCount"}, {ValidRole, "valid"}};
}
QVariant ReplayController::data(const QModelIndex& i, int r) const {
    if (i.row() < 0 || i.row() >= m_items.size()) return {};
    const Item& t = m_items[i.row()];
    switch (r) {
        case Qt::DisplayRole: case NameRole: return t.name; case DurationRole: return t.duration; case FramesRole: return t.frames; case ThumbRole: return thumbUrl(t); case PathRole: return t.path;
        case GameCodeRole: return t.gameCode; case GameTitleRole: return t.valid ? t.gameTitle : t.error; case DateRole: return t.date; case KeyCountRole: return t.keys; case ValidRole: return t.valid;
    }
    return {};
}
QUrl ReplayController::thumbUrl(const Item& t) const { return t.thumb.isEmpty() ? QUrl() : QUrl::fromLocalFile(t.thumb); }
bool ReplayController::readItem(const QString& path, Item& t) {
    t = {}; t.path = path; ReplayClip c; QString e; QFileInfo fi(path);
    if (!ReplayFile::loadInfo(path, c, &e)) { t.valid = false; t.error = e; t.name = fi.completeBaseName(); t.date = fi.lastModified().toString(Qt::ISODate); return false; }
    t.name = c.name.isEmpty() ? fi.completeBaseName() : c.name; t.gameCode = c.gameCode; t.gameTitle = c.gameTitle; t.date = c.date; t.frames = c.frameCount; t.duration = c.duration(); t.keys = int(c.camera.size());
    if (!c.thumbnail.isEmpty()) {                                     // unpacked next to the clips, named by content
        QString d = m_dir + "/.thumbs"; QDir().mkpath(d); t.thumb = d + '/' + QCryptographicHash::hash(c.thumbnail, QCryptographicHash::Sha1).toHex().left(20) + ".png";
        if (!QFile::exists(t.thumb)) { QFile f(t.thumb); if (!f.open(QIODevice::WriteOnly) || f.write(c.thumbnail) != c.thumbnail.size()) t.thumb.clear(); }
    }
    return true;
}
void ReplayController::refresh() {
    beginResetModel(); m_items.clear();
    for (auto& f : QDir(m_dir).entryInfoList({"*.duoclip"}, QDir::Files)) { Item t; readItem(f.absoluteFilePath(), t); m_items.push_back(t); }
    std::stable_sort(m_items.begin(), m_items.end(), [](auto& a, auto& b) { return a.date > b.date; });
    endResetModel(); emit countChanged();
}
bool ReplayController::rename(int i, const QString& name) {
    QString n = cleanName(name); if (i < 0 || i >= m_items.size() || n.isEmpty() || !m_items[i].valid) return false;
    ReplayClip c; QString e; bool open = i == openIndex(); if (open) { m_clip->name = n; saveMeta(); }
    else if (!ReplayFile::load(m_items[i].path, c, &e)) { fail(e); return false; } else { c.name = n; if (!ReplayFile::save(m_items[i].path, c, &e)) { fail(e); return false; } }
    m_items[i].name = n; emit dataChanged(index(i), index(i)); if (open) emit activeChanged(); return true;
}
bool ReplayController::remove(int i) {
    if (i < 0 || i >= m_items.size()) return false;
    if (i == openIndex()) close();
    QString p = m_items[i].path; if (!QFile::moveToTrash(p) && !QFile::remove(p)) { fail("The clip could not be deleted."); return false; }
    beginRemoveRows({}, i, i); m_items.removeAt(i); endRemoveRows(); emit countChanged(); return true;
}
bool ReplayController::importClip(const QUrl& u) {
    QString src = localPath(u), e; ReplayClip c; if (!ReplayFile::load(src, c, &e)) { fail(e); return false; }
    QString dst = freePath(m_dir, fileName(c.name), ".duoclip"); if (!QFile::copy(src, dst)) { fail("The clip could not be copied to the library."); return false; }
    refresh(); emit notice("Imported " + c.name); return true;
}
int ReplayController::openIndex() const { if (m_player) for (int i = 0; i < m_items.size(); i++) if (m_items[i].path == m_clipPath) return i; return -1; }

// ---- recording -----------------------------------------------------------------------------------------------------------------------
bool ReplayController::recording() const { return m_recorder != nullptr; }
double ReplayController::recordSeconds() const { return m_recorder ? m_recorder->frames() / ReplayClip::kDsFps : 0; }
bool ReplayController::startRecording() {
    if (m_recorder) return true;
    if (!m_session || (m_session->state() != "running" && m_session->state() != "paused")) { fail("Start a game before recording."); return false; }
    if (m_player) close();
    m_recorder = std::make_shared<ReplayRecorder>(ReplayFlags::from(settings()));
    auto r = m_recorder; auto* sc = m_session; sc->invokeOnEmu([r, sc](EmuSession& e) { sc->onFrame = [r, &e](uint64_t, const InputFrame& in) { r->beforeFrame(e, in); }; });
    m_lastRecSec = -1; m_poll.start(); emit recordingChanged(); emit recordSecondsChanged(); return true;
}
void ReplayController::stopRecording(const QString& name) { finishRecording(name, true); }
void ReplayController::discardRecording() { finishRecording({}, false); }
void ReplayController::finishRecording(const QString& name, bool keep) {
    if (!m_recorder) return;
    auto r = m_recorder; if (m_session) { auto* sc = m_session; if (!sc->running() || !sc->invokeOnEmuSync([r, sc](EmuSession& e) { r->endOnEmu(e); sc->onFrame = nullptr; })) sc->onFrame = nullptr; }
    ReplayClip c; QString e; bool ok = r->finish(c, &e), cut = r->interrupted();
    m_recorder.reset(); emit recordingChanged(); emit recordSecondsChanged();
    if (!keep) return;
    if (!ok) { fail(e); return; }
    c.romPath = m_session ? m_session->romPath() : QString(); ReplayFile::romIdentity(c.romPath, &c.romCrc, &c.romSha1);
    QDateTime now = QDateTime::currentDateTime(); c.date = now.toString(Qt::ISODate); c.coreVersion = "melonDS 1.1 / Duolume " + QCoreApplication::applicationVersion();
    c.name = cleanName(name); if (c.name.isEmpty()) c.name = "Clip " + now.toString("yyyy-MM-dd HH.mm.ss");
    QString path = freePath(m_dir, fileName(c.name), ".duoclip");
    if (!ReplayFile::save(path, c, &e)) { fail(e); return; }
    Item t; readItem(path, t); beginInsertRows({}, 0, 0); m_items.prepend(t); endInsertRows(); emit countChanged();
    emit notice(QString(cut ? "The game was reset or a state was loaded: clip %1 (%2) ends there" : "Saved clip %1 (%2)").arg(c.name, mmss(c.duration()))); emit clipSaved(0);
}

// ---- editor --------------------------------------------------------------------------------------------------------------------------
bool ReplayController::resolveRom(ReplayClip& c, QString* path) {
    auto same = [&](const QString& p) { QString sha; return !p.isEmpty() && ReplayFile::romIdentity(p, nullptr, &sha) && (c.romSha1.isEmpty() || sha == c.romSha1); };
    if (same(c.romPath)) { *path = c.romPath; return true; }
    if (m_session && same(m_session->romPath())) { *path = m_session->romPath(); return true; }
    if (romResolver) { QString p = romResolver(c.gameCode, c.romSha1); if (same(p)) { *path = p; return true; } }
    fail(QString("This clip needs %1 (%2). Add the same game file to the library to replay it.").arg(c.gameTitle, c.gameCode)); return false;
}
bool ReplayController::open(int i) { if (i < 0 || i >= m_items.size()) return false; return openPath(m_items[i].path); }
bool ReplayController::openPath(const QString& path) {
    if (m_recorder) { fail("Stop the recording first."); return false; }
    auto c = std::make_shared<ReplayClip>(); QString e, rom;
    if (!ReplayFile::load(path, *c, &e)) { fail(e); return false; }
    if (!resolveRom(*c, &rom)) return false;
    close();
    if (m_session) { m_livePaused = m_session->state() == "paused"; if (m_session->state() == "running") m_session->setPaused(true); }
    m_error.clear(); emit errorChanged(); m_clip = c; m_clipPath = path; m_romPath = rom; m_free = false;
    auto player = std::make_shared<ReplayPlayer>(std::shared_ptr<const ReplayClip>(c), rom.toStdString(), settings(), !qEnvironmentVariableIsSet("DUOLUME_NO_AUDIO")); { std::lock_guard l(m_camMutex); m_player = player; }
    if (m_session) m_session->setPacketSource([p = m_player](PacketPtr& a, PacketPtr& b, double& ph) { p->latest(a, b, ph); return b != nullptr; });
    m_lastFrame = -1; m_lastPlaying = m_lastReady = false; m_lastSeeking = true; m_verifyResult.clear();
    resetCamera(); followCamera(); m_poll.start();
    emit activeChanged(); emit readyChanged(); emit seekingChanged(); emit playingChanged(); emit frameChanged(); emit keysChanged(); emit verifyChanged(); emit freeCameraChanged(); return true;
}
void ReplayController::close() {
    if (!m_player) return;
    if (m_metaDirty) saveMeta();
    if (m_verifyCancel) *m_verifyCancel = true;
    if (m_session) m_session->setPacketSource(nullptr);
    { std::shared_ptr<ReplayPlayer> old; std::lock_guard l(m_camMutex); old.swap(m_player); m_dying = old; } m_dying.reset(); m_clip.reset(); m_clipPath.clear(); m_free = false; m_cam.assign({}); publishCamera();
    if (m_session && !m_livePaused && m_session->state() == "paused") m_session->setPaused(false);
    m_lastPlaying = m_lastSeeking = m_lastReady = false; m_lastFrame = -1;
    emit activeChanged(); emit readyChanged(); emit playingChanged(); emit seekingChanged(); emit frameChanged(); emit keysChanged(); emit freeCameraChanged();
}
bool ReplayController::ready() const { return m_player && m_player->ready() && !m_player->failed(); }
bool ReplayController::playing() const { return m_player && m_player->playing(); }
bool ReplayController::seeking() const { return m_player && m_player->seeking(); }
int ReplayController::frame() const { return m_player ? m_player->frame() : 0; }
int ReplayController::frameCount() const { return m_clip ? m_clip->frameCount : 0; }
double ReplayController::position() const { return m_clip ? (frame() + (frame() == frameCount() - 1 ? 1 : 0)) / m_clip->fps : 0; }
double ReplayController::duration() const { return m_clip ? m_clip->duration() : 0; }
void ReplayController::play() { if (!m_player) return; if (!m_clip->camera.empty()) setFreeCamera(false); m_player->play(); poll(); }
void ReplayController::pause() { if (m_player) { m_player->pause(); poll(); } }
void ReplayController::togglePlay() { playing() ? pause() : play(); }
void ReplayController::seek(int f) { if (!m_player) return; if (!m_clip->camera.empty()) setFreeCamera(false); m_player->seek(f); poll(); }
void ReplayController::step(int n) { if (!m_player) return; if (!m_clip->camera.empty()) setFreeCamera(false); m_player->step(n); poll(); }
void ReplayController::poll() {
    if (m_recorder) {
        int s = int(recordSeconds() * 10); if (s != m_lastRecSec) { m_lastRecSec = s; emit recordSecondsChanged(); }
        if (m_recorder->interrupted() || (m_session && (m_session->state() == "idle" || m_session->state() == "error"))) finishRecording({}, true);
    }
    if (m_player) {
        if (m_player->failed()) { QString e = m_player->error(); close(); fail(e); }
        else {
            if (m_session && m_session->state() == "running") m_session->setPaused(true);          // the live game stays where it was
            auto s = settings(); m_player->setVolume(s.snd_volume, s.snd_mute);
            if (ready() != m_lastReady) { m_lastReady = ready(); emit readyChanged(); }
            if (playing() != m_lastPlaying) { m_lastPlaying = playing(); emit playingChanged(); }
            if (seeking() != m_lastSeeking) { m_lastSeeking = seeking(); emit seekingChanged(); }
            if (frame() != m_lastFrame) { m_lastFrame = frame(); followCamera(); emit frameChanged(); }
        }
    }
    if (m_exporter) {
        double p = m_exporter->progress(); QString st = m_exporter->stage();
        if (p != m_exportProgress) { m_exportProgress = p; emit exportProgressChanged(); }
        if (st != m_exportStage) { m_exportStage = st; emit exportStageChanged(); }
        if (!m_exporter->running()) {
            m_exporter->wait(); m_exportOk = m_exporter->ok(); m_exportResult = m_exporter->result(); m_exportPath = m_exportOk ? m_exporter->output() : QString(); m_exporter.reset();
            emit exportingChanged(); emit exportResultChanged(); emit exportFinished(m_exportOk, m_exportResult);
        }
    }
    if (!m_recorder && !m_player && !m_exporter) m_poll.stop();
}

// ---- camera --------------------------------------------------------------------------------------------------------------------------
void ReplayController::publishCamera() { std::lock_guard l(m_camMutex); m_camNow = m_cam.params(); m_camKeys = m_clip ? m_clip->camera : std::vector<CameraKey>{}; }
void ReplayController::followCamera() { if (m_clip && !m_free && !m_clip->camera.empty()) m_cam.assign(CameraTrack::eval(m_clip->camera, frame())); publishCamera(); }
bool ReplayController::freeCamera() const { return m_free; }
void ReplayController::setFreeCamera(bool f) { if (f == m_free) return; { std::lock_guard l(m_camMutex); m_free = f; } followCamera(); emit freeCameraChanged(); }
CameraParams ReplayController::effectiveCamera(double f) const { std::lock_guard l(m_camMutex); return m_free || m_camKeys.empty() ? m_camNow : CameraTrack::eval(m_camKeys, f); }
CameraParams ReplayController::effectiveCamera() const { std::shared_ptr<ReplayPlayer> p; { std::lock_guard l(m_camMutex); p = m_player; } return p ? effectiveCamera(p->shownTime()) : CameraParams{}; }
QVariantList ReplayController::keys() const {
    QVariantList l; if (!m_clip) return l;
    for (auto& k : m_clip->camera) l.append(QVariantMap{{"frame", k.frame}, {"time", k.frame / m_clip->fps}, {"zoom", k.cam.zoom}, {"perspective", k.cam.perspective}, {"yaw", k.cam.yaw}, {"pitch", k.cam.pitch}, {"roll", k.cam.roll}, {"panX", k.cam.panX}, {"panY", k.cam.panY}, {"dolly", k.cam.dolly}});
    return l;
}
void ReplayController::saveMeta() {
    m_metaTimer.stop(); m_metaDirty = false; if (!m_clip) return; QString e; if (!ReplayFile::save(m_clipPath, *m_clip, &e)) { fail(e); return; }
    int i = openIndex(); if (i >= 0) { m_items[i].keys = int(m_clip->camera.size()); m_items[i].name = m_clip->name; emit dataChanged(index(i), index(i)); }
}
int ReplayController::addKey() {
    if (!m_clip) return -1;
    int i = CameraTrack::insert(m_clip->camera, {frame(), m_cam.params()}); m_free = false; publishCamera(); m_metaDirty = true; m_metaTimer.start();
    emit keysChanged(); emit freeCameraChanged(); emit notice("Camera key added at " + mmss(frame() / m_clip->fps)); return i;
}
void ReplayController::removeKey(int i) { if (!m_clip || i < 0 || i >= keyCount()) return; m_clip->camera.erase(m_clip->camera.begin() + i); followCamera(); m_metaDirty = true; m_metaTimer.start(); emit keysChanged(); }
void ReplayController::moveKey(int i, int f) {
    if (!m_clip || i < 0 || i >= keyCount()) return; f = std::clamp(f, 0, frameCount() - 1); CameraKey k = m_clip->camera[size_t(i)]; if (k.frame == f) return;
    for (int o = 0; o < keyCount(); o++) if (o != i && m_clip->camera[size_t(o)].frame == f) return;     // never swallows another key
    k.frame = f; m_clip->camera.erase(m_clip->camera.begin() + i); CameraTrack::insert(m_clip->camera, k); followCamera(); m_metaDirty = true; m_metaTimer.start(); emit keysChanged();
}
void ReplayController::goToKey(int i) { if (m_clip && i >= 0 && i < keyCount()) { pause(); seek(m_clip->camera[size_t(i)].frame); } }
void ReplayController::clearKeys() { if (!m_clip || m_clip->camera.empty()) return; m_clip->camera.clear(); publishCamera(); m_metaDirty = true; m_metaTimer.start(); emit keysChanged(); }
void ReplayController::resetCamera() {      // neutral: the renderer adds the zoom and perspective of the display settings itself
    if (!m_clip) return; m_cam.assign({});
    bool f = !m_clip->camera.empty() && m_lastReady; if (f != m_free) { m_free = f; emit freeCameraChanged(); } publishCamera();
}

// ---- verification --------------------------------------------------------------------------------------------------------------------
QString ReplayController::stateHash() { return m_player && m_player->ready() ? QString::number(m_player->hashNow(), 16) : QString(); }
QString ReplayController::verify() {
    if (!m_clip) return "Open a clip first.";
    if (m_verifying) return m_verifyResult;
    if (m_verifyThread.joinable()) m_verifyThread.join();
    m_verifying = true; m_verifyResult = "Checking..."; emit verifyChanged();
    m_verifyCancel = std::make_shared<std::atomic<bool>>(false);
    m_verifyThread = std::thread([this, c = std::make_shared<ReplayClip>(*m_clip), rom = m_romPath.toStdString(), s = settings(), stop = m_verifyCancel] {
        QString t = verifyClip(*c, rom, s, 0, stop.get()).text();
        QMetaObject::invokeMethod(this, [this, t] { m_verifying = false; m_verifyResult = t; emit verifyChanged(); emit verifyFinished(t); }, Qt::QueuedConnection);
    });
    return m_verifyResult;
}
QString ReplayController::verifyBlocking() { return m_clip ? verifyClip(*m_clip, m_romPath.toStdString(), settings()).text() : QString("Open a clip first."); }

// ---- export --------------------------------------------------------------------------------------------------------------------------
bool ReplayController::exporting() const { return m_exporter != nullptr; }
QUrl ReplayController::suggestedExportUrl() const {
    QString d = QStandardPaths::writableLocation(QStandardPaths::MoviesLocation); if (d.isEmpty()) d = m_dir;
    return QUrl::fromLocalFile(freePath(d + "/Duolume", fileName(name()), ".mp4"));
}
bool ReplayController::exportVideo(const QUrl& url, const QVariantMap& o) {
    if (m_exporter) return false;
    auto bad = [&](const QString& t) { m_exportOk = false; m_exportPath.clear(); m_exportResult = "Export failed: " + t; emit exportResultChanged(); emit exportFinished(false, m_exportResult); emit notice(m_exportResult); return false; };
    if (!m_clip) return bad("open a clip first.");
    QString out = url.isEmpty() ? suggestedExportUrl().toLocalFile() : localPath(url); if (out.isEmpty()) return bad("the target is not a file.");
    if (!out.endsWith(".mp4", Qt::CaseInsensitive)) out += ".mp4";
    ExportOptions e; e.width = o.value("width", 1280).toInt(); e.height = o.value("height", 720).toInt(); e.fps = o.value("fps", 60).toInt(); e.ui = o.value("ui", true).toBool(); e.standard = o.value("picture").toString() == "standard";
    if (e.width < 256 || e.height < 192 || e.width > 3840 || e.height > 2160) return bad("sizes from 256x192 to 3840x2160 are supported.");
    if (playing()) pause();
    auto c = std::make_shared<ReplayClip>(*m_clip); if (c->camera.empty() && !m_cam.params().isIdentity()) c->camera.push_back({0, m_cam.params()});     // a framing without keys holds for the whole clip
    m_exportOk = false; m_exportResult.clear(); m_exportPath.clear(); m_exportProgress = 0; m_exportStage = "Preparing";
    m_exporter = std::make_unique<ReplayExporter>(c, m_romPath.toStdString(), settings(), profileProvider ? profileProvider() : nullptr, out, e); m_exporter->start(); m_poll.start();
    emit exportingChanged(); emit exportResultChanged(); emit exportProgressChanged(); emit exportStageChanged(); return true;
}
void ReplayController::cancelExport() { if (m_exporter) m_exporter->cancel(); }
}
