#include "CheatsModel.h"
#include <QFile>
#include <QSaveFile>
#include <QDir>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QRegularExpression>
namespace duo {
CheatsModel::CheatsModel(const QString& d,QObject* p):QAbstractListModel(p),dir(d+"/cheats"){ QDir().mkpath(dir); }
bool CheatsModel::parse(const QString& t,Codes* o,QString* e){ static const QRegularExpression ws("\\s+"), hex("^[0-9A-Fa-f]{8}$"); const auto w=t.split(ws,Qt::SkipEmptyParts); if(w.isEmpty()||w.size()%2){ if(e)*e="A code is made of pairs of 8-digit hexadecimal numbers."; return false; } for(int i=0;i<w.size();i+=2){ if(!hex.match(w[i]).hasMatch()||!hex.match(w[i+1]).hasMatch()){ if(e)*e=QString("“%1 %2” is not a valid code line.").arg(w[i],w[i+1]); return false; } if(o) o->push_back({w[i].toUInt(nullptr,16),w[i+1].toUInt(nullptr,16)}); } return true; }
void CheatsModel::setGame(const QString& g){ beginResetModel(); game=g; v.clear(); QFile f(dir+"/"+g+".json"); if(!g.isEmpty()&&f.open(QIODevice::ReadOnly)) for(auto x:QJsonDocument::fromJson(f.readAll()).array()){ auto o=x.toObject(); v.push_back({o["name"].toString(),o["code"].toString(),o["enabled"].toBool()}); } endResetModel(); emit changed(); push(); }
int CheatsModel::activeCount() const { int n=0; for(auto& e:v) n+=e.on; return n; }
CheatsModel::Codes CheatsModel::active() const { Codes c; for(auto& e:v) if(e.on) parse(e.code,&c,nullptr); return c; }
void CheatsModel::push(){ if(apply) apply(active()); }
void CheatsModel::save(){ if(game.isEmpty()) return; QJsonArray a; for(auto& e:v) a.append(QJsonObject{{"name",e.name},{"code",e.code},{"enabled",e.on}}); QSaveFile f(dir+"/"+game+".json"); if(f.open(QIODevice::WriteOnly)){ f.write(QJsonDocument(a).toJson()); f.commit(); } }
QVariant CheatsModel::data(const QModelIndex& i,int r) const { if(i.row()<0||i.row()>=count()) return {}; auto& e=v[i.row()]; switch(r){ case Qt::UserRole: return e.name; case Qt::UserRole+1: return e.code; case Qt::UserRole+2: return e.on; case Qt::UserRole+3: return parse(e.code,nullptr,nullptr);} return {}; }
QHash<int,QByteArray> CheatsModel::roleNames() const { return {{Qt::UserRole,"name"},{Qt::UserRole+1,"code"},{Qt::UserRole+2,"enabled"},{Qt::UserRole+3,"valid"}}; }
QString CheatsModel::add(const QString& n,const QString& c){ if(game.isEmpty()) return "Start a game first."; QString e; if(!parse(c,nullptr,&e)) return e; beginInsertRows({},count(),count()); v.push_back({n.trimmed().isEmpty()?QString("Code %1").arg(count()+1):n.trimmed(),c.trimmed(),true}); endInsertRows(); save(); push(); emit changed(); return {}; }
QString CheatsModel::edit(int i,const QString& n,const QString& c){ if(i<0||i>=count()) return "No such code."; QString e; if(!parse(c,nullptr,&e)) return e; v[i].name=n; v[i].code=c.trimmed(); emit dataChanged(index(i),index(i)); save(); push(); emit changed(); return {}; }
void CheatsModel::remove(int i){ if(i<0||i>=count()) return; beginRemoveRows({},i,i); v.erase(v.begin()+i); endRemoveRows(); save(); push(); emit changed(); }
void CheatsModel::setEnabled(int i,bool on){ if(i<0||i>=count()||v[i].on==on) return; v[i].on=on; emit dataChanged(index(i),index(i)); save(); push(); emit changed(); }
}
