#include "RomInfo.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QRegularExpression>
#include <QSaveFile>
#include <archive.h>
#include <archive_entry.h>
#include <cstring>
namespace duo {
static quint16 rd16(const uchar* p) { return quint16(p[0] | p[1] << 8); }
static quint32 rd32(const uchar* p) { return quint32(p[0]) | quint32(p[1]) << 8 | quint32(p[2]) << 16 | quint32(p[3]) << 24; }
quint16 crc16(const uchar* p, size_t n, quint16 crc) {
    for (size_t i = 0; i < n; i++) { crc ^= p[i]; for (int b = 0; b < 8; b++) crc = crc & 1 ? (crc >> 1) ^ 0xA001 : crc >> 1; }
    return crc;
}
static QString makerName(const QString& c) {
    static const QHash<QString, QString> t = {
        {"01","Nintendo"},{"08","Capcom"},{"13","Electronic Arts Japan"},{"18","Hudson Soft"},{"20","Destination Software"},{"28","Kemco"},{"41","Ubisoft"},{"4F","Eidos"},{"4Q","Disney Interactive"},
        {"4Z","Crave"},{"51","Acclaim"},{"52","Activision"},{"54","Take-Two"},{"5D","Midway"},{"5G","Majesco"},{"64","LucasArts"},{"69","Electronic Arts"},{"6S","TDK Mediactive"},{"6V","JoWooD"},
        {"70","Atari"},{"78","THQ"},{"7D","Vivendi Universal"},{"7F","Kemco"},{"7J","Zoo Digital"},{"82","Namco"},{"8J","General Entertainment"},{"8P","Sega"},{"99","Marvelous"},{"9H","Bottom Up"},
        {"A4","Konami"},{"AF","Namco Bandai"},{"B2","Bandai"},{"C8","Koei"},{"DA","Tomy"},{"E9","Natsume"},{"EB","Atlus"},{"FH","Foreign Media Games"},{"FK","The Game Factory"},{"FR","Digital Tainment Pool"},
        {"G9","D3 Publisher"},{"GD","Square Enix"},{"GN","Oxygen Interactive"},{"GR","GSP"},{"GT","505 Games"},{"HF","Level-5"},{"JH","City Interactive"},{"KA","Majesco"},{"NK","Neko Entertainment"},{"RW","RedWagon"},
        {"WR","Warner Bros."},{"XJ","XSEED Games"} };
    return t.value(c);
}
static QString regionName(QChar r, uchar hdrRegion) {
    switch (r.toLatin1()) {
    case 'E': return "USA"; case 'P': return "Europe"; case 'J': return "Japan"; case 'K': return "Korea"; case 'C': return "China"; case 'D': return "Germany"; case 'F': return "France";
    case 'I': return "Italy"; case 'S': return "Spain"; case 'U': return "Australia"; case 'O': return "World"; case 'A': return "World"; case 'R': return "Russia"; case 'H': return "Netherlands";
    case 'M': return "Sweden"; case 'N': return "Norway"; case 'Q': return "Denmark"; case 'T': case 'V': return "USA/Europe"; case 'X': case 'Y': case 'Z': case 'W': case 'L': return "Europe";
    }
    return hdrRegion & 0x80 ? "China" : hdrRegion & 0x40 ? "Korea" : "";
}
static QImage decodeIcon(const uchar* tiles, const uchar* pal, bool hflip = false, bool vflip = false) {
    QRgb c[16];
    for (int i = 0; i < 16; i++) { const quint16 v = rd16(pal + i * 2); auto e = [](int x) { x &= 31; return x << 3 | x >> 2; }; c[i] = i ? qRgba(e(v), e(v >> 5), e(v >> 10), 255) : qRgba(0, 0, 0, 0); }
    QImage img(32, 32, QImage::Format_ARGB32);
    for (int t = 0; t < 16; t++) for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) {
        const uchar b = tiles[t * 32 + y * 4 + x / 2];
        img.setPixel((t % 4) * 8 + x, (t / 4) * 8 + y, c[x & 1 ? b >> 4 : b & 15]);
    }
    if (hflip || vflip) img = img.flipped((hflip ? Qt::Horizontal : Qt::Orientations()) | (vflip ? Qt::Vertical : Qt::Orientations()));
    return img;
}
static QString cleanAscii(const uchar* p, int n) { QString s; for (int i = 0; i < n && p[i]; i++) s += p[i] >= 32 && p[i] < 127 ? QChar(p[i]) : QChar('_'); return s.trimmed(); }

