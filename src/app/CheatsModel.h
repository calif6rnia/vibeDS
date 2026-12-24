#pragma once
#include <QAbstractListModel>
#include <array>
#include <vector>
#include <functional>
namespace duo {
// QML `Cheats`: Action Replay codes per game. Roles: name, code, enabled, valid
class CheatsModel : public QAbstractListModel {
Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY changed)
    Q_PROPERTY(int activeCount READ activeCount NOTIFY changed)
    Q_PROPERTY(bool available READ available NOTIFY changed)
public:
    using Codes=std::vector<std::array<uint32_t,2>>;
    CheatsModel(const QString& dataDir,QObject* p=nullptr);
    std::function<void(const Codes&)> apply;
    void setGame(const QString& code);
    int count() const { return int(v.size()); } int activeCount() const; bool available() const { return !game.isEmpty(); }
    int rowCount(const QModelIndex& ={}) const override { return count(); } QVariant data(const QModelIndex&,int) const override; QHash<int,QByteArray> roleNames() const override;
    Q_INVOKABLE QString add(const QString& name,const QString& code);      // "" on success, else the error
    Q_INVOKABLE QString edit(int i,const QString& name,const QString& code);
    Q_INVOKABLE void remove(int i); Q_INVOKABLE void setEnabled(int i,bool on);
    static bool parse(const QString& text,Codes* out,QString* err);
    Codes active() const;
signals: void changed();
private: struct E{ QString name,code; bool on; }; std::vector<E> v; QString dir,game; void save(); void push(); };
}
