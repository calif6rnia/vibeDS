#include "StatesModel.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QTimer>
#include "SessionController.h"
namespace duo {
static bool put(const QString& p, const QByteArray& b) { QSaveFile f(p); return f.open(QIODevice::WriteOnly) && f.write(b) == b.size() && f.commit(); }
static bool compatible(const QString& p) { QFile f(p); if (!f.open(QIODevice::ReadOnly)) return false; auto h = f.read(8); return h.size() == 8 && h.startsWith("MELN") && (uchar)h[4] == 14 && h[5] == 0; } // SAVESTATE_MAJOR 14
static bool picturePng(const PacketPtr& p, const QString& path) {
    QImage im(256, 384, QImage::Format_RGBX8888);
    for (int y = 0; y < 192; y++) { memcpy(im.scanLine(y), p->top.final.data() + y * 256, 1024); memcpy(im.scanLine(y + 192), p->bottom.final.data() + y * 256, 1024); }
    return im.save(path + ".png");
}
static QString thumbUrl(const QString& png, const QDateTime& t) { return QUrl::fromLocalFile(png).toString(QUrl::FullyEncoded) + "?t=" + QString::number(t.toMSecsSinceEpoch()); }   // the time makes QML load a replaced picture again
static QString local(const QUrl& u) { return u.isLocalFile() ? u.toLocalFile() : u.toString(); }
StatesModel::StatesModel(SessionController* s, QObject* p) : QAbstractListModel(p), s_(s) {
    connect(s, &SessionController::launched, this, [this] { undo_.clear(); refresh(); });
    connect(s, &SessionController::stopped, this, [this] { undo_.clear(); refresh(); });
}
int StatesModel::rowCount(const QModelIndex& p) const { return p.isValid() ? 0 : count(); }
QHash<int, QByteArray> StatesModel::roleNames() const { return {{SlotRole, "slot"}, {NameRole, "name"}, {TimeRole, "time"}, {ThumbRole, "thumb"}, {PathRole, "path"}, {CompatibleRole, "compatible"}}; }
QVariant StatesModel::data(const QModelIndex& i, int r) const {
    if (!i.isValid() || i.row() >= count()) return {};
    auto& w = rows_[i.row()];
    switch (r) {
    case SlotRole: return w.slot;
    case Qt::DisplayRole: case NameRole: return w.name;
    case TimeRole: return w.time;
    case ThumbRole: return w.thumb.isEmpty() ? QString() : thumbUrl(w.thumb, w.time);
    case PathRole: return w.path;
    case CompatibleRole: return w.compatible;
    }
    return {};
}
void StatesModel::refresh() {
    beginResetModel(); rows_.clear();
    if (!s_->gameCode().isEmpty())
        for (auto& f : QDir(s_->statesDir()).entryInfoList({"*.ml?"}, QDir::Files, QDir::Time)) {
            const QChar x = f.suffix().toLower().back(); if (x != 'n' && !(x >= '1' && x <= '9')) continue;
            if (f.fileName().compare("resume.mln", Qt::CaseInsensitive) == 0) continue;
            Row r; r.path = f.absoluteFilePath(); r.time = f.lastModified(); r.slot = x == 'n' ? 0 : x.digitValue();
            r.name = r.slot ? tr("Quick slot %1").arg(r.slot) : f.completeBaseName(); r.compatible = compatible(r.path);
            QFile j(r.path + ".json"); if (j.open(QIODevice::ReadOnly)) { auto o = QJsonDocument::fromJson(j.readAll()).object(); if (o.contains("name")) r.name = o["name"].toString(); }
            if (QFile::exists(r.path + ".png")) r.thumb = r.path + ".png";
            rows_.push_back(r);
        }
    endResetModel(); emit changed();
}
bool StatesModel::hasResume() const { return !s_->gameCode().isEmpty() && QFile::exists(s_->statesDir() + "/resume.mln"); }
QString StatesModel::resumeThumb() const { const QString p = s_->statesDir() + "/resume.mln.png"; return hasResume() && QFile::exists(p) ? thumbUrl(p, resumeTime()) : QString(); }
QDateTime StatesModel::resumeTime() const { return hasResume() ? QFileInfo(s_->statesDir() + "/resume.mln").lastModified() : QDateTime(); }
bool StatesModel::write(const QString& path, const QString& name, bool quiet) {
    std::vector<uint8_t> b; PacketPtr p; uint64_t frame = 0; bool ok = false;
    const bool ran = s_->invokeOnEmuSync([&](EmuSession& e) { ok = e.saveState(b); p = e.lastPacket(); frame = e.frameIndex(); });
    if (!ran || !ok) { if (!quiet) emit notice(ran ? tr("The state could not be created") : tr("Start a game first")); return false; }
    QDir().mkpath(QFileInfo(path).absolutePath());
    if (!put(path, QByteArray::fromRawData((const char*)b.data(), b.size()))) { if (!quiet) emit notice(tr("The state could not be written")); return false; }
    put(path + ".json", QJsonDocument(QJsonObject{{"name", name}, {"gameCode", s_->gameCode()}, {"title", s_->title()}, {"frame", (double)frame}, {"app", "Duolume"}}).toJson());
    if (p) picturePng(p, path);
    return true;
}
bool StatesModel::loadFile(const QString& path, const QString& label) {
    QFile f(path); if (!f.open(QIODevice::ReadOnly)) { emit notice(tr("%1 could not be opened").arg(label)); return false; }
    const QByteArray b = f.readAll(); std::string err; bool ok = false; std::vector<uint8_t> u; uint64_t gen = 0, at = 0;
    const bool ran = s_->invokeOnEmuSync([&](EmuSession& e) { e.saveState(u); ok = e.loadState((const uint8_t*)b.constData(), b.size(), &err); if (ok) err = e.note(); gen = e.generation(); at = e.frameIndex(); });
    if (!ran) { emit notice(tr("Start a game first")); return false; }
    if (!ok) { emit notice(QString::fromStdString(err)); return false; }
    undo_ = QByteArray((const char*)u.data(), u.size()); emit changed(); emit notice(err.empty() ? tr("Loaded %1").arg(label) : tr("Loaded %1. %2").arg(label, QString::fromStdString(err)));
    if (!QFile::exists(path + ".png")) picture(path, gen, at, 40);
    return true;
}
void StatesModel::picture(const QString& path, uint64_t gen, uint64_t from, int tries) {
    QTimer::singleShot(150, this, [=, this] {
        if (!QFile::exists(path) || QFile::exists(path + ".png")) return;
        PacketPtr p; bool same = false; if (!s_->invokeOnEmuSync([&](EmuSession& e) { same = e.generation() == gen; if (same && e.frameIndex() >= from + 4) p = e.lastPacket(); }) || !same) return;
        if (p) { if (picturePng(p, path)) refresh(); } else if (tries > 0) picture(path, gen, from, tries - 1);
    });
}
void StatesModel::save(const QString& n0) {
    if (!s_->running()) { emit notice(tr("Start a game first")); return; }
    const QString n = n0.trimmed().isEmpty() ? QDateTime::currentDateTime().toString("d MMM yyyy, HH:mm:ss") : n0.trimmed();
    QString safe; for (QChar c : n) safe += (c.isLetterOrNumber() || c == ' ' || c == '-') ? c : QChar('_');
    safe = safe.left(60).trimmed(); if (safe.isEmpty() || !safe.compare("resume", Qt::CaseInsensitive)) safe = "state";
    QString p = s_->statesDir() + "/" + safe + ".mln"; for (int i = 2; QFile::exists(p); i++) p = s_->statesDir() + "/" + safe + QString(" %1.mln").arg(i);
    if (write(p, n)) { refresh(); emit notice(tr("Saved %1").arg(n)); }
}
void StatesModel::saveSlot(int n) { if (n >= 1 && n <= 9 && write(s_->statesDir() + QString("/slot.ml%1").arg(n), tr("Quick slot %1").arg(n))) { refresh(); emit notice(tr("Saved to slot %1").arg(n)); } }
void StatesModel::loadSlot(int n) { for (auto r : rows_) if (r.slot == n) { loadFile(r.path, tr("slot %1").arg(n)); return; } emit notice(tr("Slot %1 is empty").arg(n)); }
void StatesModel::load(int i) { if (i >= 0 && i < count()) { auto r = rows_[i]; loadFile(r.path, r.name); } }
void StatesModel::remove(int i) {
    if (i < 0 || i >= count()) return;
    auto r = rows_[i]; if (!QFile::moveToTrash(r.path)) { emit notice(tr("%1 could not be moved to the recycle bin").arg(r.name)); return; }
    QFile::remove(r.path + ".json"); QFile::remove(r.path + ".png"); refresh(); emit notice(tr("Moved %1 to the recycle bin").arg(r.name));
}
void StatesModel::importState(const QUrl& u) {
    const QString p = local(u), n = QFileInfo(p).completeBaseName();
    if (s_->gameCode().isEmpty()) { emit notice(tr("Start the game first")); return; }
    if (!compatible(p)) { emit notice(tr("This is not a save state from a compatible melonDS version")); return; }
    QDir().mkpath(s_->statesDir()); QString t = s_->statesDir() + "/" + n + ".mln"; for (int i = 2; QFile::exists(t); i++) t = s_->statesDir() + "/" + n + QString(" %1.mln").arg(i);
    if (QFile::copy(p, t)) { refresh(); emit notice(tr("Imported %1").arg(n)); } else emit notice(tr("The state could not be copied"));
}
void StatesModel::exportState(int i, const QUrl& u) { if (i < 0 || i >= count()) return; QFile f(rows_[i].path); const bool ok = f.open(QIODevice::ReadOnly) && put(local(u), f.readAll()); emit notice(ok ? tr("State exported") : tr("The state could not be exported")); }
void StatesModel::undoLoad() {
    if (undo_.isEmpty()) { emit notice(tr("Nothing to undo")); return; }
    bool ok = false; const QByteArray b = undo_; s_->invokeOnEmuSync([&](EmuSession& e) { ok = e.loadState((const uint8_t*)b.constData(), b.size(), nullptr); });
    if (ok) undo_.clear(); emit changed(); emit notice(ok ? tr("Load undone") : tr("The previous state could not be restored"));
}
void StatesModel::saveResume() { write(s_->statesDir() + "/resume.mln", tr("Resume"), true); emit changed(); }
void StatesModel::loadResume() { if (hasResume()) loadFile(s_->statesDir() + "/resume.mln", tr("your last session")); }
}
