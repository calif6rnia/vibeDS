// Game library. QML name: `Library`.
#pragma once
#include "RomInfo.h"
#include <QAbstractListModel>
#include <QUrl>
#include <QVariantMap>
#include <atomic>
#include <functional>
#include <thread>
#include <vector>
namespace duo {
struct LibraryEntry { RomInfo info; QString iconFile; qint64 lastPlayed = 0, added = 0; double playSeconds = 0; bool missing = false; };
class LibraryModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(bool scanning READ scanning NOTIFY scanningChanged)
    Q_PROPERTY(double scanProgress READ scanProgress NOTIFY scanProgressChanged)
    Q_PROPERTY(QString scanStatus READ scanStatus NOTIFY scanProgressChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(int totalCount READ totalCount NOTIFY countChanged)
    Q_PROPERTY(QString searchText READ searchText WRITE setSearchText NOTIFY filterChanged)
    Q_PROPERTY(QString sortBy READ sortBy WRITE setSortBy NOTIFY filterChanged)   // recent | title | publisher | playtime | size | added
    Q_PROPERTY(QStringList folders READ folders NOTIFY foldersChanged)
public:
    enum Role { PathRole = Qt::UserRole + 1, TitleRole, SubtitleRole, PublisherRole, GameCodeRole, RegionRole, RevisionRole, SizeRole, IconRole,
                LastPlayedRole, HasProfileRole, PlayMinutesRole, MissingRole, SeriesRole, ShortTitleRole, LastPlayedTextRole, HomebrewRole };
    explicit LibraryModel(QObject* parent = nullptr);
    ~LibraryModel() override;
    void setDataDir(const QString& dir);                      // loads <dir>/library.json
    std::function<bool(const QString& code, int revision)> hasProfile;   // set by the app; call profilesChanged() after changes
    int rowCount(const QModelIndex& = {}) const override; QVariant data(const QModelIndex&, int) const override;
    QHash<int, QByteArray> roleNames() const override;
    Q_INVOKABLE bool importRom(const QUrl& url);              // .nds .srl .dsi .zip .7z or a folder; false + importFailed() on error
    Q_INVOKABLE void addFolder(const QUrl& url);              // recursive, worker thread
    Q_INVOKABLE void removeFolder(const QString& path);
    Q_INVOKABLE void rescan();
    Q_INVOKABLE void cancelScan();
    Q_INVOKABLE void remove(int index);                       // forgets the entry; files stay
    Q_INVOKABLE QVariantMap info(int index) const;
    Q_INVOKABLE QVariantMap infoForPath(const QString& path) const;
    Q_INVOKABLE int indexOfPath(const QString& path) const;
    Q_INVOKABLE void recordLaunch(const QString& path);
    Q_INVOKABLE void addPlayTime(const QString& path, double seconds);
    Q_INVOKABLE void refreshMissing();
    void profilesChanged();
    // Save file to use for this ROM (creates <dataDir>/saves, copies in a neighbouring save on first launch)
    QString savePathFor(const QString& romPath, QString* importedFrom = nullptr, QString* err = nullptr);
    bool scanning() const { return scanning_; } double scanProgress() const { return progress_; } QString scanStatus() const { return status_; }
    int count() const { return (int)view_.size(); } int totalCount() const { return (int)all_.size(); }
    QString searchText() const { return search_; } void setSearchText(const QString&);
    QString sortBy() const { return sort_; } void setSortBy(const QString&);
    QStringList folders() const { return folders_; }
signals:
    void scanningChanged(); void scanProgressChanged(); void countChanged(); void filterChanged(); void foldersChanged();
    void importFailed(QString file, QString reason); void imported(QString path, QString title); void scanFinished(int added, int rejected);
private:
    bool addParsed(const RomInfo& info, bool announce); int findPath(const QString& p) const; QVariantMap toMap(const LibraryEntry&) const;
    QString storeIcon(const RomInfo&) const; void rebuild(); void load(); void save() const; void startScan(const QStringList& roots); void joinWorker();
    std::vector<LibraryEntry> all_; std::vector<int> view_; QString dir_, search_, sort_ = "recent", status_; QStringList folders_, pending_;
    bool scanning_ = false; double progress_ = 0; std::thread worker_; std::atomic<bool> cancel_{false};
};
}