bool parseRom(const QString& path, RomInfo& r, QString* err) {
    auto fail = [&](const QString& m) { if (err) *err = m; return false; };
    r = RomInfo(); r.path = QDir::fromNativeSeparators(path);
    QFile f(path);
    if (!f.exists()) return fail("The file does not exist.");
    if (!f.open(QIODevice::ReadOnly)) return fail("The file cannot be opened: " + f.errorString());
    r.fileSize = f.size();
    if (r.fileSize < 0x200) return fail("This is not a Nintendo DS game: the file is too small to contain a header.");
    const QByteArray hb = f.read(0x200);
    if (hb.size() < 0x200) return fail("The file cannot be read: " + f.errorString());
    const uchar* h = reinterpret_cast<const uchar*>(hb.constData());
    r.headerCrc = rd16(h + 0x15E);
    const quint16 crc = crc16(h, 0x15E);
    if (crc != r.headerCrc)
        return fail(QString("This is not a valid Nintendo DS game: header checksum 0x%1 does not match 0x%2. The file is damaged or of another type.")
                        .arg(crc, 4, 16, QChar('0')).arg(r.headerCrc, 4, 16, QChar('0')));
    const quint32 a9off = rd32(h + 0x20), a9size = rd32(h + 0x2C), a7off = rd32(h + 0x30), a7size = rd32(h + 0x3C);
    if (a9off < 0x200 || !a9size || !a7size) return fail("This is not a valid Nintendo DS game: it has no program code.");
    if (qint64(a9off) + a9size > r.fileSize || qint64(a7off) + a7size > r.fileSize)
        return fail("The game file is incomplete: its program code lies beyond the end of the file.");
    r.headerTitle = cleanAscii(h, 12); r.gameCode = cleanAscii(h + 12, 4); r.makerCode = cleanAscii(h + 16, 2);
    r.unitCode = h[0x12]; r.chipSize = h[0x14] < 16 ? qint64(0x20000) << h[0x14] : 0; r.revision = h[0x1E];
    r.homebrew = r.gameCode.isEmpty() || r.gameCode == "####" || r.makerCode.isEmpty() || r.makerCode == "00" || a9off < 0x4000;
    r.region = r.homebrew ? QString() : regionName(r.gameCode.size() == 4 ? r.gameCode[3] : QChar(), h[0x1D]);
    const quint32 used = rd32(h + 0x80);
    if (used > r.fileSize && !r.homebrew)   // a trimmed dump still holds every used byte, so a commercial game this short has lost data
        return fail(QString("The game file is incomplete: it holds %1 of %2 MB. Copy or dump the game again.").arg(r.fileSize / 1048576.0, 0, 'f', 1).arg(used / 1048576.0, 0, 'f', 1));
    if (used > r.fileSize) r.warnings << "The file is shorter than its header states.";
    // banner
    const quint32 bo = rd32(h + 0x68);
    if (bo && qint64(bo) + 0x840 <= r.fileSize && f.seek(bo)) {
        const QByteArray bb = f.read(0x23C0); const uchar* b = reinterpret_cast<const uchar*>(bb.constData());
        r.bannerVersion = rd16(b);
        const int ver = r.bannerVersion & 0xFF;
        if (crc16(b + 0x20, 0x820) != rd16(b + 2)) r.warnings << "The banner checksum does not match.";
        if (ver >= 1 && ver <= 3) {
            r.hasBanner = true;
            r.icon = decodeIcon(b + 0x20, b + 0x220);
            if ((r.bannerVersion >> 8) == 1 && bb.size() >= 0x23C0 && crc16(b + 0x1240, 0x1180) == rd16(b + 8)) {
                const quint16 s = rd16(b + 0x2340);         // DSi animation: show its first frame
                if (s & 0xFF) r.icon = decodeIcon(b + 0x1240 + ((s >> 8) & 7) * 0x200, b + 0x2240 + ((s >> 11) & 7) * 0x20, s >> 14 & 1, s >> 15 & 1);
            }
            for (int lang : { 1, 0, 2, 3, 4, 5 }) {           // English first
                QString t; const uchar* p = b + 0x240 + lang * 0x100;
                for (int i = 0; i < 128; i++) { const quint16 c = rd16(p + i * 2); if (!c || c == 0xFFFF) break; t += QChar(c); }
                QStringList l; for (QString s : t.split('\n')) if (s = s.simplified(); !s.isEmpty()) l << s;
                if (!l.isEmpty()) { r.bannerLines = l; break; }
            }
        }
    } else r.warnings << "The game has no banner.";
    QStringList l = r.bannerLines;
    const QString known = r.homebrew ? QString() : makerName(r.makerCode);
    if (r.homebrew) {
        r.title = r.shortTitle = l.value(0, r.headerTitle); if (r.title.endsWith(".nds", Qt::CaseInsensitive)) r.title = r.shortTitle = r.title.chopped(4);
        r.publisher = "Homebrew";
    } else {
        if (l.size() >= 2) { r.publisher = l.takeLast(); }
        if (r.publisher.isEmpty()) r.publisher = known;
        if (l.size() >= 2) { r.series = l[0]; r.shortTitle = l.mid(1).join(' '); if (r.series.endsWith(':')) r.series.chop(1); r.series = r.series.trimmed(); r.title = r.series + ": " + r.shortTitle; }
        else {
            r.title = r.shortTitle = l.value(0);
            if (const int c = r.title.indexOf(": "); c > 0) { r.series = r.title.left(c).trimmed(); r.shortTitle = r.title.mid(c + 2).trimmed(); }
        }
    }
    if (r.title.isEmpty()) r.title = r.shortTitle = r.headerTitle.isEmpty() ? QFileInfo(path).completeBaseName() : r.headerTitle;
    if (r.publisher.isEmpty()) r.publisher = r.makerCode.isEmpty() ? "Unknown" : "Maker " + r.makerCode;
    if (r.icon.isNull()) { r.icon = QImage(32, 32, QImage::Format_ARGB32); r.icon.fill(Qt::transparent); }
    return true;
}
QImage scaledIcon(const QImage& i, int f) { return i.scaled(i.width() * f, i.height() * f, Qt::IgnoreAspectRatio, Qt::FastTransformation); }
QString saveBaseName(const RomInfo& i) {
    QString t = i.homebrew || i.headerTitle.isEmpty() ? QFileInfo(i.path).completeBaseName() : i.title;
    t.replace(QRegularExpression("[^A-Za-z0-9 _-]"), ""); t = t.simplified().replace(' ', '_').left(60); if (t.isEmpty()) t = "game";
    QString c = i.gameCode; c.replace(QRegularExpression("[^A-Za-z0-9]"), "");
    return (c.isEmpty() ? QString("HOMEBREW") : c) + "_" + t;
}
QString importSaveFile(const QString& from, const QString& to) {
    QFile f(from); if (!f.open(QIODevice::ReadOnly)) return "The save cannot be opened: " + f.errorString();
    if (f.size() > 64 * 1024 * 1024) return "The save is too large to be a Nintendo DS save.";
    QByteArray d = f.readAll();
    const int foot = d.lastIndexOf("|<--Snip above here to create a raw sav by excluding this DeSmuME savedata footer:");
    if (foot >= 0 && foot > d.size() - 512) d.truncate(foot);
    if (d.isEmpty()) return "The save is empty.";
    QDir().mkpath(QFileInfo(to).absolutePath());
    QSaveFile o(to); if (!o.open(QIODevice::WriteOnly) || o.write(d) != d.size() || !o.commit()) return "The save cannot be written: " + o.errorString();
    return {};
}
QString prepareSavePath(const QString& dataDir, const RomInfo& i, QString* importedFrom, QString* err) {
    const QString dst = dataDir + "/saves/" + saveBaseName(i) + ".sav";
    QDir().mkpath(dataDir + "/saves");
    if (QFileInfo::exists(dst)) return dst;
    const QFileInfo rf(i.path); const QString base = rf.absolutePath() + "/" + rf.completeBaseName();
    for (const QString& c : { base + ".sav", base + ".dsv", rf.absoluteFilePath() + ".sav" }) if (QFileInfo::exists(c)) {
        const QString e = importSaveFile(c, dst);
        if (e.isEmpty()) { if (importedFrom) *importedFrom = c; break; }
        if (err) *err = e;
    }
    return dst;
}
QStringList extractRomsFromArchive(const QString& path, const QString& outDir, QString* err) {
    QStringList res; QString e;
    archive* a = archive_read_new(); archive_read_support_filter_all(a); archive_read_support_format_all(a);
    if (archive_read_open_filename_w(a, reinterpret_cast<const wchar_t*>(QDir::toNativeSeparators(path).utf16()), 65536) != ARCHIVE_OK) {
        e = QString("The archive cannot be opened: ") + archive_error_string(a); archive_read_free(a); if (err) *err = e; return res;
    }
    archive_entry* en; int rc;
    while ((rc = archive_read_next_header(a, &en)) == ARCHIVE_OK || rc == ARCHIVE_WARN) {
        const wchar_t* w = archive_entry_pathname_w(en); const char* u = archive_entry_pathname_utf8(en);
        const QString inner = w ? QString::fromWCharArray(w) : QString::fromUtf8(u ? u : "");
        QString name = QFileInfo(QString(inner).replace('\\', '/')).fileName();             // file name only: no path can leave outDir
        name.replace(QRegularExpression("[<>:\"/\\\\|?*\\x00-\\x1f]"), "_");
        const QString ext = QFileInfo(name).suffix().toLower();
        if (archive_entry_filetype(en) != AE_IFREG || (ext != "nds" && ext != "srl" && ext != "dsi")) { archive_read_data_skip(a); continue; }
        QDir().mkpath(outDir); const QString dst = outDir + "/" + name;
        QSaveFile o(dst); if (!o.open(QIODevice::WriteOnly)) { e = "Cannot write " + dst; continue; }
        const void* buf; size_t n; la_int64_t off; qint64 total = 0; int r2; bool bad = false;
        while ((r2 = archive_read_data_block(a, &buf, &n, &off)) == ARCHIVE_OK) {
            if (off > total) { o.seek(off); }
            total = off + qint64(n);
            if (total > (qint64(1) << 30)) { bad = true; e = "The file in the archive is larger than any Nintendo DS game."; break; }
            if (o.write(static_cast<const char*>(buf), qint64(n)) != qint64(n)) { bad = true; e = "Cannot write " + dst; break; }
        }
        if (!bad && r2 != ARCHIVE_EOF) { bad = true; e = QString("The archive is damaged: ") + (archive_error_string(a) ? archive_error_string(a) : ""); }
        if (bad) o.cancelWriting(); else if (o.commit()) res << dst; else e = "Cannot write " + dst;
    }
    if (rc != ARCHIVE_EOF && res.isEmpty() && e.isEmpty()) e = QString("The archive is damaged: ") + (archive_error_string(a) ? archive_error_string(a) : "");
    archive_read_free(a);
    if (res.isEmpty() && e.isEmpty()) e = "The archive contains no Nintendo DS game.";
    if (err) *err = e;
    return res;
}
}
