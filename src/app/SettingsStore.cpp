#include "SettingsStore.h"
#include <QFile>
#include <QSaveFile>
#include <QDir>
#include <QJsonDocument>
namespace duo {
static QVariantMap readMap(const QString& p){ QFile f(p); if(!f.open(QIODevice::ReadOnly)) return {}; return QJsonDocument::fromJson(f.readAll()).object().toVariantMap(); }
static void writeMap(const QString& p,const QVariantMap& m){ QSaveFile f(p); if(!f.open(QIODevice::WriteOnly)) return; f.write(QJsonDocument(QJsonObject::fromVariantMap(m)).toJson()); f.commit(); }
CfgMap::CfgMap(SettingsStore* s):QQmlPropertyMap(this,nullptr),store(s){}
QVariant CfgMap::updateValue(const QString& k,const QVariant& v){ return store->write(k,v); }
QVariant SettingsStore::coerce(const QVariant& v,const QVariant& like){ QVariant r=v; if(!r.convert(like.metaType())) return like; if(like.typeId()==QMetaType::Double && !std::isfinite(r.toDouble())) return like; return r; }
SettingsStore::SettingsStore(const QString& d,QObject* p):QObject(p),cfg(new CfgMap(this)),dir(d){
    cfg->setParent(this);
#define X(t,k,v) defs.insert(QStringLiteral(#k), QVariant::fromValue<t>(t(v)));
    DUO_SETTINGS(X)
#undef X
    QDir().mkpath(dir+"/games");
    for(auto m=readMap(dir+"/settings.json"); auto [k,v]:m.asKeyValueRange()) if(defs.contains(k)) global[k]=coerce(v,defs[k]);
    for(auto [k,v]:defs.asKeyValueRange()) cfg->insert(k,effective(k));
    rebuild(); saveTimer.setSingleShot(true); saveTimer.setInterval(400); connect(&saveTimer,&QTimer::timeout,this,&SettingsStore::flush);
}
QVariant SettingsStore::effective(const QString& k) const { if(game.contains(k)) return game[k]; if(prof.contains(k)) return prof[k]; if(global.contains(k)) return global[k]; return defs.value(k); }
void SettingsStore::rebuild(){ Settings s;
#define X(t,k,v) s.k = effective(QStringLiteral(#k)).value<t>();
    DUO_SETTINGS(X)
#undef X
    if(game.contains("disp_pip")||global.contains("disp_pip")) s.disp_pip_auto=false;   // the user has decided: always on or always off
    { QMutexLocker l(&mx); snap=s; } emit snapshotChanged(); }
Settings SettingsStore::snapshot() const { QMutexLocker l(&mx); return snap; }
void SettingsStore::refresh(const QString& k){ const QVariant e=effective(k); if(cfg->value(k)!=e){ cfg->insert(k,e); emit cfg->valueChanged(k,e); emit changed(k);} }
QVariant SettingsStore::write(const QString& k,const QVariant& v){
    if(!defs.contains(k)) return v; const QVariant c=coerce(v,defs[k]);
    const bool ui = k.startsWith("ui_")||k.startsWith("snd_volume")||k=="snd_mute"||k=="disp_fullscreen"||k=="profile_enabled";
    // a value that the profile or a per-game override already decides must be changed at game level to have an effect
    if(!code.isEmpty() && !ui && (perGame || game.contains(k) || prof.contains(k) || (k=="disp_pip"&&prof.contains("disp_pip_auto")))) game[k]=c; else { global[k]=c; }
    QMetaObject::invokeMethod(this,[this,k]{ rebuild(); ++rev; emit changed(k); emit overridesChanged(); },Qt::QueuedConnection);
    queueSave(); return c; }
void SettingsStore::setScope(const QString& s){ bool g=(s=="game")&&!code.isEmpty(); if(g==perGame) return; perGame=g; emit scopeChanged(); }
void SettingsStore::setGame(const QString& c){ if(c==code) return; flush(); code=c; game.clear(); prof.clear(); if(code.isEmpty()) perGame=false;
    if(!code.isEmpty()) for(auto m=readMap(dir+"/games/"+code+".json"); auto [k,v]:m.asKeyValueRange()) if(defs.contains(k)) game[k]=coerce(v,defs[k]);
    for(auto& k:defs.keys()) refresh(k); rebuild(); ++rev; emit scopeChanged(); emit overridesChanged(); }
void SettingsStore::setProfileValues(const QVariantMap& m){ prof.clear(); for(auto [k,v]:m.asKeyValueRange()) if(defs.contains(k)) prof[k]=coerce(v,defs[k]); for(auto& k:defs.keys()) refresh(k); rebuild(); ++rev; emit overridesChanged(); }
void SettingsStore::reset(const QString& k){ if(game.contains(k)) game.remove(k); else global.remove(k); refresh(k); rebuild(); ++rev; emit overridesChanged(); queueSave(); }
void SettingsStore::resetAll(const QString& p){ for(auto& k:defs.keys()) if(k.startsWith(p)){ if(perGame) game.remove(k); else { global.remove(k); game.remove(k);} refresh(k);} rebuild(); ++rev; emit overridesChanged(); queueSave(); }
void SettingsStore::clearOverrides(){ game.clear(); for(auto& k:defs.keys()) refresh(k); rebuild(); ++rev; emit overridesChanged(); queueSave(); }
void SettingsStore::queueSave(){ QMetaObject::invokeMethod(&saveTimer,qOverload<>(&QTimer::start),Qt::QueuedConnection); }
void SettingsStore::flush(){ writeMap(dir+"/settings.json",global); if(!code.isEmpty()){ const QString p=dir+"/games/"+code+".json"; if(game.isEmpty()) QFile::remove(p); else writeMap(p,game);} }
}
