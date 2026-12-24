// Nintendo DS ROM header and banner parsing. No QObject.
#pragma once
#include <QImage>
#include <QString>
#include <QStringList>
namespace duo {
struct RomInfo {
    QString path, title, series, shortTitle, publisher, headerTitle, gameCode, makerCode, region;
    QStringList bannerLines, warnings;
    int revision = 0, unitCode = 0;            // unit: 0 DS, 2 DS+DSi, 3 DSi
    qint64 fileSize = 0, chipSize = 0;
    quint16 headerCrc = 0, bannerVersion = 0;
    bool homebrew = false, hasBanner = false;
    QImage icon;                               // 32x32 ARGB32
};
quint16 crc16(const uchar* p, size_t n, quint16 crc = 0xFFFF);
bool parseRom(const QString& path, RomInfo& out, QString* err);
QImage scaledIcon(const QImage& icon, int factor = 4);    // nearest neighbour
QString saveBaseName(const RomInfo&);                     // <code>_<title>
// Save file used by the emulator, inside dataDir. A .sav/.dsv beside the ROM is copied in when no save exists yet; it is never written.
QString prepareSavePath(const QString& dataDir, const RomInfo& info, QString* importedFrom = nullptr, QString* err = nullptr);
QString importSaveFile(const QString& from, const QString& to);  // returns error text, empty on success; strips the DeSmuME footer
QStringList extractRomsFromArchive(const QString& archive, const QString& outDir, QString* err);
}
