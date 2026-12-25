#pragma once
#include <QObject>
#include <QQmlPropertyMap>
#include <QJsonObject>
#include <QVariantMap>
#include <QMutex>
#include <QTimer>
#include "../shared/Settings.h"
namespace duo {
class SettingsStore;
class CfgMap : public QQmlPropertyMap {
Q_OBJECT
public: explicit CfgMap(SettingsStore* s); protected: QVariant updateValue(const QString& key, const QVariant& input) override;
private: SettingsStore* store; };
// default < global < profile < per-game override
class SettingsStore : public QObject {
Q_OBJECT
    Q_PROPERTY(QString scope READ scope WRITE setScope NOTIFY scopeChanged)
    Q_PROPERTY(int overrideCount READ overrideCount NOTIFY overridesChanged)
    Q_PROPERTY(QString gameCode READ gameCode NOTIFY scopeChanged)
    Q_PROPERTY(int revision READ revision NOTIFY overridesChanged)
public:
    SettingsStore(const QString& dataDir, QObject* parent=nullptr);
    CfgMap* map() { return cfg; }
    Settings snapshot() const;                         // thread-safe
    QString scope() const { return perGame?"game":"global"; }
    void setScope(const QString&);
    QString gameCode() const { return code; }
    int overrideCount() const { return game.size(); }
    int revision() const { return rev; }
    void setGame(const QString& code);                 // loads the per-game overrides ("" = none)
    void setProfileValues(const QVariantMap&);
    Q_INVOKABLE void reset(const QString& key);
    Q_INVOKABLE void resetAll(const QString& prefix);
    Q_INVOKABLE void clearOverrides();
    Q_INVOKABLE bool isOverridden(const QString& key) const { return game.contains(key); }
    Q_INVOKABLE void choose(const QString& k,const QVariant& v){ write(k,v); refresh(k); }   // like Cfg[k] = v, but also counts as the user's choice when the value is already v
    Q_INVOKABLE bool chosen(const QString& key) const { return game.contains(key)||global.contains(key); }   // the user has set it, for this game or for all
    Q_INVOKABLE bool fromProfile(const QString& key) const { return !game.contains(key)&&prof.contains(key); }
    Q_INVOKABLE QVariant defaultValue(const QString& key) const { return defs.value(key); }
    // Looks (Styles.h). In a game a style belongs to that game, otherwise it is for every game that has none of its own.
    Q_INVOKABLE QVariantList styleList() const;        // {id,name,text}
    Q_INVOKABLE void applyStyle(const QString& id);    // puts the values of the style in place of the ones another style or the user had set
    Q_INVOKABLE bool styleChanged() const;             // a value was changed after the style was picked
    QVariant write(const QString& key, const QVariant& v);  // from QML
    void flush();
signals:
    void changed(const QString& key); void scopeChanged(); void overridesChanged(); void snapshotChanged();
private:
    void refresh(const QString& key); void rebuild(); void queueSave(); QVariant effective(const QString&) const; static QVariant coerce(const QVariant& v,const QVariant& like);
    CfgMap* cfg; QString dir, code; bool perGame=false; int rev=0;
    QVariantMap defs, global, prof, game; mutable QMutex mx; Settings snap; QTimer saveTimer;
};
}
