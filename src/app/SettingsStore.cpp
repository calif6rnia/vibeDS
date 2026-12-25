#include "SettingsStore.h"
#include "shared/Styles.h"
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
static const Style* styleOf(const QString& id){ for(auto& s:styles()) if(id==s.id) return &s; return nullptr; }
static bool isStyleKey(const QString& k){ for(auto& s:styles()) if(s.values.contains(k)) return true; return false; }
// A style picked without a game is for every game that has none of its own: there it comes before the profile, in a game with its own style it does not count at all.
QVariant SettingsStore::effective(const QString& k) const { if(game.contains(k)) return game[k]; const Style* g=styleOf(global.value("gfx_style").toString()); const bool ofStyle=g&&g->values.contains(k)&&global.contains(k),own=game.contains("gfx_style");
    if(ofStyle&&!own) return global[k]; if(prof.contains(k)) return prof[k]; if(global.contains(k)&&!ofStyle) return global[k]; return defs.value(k); }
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
    if(!code.isEmpty() && !ui && (perGame || game.contains(k) || prof.contains(k) || k=="gfx_auto_font" || (game.contains("gfx_style")&&isStyleKey(k)) || (k=="disp_pip"&&prof.contains("disp_pip_auto")))) game[k]=c; else { global[k]=c; }
    QMetaObject::invokeMethod(this,[this,k]{ rebuild(); ++rev; emit changed(k); emit overridesChanged(); },Qt::QueuedConnection);
    queueSave(); return c; }
void SettingsStore::setScope(const QString& s){ bool g=(s=="game")&&!code.isEmpty(); if(g==perGame) return; perGame=g; emit scopeChanged(); }
void SettingsStore::setGame(const QString& c){ if(c==code) return; flush(); code=c; game.clear(); prof.clear(); if(code.isEmpty()) perGame=false;
    if(!code.isEmpty()) for(auto m=readMap(dir+"/games/"+code+".json"); auto [k,v]:m.asKeyValueRange()) if(defs.contains(k)) game[k]=coerce(v,defs[k]);
    for(auto& k:defs.keys()) refresh(k); rebuild(); ++rev; emit scopeChanged(); emit overridesChanged(); }
void SettingsStore::setProfileValues(const QVariantMap& m){ prof.clear(); for(auto [k,v]:m.asKeyValueRange()) if(defs.contains(k)) prof[k]=coerce(v,defs[k]); for(auto& k:defs.keys()) refresh(k); rebuild(); ++rev; emit overridesChanged(); }
void SettingsStore::reset(const QString& k){ if(game.contains(k)) game.remove(k); else global.remove(k); refresh(k); rebuild(); ++rev; emit overridesChanged(); queueSave(); }
void SettingsStore::resetAll(const QString& p){ for(auto& k:defs.keys()) if(k.startsWith(p)){ if(perGame) game.remove(k); else { global.remove(k); game.remove(k);} refresh(k);} rebuild(); ++rev; emit overridesChanged(); queueSave(); }
QVariantList SettingsStore::styleList() const { QVariantList l; for(auto& s:styles()) l.append(QVariantMap{{"id",s.id},{"name",s.name},{"text",s.text}}); return l; }
void SettingsStore::applyStyle(const QString& id){ const Style* s=styleOf(id); if(!s) return; QStringList keys; for(auto& t:styles()) for(auto& k:t.values.keys()) if(!keys.contains(k)) keys<<k; keys<<"gfx_style";
    QVariantMap& to=code.isEmpty()?global:game; for(auto& k:keys) to.remove(k); for(auto [k,v]:s->values.asKeyValueRange()) if(defs.contains(k)) to[k]=coerce(v,defs[k]); if(!id.isEmpty()||(&to==&game&&!global.value("gfx_style").toString().isEmpty())) to["gfx_style"]=id;
    for(auto& k:keys) refresh(k); rebuild(); ++rev; emit overridesChanged(); queueSave(); }
bool SettingsStore::styleChanged() const { const Style* s=styleOf(effective("gfx_style").toString()); if(!s) return false; const QVariantMap& at=game.contains("gfx_style")||!code.isEmpty()?game:global;
    if(s->values.isEmpty()){ for(auto& t:styles()) for(auto& k:t.values.keys()) if(at.contains(k)) return true; return false; } for(auto [k,v]:s->values.asKeyValueRange()) if(effective(k)!=coerce(v,defs[k])) return true; return false; }
void SettingsStore::clearOverrides(){ game.clear(); for(auto& k:defs.keys()) refresh(k); rebuild(); ++rev; emit overridesChanged(); queueSave(); }
void SettingsStore::queueSave(){ QMetaObject::invokeMethod(&saveTimer,qOverload<>(&QTimer::start),Qt::QueuedConnection); }
void SettingsStore::flush(){ writeMap(dir+"/settings.json",global); if(!code.isEmpty()){ const QString p=dir+"/games/"+code+".json"; if(game.isEmpty()) QFile::remove(p); else writeMap(p,game);} }
}
