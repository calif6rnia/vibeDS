// QML name `Profiles`. Identifies the game, resolves its profile (user > shipped > generic) and publishes an immutable ProfileRuntime.
#pragma once
#include "ProfileRuntime.h"
#include <QJsonObject>
#include <QObject>
#include <QStringList>
#include <QVariant>
#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
namespace duo {
class ProfileManager : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap current READ current NOTIFY runtimeChanged)   // id,name,author,summary,features,controls,specific,gameCode,revision,packStatus,packProgress,packInfo
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY enabledChanged)
    Q_PROPERTY(QVariantList list READ list NOTIFY listChanged)           // {id,name,author,summary,codes,source:"shipped"|"user",file,current,error}
    Q_PROPERTY(QVariantList packs READ packs NOTIFY packsChanged)        // {name,gameCode,sizeMB,path,current}
    Q_PROPERTY(QString packStatus READ packStatus NOTIFY packChanged)    // "none","building","ready","error"
    Q_PROPERTY(double packProgress READ packProgress NOTIFY packChanged)
    Q_PROPERTY(QString packStage READ packStage NOTIFY packChanged)
public:
    explicit ProfileManager(const QString& dataDir, QObject* parent = nullptr);
    ~ProfileManager() override;
    void setShippedDirs(const QStringList&);                             // tests; default: <exe>/profiles, source tree, :/profiles
    void identify(const QString& romPath);                               // GUI thread, header only
    bool prepare(const QString& romPath, std::function<void(float, const char*)> progress); // worker thread: builds or loads the pack
    void unload();                                                       // no game: runtime() == nullptr
    ProfilePtr runtime() const;                                          // thread-safe; nullptr when disabled or no game
    QVariantMap settingsMap() const;                                     // empty when disabled
    QVariantMap controlMap() const;                                      // InputManager::setGameMap format, empty when disabled
    bool hasProfile(const QString& code, int revision) const;            // a specific (non generic) profile exists
    bool enabled() const { return m_enabled; }
    void setEnabled(bool);
    QVariantMap current() const; QVariantList list() const; QVariantList packs() const;
    QString packStatus() const; double packProgress() const; QString packStage() const;
    void stopSearch(bool);                                               // true: a search for fonts in prepare() ends at once, without a result
    Q_INVOKABLE void buildPack();                                        // rebuild for the current game, in the background
    Q_INVOKABLE void removePack(const QString& path);
    Q_INVOKABLE void openFolder();                                       // user profile folder
    Q_INVOKABLE void reload();                                           // re-read the JSON files
    // Validation and inheritance, usable without a manager. Returns {} and fills errors when invalid.
    static QStringList validate(const QJsonObject&, const QString& file);
signals:
    void runtimeChanged(); void enabledChanged(); void notice(QString); void listChanged(); void packsChanged(); void packChanged();
private:
    struct Entry { QJsonObject json; QString id, file, error; bool user = false; };
    struct Impl; std::unique_ptr<Impl> d; std::atomic<bool> m_enabled{true};
};
}
