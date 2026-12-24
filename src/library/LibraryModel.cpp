#include "LibraryModel.h"
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QSaveFile>
#include <algorithm>
namespace duo {
static QString norm(const QString& p) { const QFileInfo f(p); return QDir::cleanPath(f.absoluteFilePath()); }
static QString toPath(const QUrl& u) { return u.isLocalFile() ? u.toLocalFile() : (u.scheme().isEmpty() || u.scheme().size() == 1 ? u.toString() : u.path()); }
static bool isRom(const QString& p) { const QString e = QFileInfo(p).suffix().toLower(); return e == "nds" || e == "srl" || e == "dsi"; }
static bool isArchive(const QString& p) { const QString e = QFileInfo(p).suffix().toLower(); return e == "zip" || e == "7z"; }

LibraryModel::LibraryModel(QObject* p) : QAbstractListModel(p) {}
LibraryModel::~LibraryModel() { joinWorker(); }
void LibraryModel::joinWorker() { cancel_ = true; if (worker_.joinable()) worker_.join(); cancel_ = false; }
void LibraryModel::setDataDir(const QString& d) { dir_ = d; QDir().mkpath(d); load(); }
QHash<int, QByteArray> LibraryModel::roleNames() const {
    return { {PathRole,"path"},{TitleRole,"title"},{SubtitleRole,"subtitle"},{PublisherRole,"publisher"},{GameCodeRole,"gameCode"},{RegionRole,"region"},{RevisionRole,"revision"},{SizeRole,"sizeMB"},
             {IconRole,"icon"},{LastPlayedRole,"lastPlayed"},{HasProfileRole,"hasProfile"},{PlayMinutesRole,"playMinutes"},{MissingRole,"missing"},{SeriesRole,"series"},{ShortTitleRole,"shortTitle"},
             {LastPlayedTextRole,"lastPlayedText"},{HomebrewRole,"homebrew"} };
}
int LibraryModel::rowCount(const QModelIndex& p) const { return p.isValid() ? 0 : (int)view_.size(); }
QVariantMap LibraryModel::toMap(const LibraryEntry& e) const {
    const RomInfo& i = e.info; QString ago = "Never played";
    if (e.lastPlayed) {
        const QDateTime t = QDateTime::fromSecsSinceEpoch(e.lastPlayed); const qint64 d = t.date().daysTo(QDate::currentDate());
        ago = d <= 0 ? "Played today" : d == 1 ? "Played yesterday" : "Played " + QLocale().toString(t.date(), QLocale::ShortFormat);
    }
    const double mb = i.fileSize / 1048576.0;
    return { {"path", i.path}, {"title", i.title}, {"subtitle", i.publisher}, {"publisher", i.publisher}, {"gameCode", i.gameCode}, {"region", i.region}, {"revision", i.revision},
             {"sizeMB", mb >= 1 ? std::round(mb) : std::round(mb * 1024) / 1024}, {"icon", e.iconFile.isEmpty() ? QString() : QUrl::fromLocalFile(e.iconFile).toString()},
             {"lastPlayed", e.lastPlayed}, {"hasProfile", hasProfile ? hasProfile(i.gameCode, i.revision) : false}, {"playMinutes", int(e.playSeconds / 60)}, {"missing", e.missing},
             {"series", i.series}, {"shortTitle", i.shortTitle}, {"lastPlayedText", ago}, {"homebrew", i.homebrew},
             {"makerCode", i.makerCode}, {"headerTitle", i.headerTitle}, {"unitCode", i.unitCode}, {"unit", i.unitCode == 0 ? "DS" : i.unitCode == 2 ? "DS + DSi" : i.unitCode == 3 ? "DSi" : "Unknown"},
             {"fileSize", i.fileSize}, {"chipSize", i.chipSize}, {"headerCrc", QString("%1").arg(i.headerCrc, 4, 16, QChar('0')).toUpper()}, {"bannerLines", i.bannerLines},
             {"warnings", i.warnings}, {"fileName", QFileInfo(i.path).fileName()} };
}
QVariant LibraryModel::data(const QModelIndex& ix, int role) const {
    if (!ix.isValid() || ix.row() < 0 || ix.row() >= (int)view_.size()) return {};
    if (role == Qt::DisplayRole) role = TitleRole;
    const auto names = roleNames(); const auto it = names.find(role); if (it == names.end()) return {};
    return toMap(all_[view_[ix.row()]]).value(QString::fromLatin1(*it));
}
int LibraryModel::findPath(const QString& p) const { const QString n = norm(p); for (size_t i = 0; i < all_.size(); i++) if (all_[i].info.path.compare(n, Qt::CaseInsensitive) == 0) return (int)i; return -1; }
int LibraryModel::indexOfPath(const QString& p) const { const int a = findPath(p); for (size_t i = 0; i < view_.size(); i++) if (view_[i] == a) return (int)i; return -1; }
QVariantMap LibraryModel::info(int i) const { return i >= 0 && i < (int)view_.size() ? toMap(all_[view_[i]]) : QVariantMap(); }
QVariantMap LibraryModel::infoForPath(const QString& p) const { const int a = findPath(p); return a >= 0 ? toMap(all_[a]) : QVariantMap(); }

void LibraryModel::rebuild() {
    beginResetModel();
    view_.clear();
    const QStringList words = search_.simplified().split(' ', Qt::SkipEmptyParts);
    for (size_t i = 0; i < all_.size(); i++) {
        const RomInfo& r = all_[i].info; const QString hay = r.title + ' ' + r.publisher + ' ' + r.gameCode + ' ' + r.region + ' ' + QFileInfo(r.path).fileName();
        if (std::all_of(words.begin(), words.end(), [&](const QString& w) { return hay.contains(w, Qt::CaseInsensitive); })) view_.push_back((int)i);
    }
    auto byTitle = [&](int a, int b) { return QString::localeAwareCompare(all_[a].info.title, all_[b].info.title) < 0; };
    std::stable_sort(view_.begin(), view_.end(), [&](int a, int b) {
        const LibraryEntry &x = all_[a], &y = all_[b];
        if (sort_ == "recent" && x.lastPlayed != y.lastPlayed) return x.lastPlayed > y.lastPlayed;
        if (sort_ == "publisher") { const int c = QString::localeAwareCompare(x.info.publisher, y.info.publisher); if (c) return c < 0; }
        if (sort_ == "playtime" && x.playSeconds != y.playSeconds) return x.playSeconds > y.playSeconds;
        if (sort_ == "size" && x.info.fileSize != y.info.fileSize) return x.info.fileSize > y.info.fileSize;
        if (sort_ == "added" && x.added != y.added) return x.added > y.added;
        return byTitle(a, b);
    });
    endResetModel(); emit countChanged();
}
void LibraryModel::setSearchText(const QString& s) { if (s == search_) return; search_ = s; rebuild(); emit filterChanged(); }
void LibraryModel::setSortBy(const QString& s) { if (s == sort_) return; sort_ = s; rebuild(); emit filterChanged(); save(); }
void LibraryModel::profilesChanged() { if (!view_.empty()) emit dataChanged(index(0), index((int)view_.size() - 1), { HasProfileRole }); }

QString LibraryModel::storeIcon(const RomInfo& i) const {
    if (i.icon.isNull() || dir_.isEmpty()) return {};
    const QByteArray raw(reinterpret_cast<const char*>(i.icon.constBits()), i.icon.sizeInBytes());
    const QString d = dir_ + "/library/icons", p = d + "/" + QCryptographicHash::hash(raw, QCryptographicHash::Sha1).toHex().left(16) + ".png";
    if (!QFileInfo::exists(p)) { QDir().mkpath(d); scaledIcon(i.icon, 4).save(p); }
    return p;
}
bool LibraryModel::addParsed(const RomInfo& in, bool announce) {
    RomInfo i = in; i.path = norm(i.path);
    const int a = findPath(i.path); const bool isNew = a < 0;
    if (isNew) { LibraryEntry e; e.info = i; e.iconFile = storeIcon(i); e.added = QDateTime::currentSecsSinceEpoch(); all_.push_back(e); }
    else { all_[a].info = i; all_[a].iconFile = storeIcon(i); all_[a].missing = false; }
    if (announce) emit imported(i.path, i.title);
    return isNew;
}
bool LibraryModel::importRom(const QUrl& url) {
    const QString p = toPath(url), name = QFileInfo(p).fileName();
    if (QFileInfo(p).isDir()) { addFolder(url); return true; }
    QString err; QStringList files{ p };
    if (isArchive(p)) {
        files = extractRomsFromArchive(p, dir_ + "/roms/" + QFileInfo(p).completeBaseName(), &err);
        if (files.isEmpty()) { emit importFailed(name, err); return false; }
    } else if (!isRom(p) && QFileInfo::exists(p)) { emit importFailed(name, "Only .nds, .srl, .dsi and .zip files can be added."); return false; }
    bool any = false;
    for (const QString& f : files) { RomInfo i; if (parseRom(f, i, &err)) { addParsed(i, true); any = true; } else emit importFailed(QFileInfo(f).fileName(), err); }
    if (any) { rebuild(); save(); }
    return any;
}
void LibraryModel::addFolder(const QUrl& url) {
    const QString p = norm(toPath(url)); if (!QFileInfo(p).isDir()) { emit importFailed(p, "The folder does not exist."); return; }
    if (!folders_.contains(p, Qt::CaseInsensitive)) { folders_ << p; emit foldersChanged(); save(); }
    startScan({ p });
}
void LibraryModel::removeFolder(const QString& p) { folders_.removeAll(p); emit foldersChanged(); save(); }
void LibraryModel::rescan() { refreshMissing(); startScan(folders_); }
void LibraryModel::cancelScan() { cancel_ = true; pending_.clear(); }
void LibraryModel::startScan(const QStringList& roots) {
    if (scanning_) { for (auto& r : roots) if (!pending_.contains(r)) pending_ << r; return; }
    joinWorker();
    scanning_ = true; progress_ = 0; status_ = "Looking for games"; emit scanningChanged(); emit scanProgressChanged();
    worker_ = std::thread([this, roots] {
        auto post = [this](auto f) { QMetaObject::invokeMethod(this, std::move(f), Qt::QueuedConnection); };
        QStringList files;
        for (const QString& r : roots) { QDirIterator it(r, QDir::Files | QDir::Readable, QDirIterator::Subdirectories); while (it.hasNext() && !cancel_) { const QString f = it.next(); if (isRom(f)) files << f; } }
        std::vector<RomInfo> ok; QList<std::pair<QString, QString>> bad;
        for (int i = 0; i < files.size() && !cancel_; i++) {
            RomInfo r; QString e; if (parseRom(files[i], r, &e)) ok.push_back(std::move(r)); else bad << std::make_pair(QFileInfo(files[i]).fileName(), e);
            const double pr = double(i + 1) / files.size(); const QString st = QString("%1 of %2 files").arg(i + 1).arg(files.size());
            post([this, pr, st] { progress_ = pr; status_ = st; emit scanProgressChanged(); });
        }
        post([this, ok = std::move(ok), bad] {
            int added = 0; for (auto& r : ok) added += addParsed(r, false);
            for (auto& b : bad) emit importFailed(b.first, b.second);
            rebuild(); save(); scanning_ = false; progress_ = 1; status_ = QString("%1 new games").arg(added);
            emit scanProgressChanged(); emit scanningChanged(); emit scanFinished(added, (int)bad.size());
            if (!pending_.isEmpty()) { const QStringList p = pending_; pending_.clear(); startScan(p); }
        });
    });
}
void LibraryModel::remove(int i) { if (i < 0 || i >= (int)view_.size()) return; all_.erase(all_.begin() + view_[i]); rebuild(); save(); }
void LibraryModel::refreshMissing() { bool ch = false; for (auto& e : all_) { const bool m = !QFileInfo::exists(e.info.path); ch |= m != e.missing; e.missing = m; } if (ch) rebuild(); }
void LibraryModel::recordLaunch(const QString& p) { const int a = findPath(p); if (a < 0) return; all_[a].lastPlayed = QDateTime::currentSecsSinceEpoch(); rebuild(); save(); }
void LibraryModel::addPlayTime(const QString& p, double s) {
    const int a = findPath(p); if (a < 0 || !(s > 0)) return; all_[a].playSeconds += s; save();
    const int v = indexOfPath(p); if (v >= 0) emit dataChanged(index(v), index(v), { PlayMinutesRole });
}
QString LibraryModel::savePathFor(const QString& rom, QString* from, QString* err) {
    RomInfo i; const int a = findPath(rom);
    if (a >= 0) i = all_[a].info; else if (!parseRom(rom, i, err)) return {};
    return prepareSavePath(dir_, i, from, err);
}
void LibraryModel::save() const {
    if (dir_.isEmpty()) return;
    QJsonArray g;
    for (auto& e : all_) { const RomInfo& i = e.info;
        g << QJsonObject{ {"path", i.path}, {"title", i.title}, {"series", i.series}, {"shortTitle", i.shortTitle}, {"publisher", i.publisher}, {"headerTitle", i.headerTitle}, {"gameCode", i.gameCode},
            {"makerCode", i.makerCode}, {"region", i.region}, {"revision", i.revision}, {"unitCode", i.unitCode}, {"fileSize", i.fileSize}, {"chipSize", i.chipSize}, {"headerCrc", i.headerCrc},
            {"homebrew", i.homebrew}, {"banner", QJsonArray::fromStringList(i.bannerLines)}, {"warnings", QJsonArray::fromStringList(i.warnings)},
            {"icon", e.iconFile.isEmpty() ? QString() : QFileInfo(e.iconFile).fileName()}, {"lastPlayed", e.lastPlayed}, {"added", e.added}, {"playSeconds", e.playSeconds} };
    }
    QSaveFile f(dir_ + "/library.json"); if (!f.open(QIODevice::WriteOnly)) return;
    f.write(QJsonDocument(QJsonObject{ {"version", 1}, {"sort", sort_}, {"folders", QJsonArray::fromStringList(folders_)}, {"games", g} }).toJson()); f.commit();
}
void LibraryModel::load() {
    all_.clear(); folders_.clear();
    QFile f(dir_ + "/library.json");
    if (f.open(QIODevice::ReadOnly)) {
        const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
        sort_ = o["sort"].toString("recent"); for (const auto& v : o["folders"].toArray()) folders_ << v.toString();
        for (const auto& v : o["games"].toArray()) {
            const QJsonObject j = v.toObject(); LibraryEntry e; RomInfo& i = e.info;
            i.path = j["path"].toString(); if (i.path.isEmpty()) continue;
            i.title = j["title"].toString(); i.series = j["series"].toString(); i.shortTitle = j["shortTitle"].toString(); i.publisher = j["publisher"].toString(); i.headerTitle = j["headerTitle"].toString();
            i.gameCode = j["gameCode"].toString(); i.makerCode = j["makerCode"].toString(); i.region = j["region"].toString(); i.revision = j["revision"].toInt(); i.unitCode = j["unitCode"].toInt();
            i.fileSize = j["fileSize"].toInteger(); i.chipSize = j["chipSize"].toInteger(); i.headerCrc = quint16(j["headerCrc"].toInt()); i.homebrew = j["homebrew"].toBool();
            for (const auto& s : j["banner"].toArray()) i.bannerLines << s.toString();
            for (const auto& s : j["warnings"].toArray()) i.warnings << s.toString();
            const QString ic = QFileInfo(j["icon"].toString()).fileName(); if (!ic.isEmpty()) e.iconFile = dir_ + "/library/icons/" + ic;
            e.lastPlayed = j["lastPlayed"].toInteger(); e.added = j["added"].toInteger(); e.playSeconds = j["playSeconds"].toDouble(); e.missing = !QFileInfo::exists(i.path);
            all_.push_back(e);
        }
    }
    rebuild(); emit foldersChanged(); emit filterChanged();
}
}
