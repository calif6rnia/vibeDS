#include "GbaSlot.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <archive.h>
#include <archive_entry.h>
#include "../core/SessionController.h"
namespace duo {
static QString hex(quint32 v) { return QString("%1").arg(v, 8, 16, QChar('0')).toUpper(); }
static QString local(const QUrl& u) { return u.isLocalFile() ? u.toLocalFile() : u.toString(); }
static QString clean(const QString& p) { return QDir::cleanPath(QFileInfo(p).absoluteFilePath()); }
static QString str(const std::string& s) { return QString::fromStdString(s); }
static QString upper(QString s) { if (s.startsWith("the ")) s = s.mid(4); if (!s.isEmpty()) s[0] = s[0].toUpper(); return s; }
static bool put(const QString& p, const std::vector<uint8_t>& b) { QDir().mkpath(QFileInfo(p).absolutePath()); QSaveFile f(p); return f.open(QIODevice::WriteOnly) && f.write((const char*)b.data(), qint64(b.size())) == qint64(b.size()) && f.commit(); }
static bool readSave(const QString& p, std::vector<uint8_t>& b, const GbaRomInfo& rom, std::string* err) {
    QFile f(p); if (!f.open(QIODevice::ReadOnly)) { *err = "The save file cannot be opened."; return false; }
    if (f.size() > 1 << 20) { *err = "This is not a GBA save: the file is larger than any GBA save."; return false; }
    const QByteArray d = f.readAll(); b.assign(d.begin(), d.end()); return fitGbaSave(b, rom, err);
}
// The first GBA game inside an archive
static bool fromArchive(const QString& path, std::vector<uint8_t>& out, QString* name, std::string* err) {
    archive* a = archive_read_new(); archive_read_support_filter_all(a); archive_read_support_format_all(a); bool found = false; *err = "The archive contains no GBA game (.gba).";
    if (archive_read_open_filename_w(a, reinterpret_cast<const wchar_t*>(QDir::toNativeSeparators(path).utf16()), 65536) != ARCHIVE_OK) *err = "The archive cannot be opened. It may be damaged.";
    else for (archive_entry* en; !found;) {
        const int rc = archive_read_next_header(a, &en); if (rc == ARCHIVE_EOF) break;
        if (rc != ARCHIVE_OK && rc != ARCHIVE_WARN) { *err = "The archive is damaged."; break; }
        const wchar_t* w = archive_entry_pathname_w(en); const char* u = archive_entry_pathname_utf8(en); const QFileInfo f(QString(w ? QString::fromWCharArray(w) : QString::fromUtf8(u ? u : "")).replace('\\', '/')); const QString ext = f.suffix().toLower();
        if (archive_entry_filetype(en) != AE_IFREG || (ext != "gba" && ext != "agb")) { archive_read_data_skip(a); continue; }
        out.clear(); uint8_t buf[65536]; la_ssize_t n; while ((n = archive_read_data(a, buf, sizeof buf)) > 0 && out.size() <= kGbaMaxSize) out.insert(out.end(), buf, buf + n);
        if (n < 0) { *err = "The archive is damaged or has a password."; break; }
        if (out.size() > kGbaMaxSize) { *err = "This is not a GBA game: the file in the archive is larger than the 32 MB a GBA cartridge can hold."; break; }
        *name = f.completeBaseName(); found = true;
    }
    archive_read_free(a); return found;
}
GbaSlot::GbaSlot(const QString& d, SessionController* s, QObject* p) : QObject(p), dir_(d), session_(s) { load(); connect(s, &SessionController::stateChanged, this, [this] { rev_++; emit changed(); }); }
const GbaSlot::Game* GbaSlot::game(quint32 crc) const { for (auto& g : games_) if (g.info.crc == crc) return &g; return nullptr; }
QString GbaSlot::savePath(const Game& g) const {
    QString n = str(g.info.code) + "_" + str(g.info.title); n.replace(QRegularExpression("[^A-Za-z0-9_-]"), "-"); return dir_ + "/saves/gba/" + n + "_" + hex(g.info.crc) + ".sav"; }
static QString keyFor(const std::function<QString(const QString&)>& f, const QString& rom) { const QString k = f ? f(rom) : QString(); return k.isEmpty() ? clean(rom).toLower() : k; }
GbaSlot::Choice GbaSlot::choice(const QString& rom) const { if (rom.isEmpty()) return {}; const auto i = slots_.find(keyFor(gameKey, rom)); return i == slots_.end() ? Choice{} : i->second; }
bool GbaSlot::fail(const QString& t) { error_ = t; rev_++; emit changed(); emit notice(t); return false; }
void GbaSlot::done(const QString& t) { error_.clear(); rev_++; store(); emit changed(); if (!t.isEmpty()) emit notice(t); }
GbaCard GbaSlot::cardFor(const QString& rom) const {
    QMutexLocker l(&mx_); const Choice c = choice(rom); GbaCard r; r.kind = c.kind; if (c.kind != GbaCard::Game) return r;
    r.crc = c.crc; if (const Game* g = game(c.crc)) { r.rom = g->path.toStdString(); r.save = savePath(*g).toStdString(); r.title = g->info.title; r.code = g->info.code; } return r;
}
bool GbaSlot::find(GbaCard& c, std::string* err) const {
    if (c.kind != GbaCard::Game) return true;
    QMutexLocker l(&mx_); const Game* g = game(c.crc); if (g && QFile::exists(g->path)) { c.rom = g->path.toStdString(); return true; }
    if (err) *err = "It was recorded with " + c.name() + " in the GBA slot, and that file " + (g ? "is not where it was." : "is not known here.") + " Add the same GBA file on the System page first."; return false;
}
QVariantList GbaSlot::games() const { QMutexLocker l(&mx_); QVariantList r; for (auto& g : games_) r << QVariantMap{{"id", hex(g.info.crc)}, {"title", str(g.info.title)}, {"code", str(g.info.code)}, {"file", g.path}, {"missing", !QFile::exists(g.path)}}; return r; }
QVariantMap GbaSlot::card(const QString& rom) const {
    QMutexLocker l(&mx_); const GbaCard c = cardFor(rom); QVariantMap m{{"kind", c.kind}, {"name", c.kind ? upper(str(c.name())) : QString("Empty")}};
    if (c.kind == GbaCard::Game) {
        const Game* g = game(c.crc); m["id"] = hex(c.crc); m["title"] = str(c.title.empty() ? c.code : c.title); m["code"] = str(c.code); m["file"] = str(c.rom); const bool gone = !g || !QFile::exists(g->path); m["missing"] = gone;
        if (g) { const QString s = savePath(*g); m["save"] = s; m["hasSave"] = QFile::exists(s); m["saveText"] = g->info.saveSize ? QString("%1, %2 KB").arg(str(g->info.saveType)).arg(g->info.saveSize / 1024) : QString(); m["sizeKB"] = int(g->info.size / 1024); }
        m["warning"] = gone ? QString("The file has moved. The slot stays empty until you choose it again.") : g->info.logo ? QString() : QString("This file has no Nintendo logo in its header. Homebrew works without it; DS games may ignore the card.");
    }
    const bool run = !rom.isEmpty() && session_->running() && clean(session_->romPath()) == clean(rom); const GbaCard in = session_->gbaCard();
    m["running"] = run; m["inserted"] = !run ? QString() : in.kind ? upper(str(in.name())) : QString("Empty"); m["pending"] = run && !in.same(c); return m;
}
bool GbaSlot::choose(const QString& rom, int kind, const QString& id) {
    QMutexLocker l(&mx_); if (rom.isEmpty() || kind < 0 || kind > GbaCard::RumblePak) return false;
    Choice c = choice(rom); if (!id.isEmpty()) c.crc = id.toUInt(nullptr, 16); if (kind == GbaCard::Game && id.isEmpty() && !game(c.crc) && !games_.empty()) c.crc = games_.back().info.crc;
    if (kind == GbaCard::Game && !game(c.crc)) return fail("Choose a GBA game file first.");
    c.kind = kind; slots_[keyFor(gameKey, rom)] = c; l.unlock(); done({}); return true;
}
bool GbaSlot::addGame(const QString& rom, const QUrl& url) {
    if (rom.isEmpty()) return fail("Choose a DS game first.");
    const QString p = clean(local(url)), ext = QFileInfo(p).suffix().toLower(); std::vector<uint8_t> b; std::string e; Game g; g.path = p; QString inner;
    const bool packed = ext == "zip" || ext == "7z"; if (!(packed ? fromArchive(p, b, &inner, &e) : readGbaFile(p.toStdString(), b, &e)) || !checkGbaRom(b, g.info, &e)) return fail(str(e));
    if (packed) { inner.replace(QRegularExpression("[<>:\"/\\\\|?*\\x00-\\x1f]"), "_"); g.path = dir_ + "/roms/gba/" + inner.left(80) + "_" + hex(g.info.crc) + ".gba"; if (!put(g.path, b)) return fail("The GBA game could not be unpacked into the data folder."); }
    // A save beside the file is copied once; it is never written
    QString extra; const QString own = savePath(g), base = QFileInfo(p).absolutePath() + "/" + QFileInfo(p).completeBaseName();
    if (!QFile::exists(own)) for (const QString& s : {base + ".sav", base + ".srm", p + ".sav"}) if (QFile::exists(s)) { std::vector<uint8_t> v; std::string why; if (readSave(s, v, g.info, &why) && put(own, v)) extra = ". Its save was copied"; else extra = ". The save beside it was not used: " + str(why).chopped(why.empty() ? 0 : 1); break; }
    { QMutexLocker l(&mx_); bool known = false; for (auto& k : games_) if (k.info.crc == g.info.crc) { k = g; known = true; } if (!known) games_.push_back(g); slots_[keyFor(gameKey, rom)] = {GbaCard::Game, g.info.crc}; }
    done(QString("%1 is chosen for the GBA slot").arg(str(g.info.title.empty() ? g.info.code : g.info.title)) + extra); return true;
}
bool GbaSlot::importSave(const QString& rom, const QUrl& url) {
    const GbaCard c = cardFor(rom); const Game* g = c.kind == GbaCard::Game ? game(c.crc) : nullptr; if (!g) return fail("Choose a GBA game for the slot first.");
    std::vector<uint8_t> b; std::string e; if (!readSave(local(url), b, g->info, &e)) return fail(str(e));
    if (session_->running() && session_->gbaCard().same(c)) {     // the card is in use: its memory changes too
        bool ok = false; session_->invokeOnEmuSync([&](EmuSession& s) { ok = s.importGbaSave(b, &e); }); if (!ok) return fail(e.empty() ? QString("The save could not be imported.") : str(e));
    } else {
        const QString p = savePath(*g); auto bak = [&](int i) { return p + ".bak" + QString::number(i); };
        if (QFile::exists(p)) { QFile::remove(bak(3)); QFile::rename(bak(2), bak(3)); QFile::rename(bak(1), bak(2)); if (!QFile::copy(p, bak(1))) return fail("The save in use could not be backed up, so nothing was changed."); }
        if (!put(p, b)) return fail("The save could not be written to disk.");
    }
    done("Save of the GBA game imported"); return true;
}
void GbaSlot::load() {
    QFile f(dir_ + "/gba.json"); if (!f.open(QIODevice::ReadOnly)) return; const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    for (const auto& v : o["games"].toArray()) { const QJsonObject j = v.toObject(); Game g; g.path = j["path"].toString(); g.info.crc = j["crc"].toString().toUInt(nullptr, 16); g.info.title = j["title"].toString().toStdString(); g.info.code = j["code"].toString().toStdString(); g.info.maker = j["maker"].toString().toStdString();
        g.info.size = quint32(j["size"].toInteger()); g.info.saveType = j["saveType"].toString().toStdString(); g.info.saveSize = j["saveSize"].toInt(); g.info.logo = j["logo"].toBool(); if (!g.path.isEmpty() && g.info.crc) games_.push_back(g); }
    const QJsonObject s = o["slots"].toObject(); for (auto i = s.begin(); i != s.end(); ++i) { const QJsonObject j = i.value().toObject(); slots_[i.key()] = {std::clamp(j["kind"].toInt(), 0, 3), j["crc"].toString().toUInt(nullptr, 16)}; }
}
void GbaSlot::store() const {
    QMutexLocker l(&mx_); QJsonArray a; for (auto& g : games_) a << QJsonObject{{"path", g.path}, {"crc", hex(g.info.crc)}, {"title", str(g.info.title)}, {"code", str(g.info.code)}, {"maker", str(g.info.maker)}, {"size", qint64(g.info.size)}, {"saveType", str(g.info.saveType)}, {"saveSize", g.info.saveSize}, {"logo", g.info.logo}};
    QJsonObject s; for (auto& [k, c] : slots_) s[k] = QJsonObject{{"kind", c.kind}, {"crc", hex(c.crc)}};
    QSaveFile f(dir_ + "/gba.json"); if (f.open(QIODevice::WriteOnly)) { f.write(QJsonDocument(QJsonObject{{"version", 1}, {"games", a}, {"slots", s}}).toJson()); f.commit(); }
}
}
