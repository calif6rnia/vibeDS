// LINK: library shared
#include "library/LibraryModel.h"
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include "signal_log.h"
#include <QTemporaryDir>
#include <QUrl>
#include <archive.h>
#include <archive_entry.h>
#include <cstdio>
using namespace duo;
static int g_ok = 0, g_bad = 0;
#define CHECK(c, ...) do { if (c) g_ok++; else { g_bad++; std::printf("FAIL line %d %s  ", __LINE__, #c); std::printf(__VA_ARGS__); std::puts(""); } } while (0)
static void put(const QString& p, const QByteArray& d) { QFile f(p); if (f.open(QIODevice::WriteOnly)) f.write(d); }
static QByteArray get(const QString& p) { QFile f(p); return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray(); }
int main(int c, char** v) {
    QCoreApplication app(c, v);
    const QString root = c > 1 ? QString::fromLocal8Bit(v[1]) : QStringLiteral("..");
    const QString rom = root + "/Animal Crossing - Wild World (USA).nds", hb = root + "/build_logs/homebrew", out = root + "/build_logs/library";
    QDir().mkpath(out); QTemporaryDir td; const QString T = td.path();
    RomInfo i; QString e;
    CHECK(crc16(reinterpret_cast<const uchar*>("123456789"), 9) == 0x4B37, "CRC16 check value");
    const QDateTime mt = QFileInfo(rom).lastModified(); const QStringList beside = QFileInfo(rom).dir().entryList(QDir::AllEntries | QDir::NoDotAndDotDot);
    CHECK(parseRom(rom, i, &e), "%s", qPrintable(e));
    std::printf("title='%s' series='%s' short='%s' publisher='%s' code=%s maker=%s region=%s rev=%d size=%lld crc=%04X warnings=%lld save=%s\n", qPrintable(i.title), qPrintable(i.series), qPrintable(i.shortTitle), qPrintable(i.publisher), qPrintable(i.gameCode), qPrintable(i.makerCode), qPrintable(i.region), i.revision, (long long)i.fileSize, i.headerCrc, (long long)i.warnings.size(), qPrintable(saveBaseName(i)));
    CHECK(i.title == "Animal Crossing: Wild World", "title"); CHECK(i.publisher == "Nintendo", "publisher"); CHECK(i.series == "Animal Crossing" && i.shortTitle == "Wild World", "series"); CHECK(i.gameCode == "ADME", "code"); CHECK(i.region == "USA", "region"); CHECK(!i.homebrew && i.hasBanner, "banner");
    CHECK(i.icon.size() == QSize(32, 32) && scaledIcon(i.icon).size() == QSize(128, 128), "icon"); CHECK(scaledIcon(i.icon, 4).save(out + "/ADME_icon.png"), "icon png");
    for (const QString& f : QDir(hb).entryList({ "*.nds" })) { RomInfo h; CHECK(parseRom(hb + "/" + f, h, &e) && h.homebrew && !h.title.isEmpty(), "%s %s", qPrintable(f), qPrintable(e)); std::printf("homebrew %s -> '%s'\n", qPrintable(f), qPrintable(h.title)); scaledIcon(h.icon).save(out + "/" + QFileInfo(f).baseName() + "_icon.png"); }
    // invalid files
    const QByteArray good = get(hb + "/Textured_Cube.nds"); CHECK(good.size() > 0x8000, "homebrew rom present");
    put(T + "/tiny.nds", "hello"); CHECK(!parseRom(T + "/tiny.nds", i, &e) && e.contains("too small"), "%s", qPrintable(e));
    QByteArray b = good; b[0x25] = char(b[0x25] ^ 0x40); put(T + "/bad.nds", b); CHECK(!parseRom(T + "/bad.nds", i, &e) && e.contains("checksum"), "%s", qPrintable(e)); std::printf("bad header: %s\n", qPrintable(e));
    put(T + "/zero.nds", QByteArray(100000, 0)); CHECK(!parseRom(T + "/zero.nds", i, &e), "all zero"); std::printf("zero file: %s\n", qPrintable(e));
    put(T + "/cut.nds", good.left(0x600)); CHECK(!parseRom(T + "/cut.nds", i, &e) && e.contains("incomplete"), "%s", qPrintable(e));
    CHECK(!parseRom(T + "/none.nds", i, &e), "missing");
    // animated DSi banner: synthesised on a homebrew ROM
    { QByteArray a = good; auto w16 = [&](int o, int x) { a[o] = char(x & 255); a[o + 1] = char(x >> 8); }; auto w32 = [&](int o, quint32 x) { w16(o, x & 0xFFFF); w16(o + 2, x >> 16); };
      const int bo = (a.size() + 511) & ~511; QByteArray bn(0x23C0, 0); const auto old = *reinterpret_cast<const quint32*>(good.constData() + 0x68); bn.replace(0, 0x840, good.mid(old, 0x840));
      bn[0] = 3; bn[1] = 1; for (int k = 0; k < 0x200; k++) bn[0x1240 + 2 * 0x200 + k] = 0x55; bn[0x2240 + 3 * 0x20 + 10] = 0x1F;   // bitmap 2, palette 3, colour 5 = red
      bn[0x2340] = 10; bn[0x2341] = char(2 | 3 << 3); const quint16 ac = crc16(reinterpret_cast<const uchar*>(bn.constData()) + 0x1240, 0x1180); bn[8] = char(ac); bn[9] = char(ac >> 8);
      a.resize(bo); a += bn; w32(0x68, bo); w16(0x15E, crc16(reinterpret_cast<const uchar*>(a.constData()), 0x15E)); put(T + "/anim.dsi", a);
      CHECK(parseRom(T + "/anim.dsi", i, &e) && i.icon.pixel(9, 20) == qRgba(255, 0, 0, 255), "%s %x", qPrintable(e), i.icon.pixel(9, 20)); }
    // library
    const QString data = T + "/data";
    { LibraryModel m; m.setDataDir(data); m.hasProfile = [](const QString& g, int) { return g == "ADME"; };
      SignalLog bad(&m, &LibraryModel::importFailed), fin(&m, &LibraryModel::scanFinished), pr(&m, &LibraryModel::scanProgressChanged);
      CHECK(m.importRom(QUrl::fromLocalFile(rom)) && m.rowCount() == 1, "import"); CHECK(m.importRom(QUrl::fromLocalFile(rom)) && m.rowCount() == 1, "no duplicate");
      CHECK(m.data(m.index(0), LibraryModel::HasProfileRole).toBool() && m.data(m.index(0), LibraryModel::SizeRole).toDouble() == 32, "roles"); CHECK(QFileInfo::exists(QUrl(m.info(0)["icon"].toString()).toLocalFile()), "icon url");
      CHECK(!m.importRom(QUrl::fromLocalFile(T + "/bad.nds")) && bad.count() == 1, "import error");
      QDir().mkpath(T + "/games/a/b"); QFile::copy(hb + "/Toon_Shading.nds", T + "/games/a/b/Toon_Shading.nds"); QFile::copy(hb + "/touch_test.nds", T + "/games/touch_test.nds"); QFile::copy(T + "/bad.nds", T + "/games/a/broken.nds"); put(T + "/games/readme.txt", "x");
      m.addFolder(QUrl::fromLocalFile(T + "/games")); CHECK(m.scanning(), "scanning"); QElapsedTimer t; t.start(); while (m.scanning() && t.elapsed() < 10000) app.processEvents(QEventLoop::WaitForMoreEvents, 50);
      CHECK(fin.count() == 1 && fin[0][0].toInt() == 2 && fin[0][1].toInt() == 1 && m.rowCount() == 3 && m.scanProgress() == 1 && pr.count() >= 4, "scan rows %d", m.rowCount());
      // zip import, with a hostile path
      { archive* z = archive_write_new(); archive_write_set_format_zip(z); archive_write_open_filename(z, (T + "/pack.zip").toLocal8Bit().constData());
        for (const char* n : { "../../evil/lesson.nds", "docs/readme.txt" }) { const QByteArray d = QByteArray(n).endsWith("nds") ? get(hb + "/lesson08.nds") : QByteArray("hi"); archive_entry* en = archive_entry_new(); archive_entry_set_pathname(en, n); archive_entry_set_size(en, d.size()); archive_entry_set_filetype(en, AE_IFREG); archive_entry_set_perm(en, 0644); archive_write_header(z, en); archive_write_data(z, d.constData(), d.size()); archive_entry_free(en); }
        archive_write_close(z); archive_write_free(z); }
      CHECK(m.importRom(QUrl::fromLocalFile(T + "/pack.zip")) && m.rowCount() == 4 && get(data + "/roms/pack/lesson.nds") == get(hb + "/lesson08.nds") && !QFileInfo::exists(T + "/evil/lesson.nds"), "zip");
      put(T + "/junk.zip", "not a zip at all"); CHECK(!m.importRom(QUrl::fromLocalFile(T + "/junk.zip")), "junk zip"); std::printf("junk zip: %s\n", qPrintable(bad.last()[1].toString()));
      m.recordLaunch(rom); m.addPlayTime(rom, 150); CHECK(m.info(0)["gameCode"] == "ADME" && m.info(0)["playMinutes"].toInt() == 2, "recent first");
      m.setSearchText("wild nint"); CHECK(m.rowCount() == 1, "search %d", m.rowCount()); m.setSearchText("zzz"); CHECK(m.rowCount() == 0, "no match"); m.setSearchText(""); m.setSortBy("title"); CHECK(m.rowCount() == 4 && m.info(0)["title"].toString().compare(m.info(1)["title"].toString(), Qt::CaseInsensitive) <= 0, "sort");
      // saves
      const QByteArray sv(8192, 'S'); put(T + "/games/touch_test.sav", sv); QString from; const QString sp = m.savePathFor(T + "/games/touch_test.nds", &from);
      CHECK(sp.startsWith(data + "/saves/") && get(sp) == sv && from.endsWith("touch_test.sav"), "%s", qPrintable(sp)); put(sp, "changed"); from.clear(); CHECK(m.savePathFor(T + "/games/touch_test.nds", &from) == sp && get(sp) == "changed" && from.isEmpty() && get(T + "/games/touch_test.sav") == sv, "never overwritten, original intact");
      QByteArray foot("|<--Snip above here to create a raw sav by excluding this DeSmuME savedata footer:"); foot += QByteArray(24, 1) + "|-DESMUME SAVE-|"; put(T + "/games/a/b/Toon_Shading.dsv", sv + foot); CHECK(get(m.savePathFor(T + "/games/a/b/Toon_Shading.nds")) == sv, "DeSmuME footer");
      std::printf("save path: %s\n", qPrintable(m.savePathFor(rom))); }
    QFile::remove(T + "/games/touch_test.nds");
    { LibraryModel m; m.setDataDir(data); const int t = m.indexOfPath(T + "/games/touch_test.nds"); CHECK(m.rowCount() == 4 && m.folders().size() == 1 && m.sortBy() == "title", "persisted"); CHECK(t >= 0 && m.info(t)["missing"].toBool(), "missing state");
      CHECK(m.infoForPath(rom)["playMinutes"].toInt() == 2 && m.infoForPath(rom)["lastPlayed"].toLongLong() > 0, "play time persists"); m.remove(t); CHECK(m.rowCount() == 3, "remove"); }
    { LibraryModel m; m.setDataDir(data); CHECK(m.rowCount() == 3, "remove persists"); }
    CHECK(QFileInfo(rom).lastModified() == mt && QFileInfo(rom).dir().entryList(QDir::AllEntries | QDir::NoDotAndDotDot).filter("Animal").size() == beside.filter("Animal").size(), "ROM untouched, nothing written beside it");
    std::printf("test_library: %d passed, %d failed\n", g_ok, g_bad); return g_bad != 0;
}
