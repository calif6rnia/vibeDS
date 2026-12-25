#include "ProfileManager.h"
#include "HiresText.h"
#include "MeshLibrary.h"
#include "../shared/Settings.h"
#include <QCoreApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <QUrl>
#include <thread>
namespace duo {
static std::string S(const QJsonValue& v){ return v.toString().toStdString(); }
static const std::map<QString,uint32_t>& tagNames(){ static const std::map<QString,uint32_t> m{{"foliage",TT_Foliage},{"terrain",TT_Terrain},{"ui",TT_UI},{"sky",TT_Sky},{"character",TT_Character},{"water",TT_Water},{"shadow",TT_Shadow},{"font",TT_Font},{"icon",TT_Icon},{"star",TT_Star},{"building",TT_Building},{"item",TT_Item}}; return m; }
static int filterId(const QJsonValue& v){ static const QStringList n{"nearest","bilinear","directional","kuwahara","fitted"}; return v.isString()?(int)n.indexOf(v.toString()):v.toInt(-1); }
static const std::map<QString,BillboardMode>& modes(){ static const std::map<QString,BillboardMode> m{{"auto",BillboardMode::Auto},{"flat",BillboardMode::Off},{"solid",BillboardMode::Solid},{"revolve",BillboardMode::Revolve},{"cross",BillboardMode::Cross}}; return m; }
static bool hashOf(const QJsonValue& v,uint64_t& h){ bool ok; h=v.toString().toULongLong(&ok,16); return ok; }
static const QMap<QString,QString>& settingTypes(){ static const QMap<QString,QString> m=[]{ QMap<QString,QString> t;
#define X(T,K,D) t[#K]=#T;
    DUO_SETTINGS(X)
#undef X
    return t; }(); return m; }
QStringList ProfileManager::validate(const QJsonObject& o,const QString& file)
{
    QStringList e; auto bad=[&](const QString& s){ e<<QFileInfo(file).fileName()+": "+s; };
    static const QStringList keys{"format","id","name","author","version","summary","features","extends","match","settings","controls","touch","camera","patches","textures","models","billboards","compose","pack","notes"};
    for(auto&k:o.keys()) if(!keys.contains(k)&&!k.startsWith("//")) bad("unknown key \""+k+"\"");
    if(o["format"].toInt()!=1) bad("\"format\" must be 1"); if(!QRegularExpression("^[a-z0-9_-]{2,40}$").match(o["id"].toString()).hasMatch()) bad("\"id\" must be 2-40 characters a-z 0-9 _ -"); if(o["name"].toString().isEmpty()) bad("\"name\" is missing");
    auto m=o["match"].toObject(); if(o["id"]!="default"&&m["codes"].toArray().isEmpty()) bad("\"match.codes\" must list at least one game code"); for(auto c:m["codes"].toArray()) if(c.toString().size()!=4) bad("game code \""+c.toString()+"\" must have 4 characters (? is a wildcard)");
    auto s=o["settings"].toObject(); for(auto&k:s.keys()){ if(!settingTypes().contains(k)){ bad("settings: unknown setting \""+k+"\""); continue; } auto t=settingTypes()[k]; bool ok=t=="bool"?s[k].isBool():t=="QString"?s[k].isString():s[k].isDouble(); if(!ok) bad("settings."+k+" must be "+(t=="bool"?"true or false":t=="QString"?"text":"a number")); }
    auto match=[&](const QJsonObject& r,const QString& w){ auto q=r["match"].toObject(); if(q.isEmpty()) bad(w+": \"match\" needs hash, name, palette, source or model"); for(auto&k:q.keys()) if(!QStringList{"hash","name","palette","source","model"}.contains(k)) bad(w+": unknown match key \""+k+"\""); uint64_t h; if(q.contains("hash")&&!hashOf(q["hash"],h)) bad(w+": hash must be hexadecimal"); };
    auto arr=[&](const char* k,auto f){ if(o.contains(k)&&!o[k].isArray()){ bad(QString("\"%1\" must be a list").arg(k)); return; } int i=0; for(auto v:o[k].toArray()) f(v.toObject(),QString("%1[%2]").arg(k).arg(i++)); };
    arr("textures",[&](QJsonObject r,QString w){ match(r,w); if(r.contains("filter")&&(filterId(r["filter"])<0||filterId(r["filter"])>4)) bad(w+": filter must be nearest, bilinear, directional, kuwahara, fitted or 0-4"); for(auto t:r["tags"].toArray()) if(!tagNames().count(t.toString())) bad(w+": unknown tag \""+t.toString()+"\""); });
    arr("models",[&](QJsonObject r,QString w){ match(r,w); if(!QStringList{"","none","normal","strong"}.contains(r["smoothing"].toString())) bad(w+": smoothing must be none, normal or strong"); });
    arr("billboards",[&](QJsonObject r,QString w){ match(r,w); if(!modes().count(r["mode"].toString())) bad(w+": mode must be auto, flat, solid, revolve or cross"); });
    arr("compose",[&](QJsonObject r,QString w){ if(r["id"].toString().isEmpty()) bad(w+": id is missing"); if(r["source"].toString()=="sky") return; if(r["source"].toString()!="other2d") bad(w+": source must be other2d or sky"); if(r["from"].toArray().size()!=4||r["to"].toArray().size()!=4) bad(w+": from and to need 4 numbers"); });
    arr("patches",[&](QJsonObject r,QString w){ if(r["codes"].toArray().isEmpty()) bad(w+": codes is empty"); for(auto c:r["codes"].toArray()) if(!QRegularExpression("^[0-9A-Fa-f]{8} [0-9A-Fa-f]{8}$").match(c.toString()).hasMatch()) bad(w+": code \""+c.toString()+"\" must look like XXXXXXXX YYYYYYYY"); });
    arr("controls",[&](QJsonObject r,QString w){ if(r["action"].toString().isEmpty()) bad(w+": action is missing"); });
    return e;
}
// child values win; objects merge, lists of rules append after the parent's (later rules win), scalars replace
static QJsonObject merge(const QJsonObject& p,const QJsonObject& c)
{
    QJsonObject r=p; for(auto it=c.begin();it!=c.end();++it){ const QString k=it.key(); if(it->isObject()&&r[k].isObject()&&k!="match") r[k]=merge(r[k].toObject(),it->toObject()); else if(it->isArray()&&QStringList{"textures","models","billboards"}.contains(k)&&r[k].isArray()){ QJsonArray a=r[k].toArray(); for(auto v:it->toArray()) a.append(v); r[k]=a; } else r[k]=*it; } return r;
}
struct ProfileManager::Impl {
    QString data; QStringList shipped; mutable std::mutex mx; std::vector<Entry> entries; std::mutex buildMx; std::atomic<bool> stop{false};
    QString rom; std::string code; int rev=0; uint32_t crc=0; Entry cur; QJsonObject eff; bool haveGame=false; ProfilePtr rt; PackPtr pack; QString packFile; std::shared_ptr<const HiresText> found; /* fonts that turned up in a game without a profile of its own */
    QString status="none",stage; double prog=0; std::thread worker;
    void scan(){ std::vector<Entry> v; auto add=[&](const QString& dir,bool user){ for(auto&f:QDir(dir).entryInfoList({"*.json"},QDir::Files,QDir::Name)){ Entry e; e.file=f.filePath(); e.user=user; QFile q(e.file); if(!q.open(QIODevice::ReadOnly)) continue; QJsonParseError pe; auto doc=QJsonDocument::fromJson(q.readAll(),&pe); if(pe.error!=QJsonParseError::NoError){ e.error=QString("%1: %2 at byte %3").arg(f.fileName(),pe.errorString()).arg(pe.offset); e.id=f.completeBaseName(); } else { e.json=doc.object(); e.id=e.json["id"].toString(f.completeBaseName()); e.error=validate(e.json,e.file).join("\n"); }
                if(e.error.isEmpty()) std::erase_if(v,[&](auto&o){return o.id==e.id&&(user||!o.user);}); v.push_back(e); } };
        for(auto&d:shipped) if(QFileInfo::exists(d+"/default.json")){ add(d,false); break; } add(data+"/profiles",true); std::lock_guard l(mx); entries=v; }
    QJsonObject resolve(const Entry& e,QString* err) const { QJsonObject r=e.json; QStringList seen{e.id}; QString p=e.json["extends"].toString(e.id=="default"?"":"default"); while(!p.isEmpty()){ if(seen.contains(p)){ if(err)*err="circular \"extends\": "+(seen<<p).join(" > "); break; } seen<<p; const Entry* q=nullptr; for(auto&x:entries) if(x.id==p&&x.error.isEmpty()) q=&x; if(!q){ if(err)*err="profile \""+e.id+"\" extends \""+p+"\", which is missing or invalid"; break; } r=merge(q->json,r); p=q->json["extends"].toString(q->id=="default"?"":"default"); } return r; }
    int score(const Entry& e,const std::string& c,int rv,uint32_t cr) const { if(!e.error.isEmpty()||e.id=="default") return -1; auto m=e.json["match"].toObject(); int best=-1; for(auto v:m["codes"].toArray()){ std::string p=S(v); if(p.size()!=4) continue; int s=0; for(int i=0;i<4&&s>=0;i++) s=p[i]==c[i]?s+2:p[i]=='?'?s:-1; best=std::max(best,s); } if(best<0) return -1;
        if(m.contains("revisions")){ if(!m["revisions"].toArray().contains(QJsonValue(rv))) return -1; best++; } if(m.contains("headerCrc")){ if(m["headerCrc"].toString().toUInt(nullptr,16)!=cr) return -1; best+=4; } return best*2+e.user; }
    const Entry* find(const std::string& c,int rv,uint32_t cr) const { const Entry*b=nullptr; int bs=-1; if(c.size()==4) for(auto&e:entries){ int s=score(e,c,rv,cr); if(s>bs){bs=s;b=&e;} } return b; }
    std::shared_ptr<ProfileRuntime> make(const QJsonObject& o,const PackPtr& pk) const;
};
std::shared_ptr<ProfileRuntime> ProfileManager::Impl::make(const QJsonObject& o,const PackPtr& pk) const
{
    auto r=std::make_shared<ProfileRuntime>(); r->id=S(o["id"]);r->name=S(o["name"]);r->author=S(o["author"]);r->summary=S(o["summary"]);r->gameCode=code;r->revision=rev;r->specific=o["id"]!="default"; for(auto v:o["features"].toArray()) r->features.push_back(S(v));
    auto st=o["settings"].toObject(); for(auto it=st.begin();it!=st.end();++it) r->settings[it.key().toStdString()]=it->isBool()?(it->toBool()?"true":"false"):it->toVariant().toString().toStdString();
    for(auto v:o["controls"].toArray()){ auto c=v.toObject(); r->controls.push_back({S(c["pad"]),S(c["action"]),S(c["label"])}); }
    auto c=o["camera"].toObject(); r->camera.zoom=c["zoom"].toDouble(1);r->camera.perspective=c["perspective"].toDouble(0);r->camera.yaw=c["yaw"].toDouble(0);r->camera.pitch=c["pitch"].toDouble(0); auto rg=[&](const char*k,float&a,float&b){ auto q=c[k].toArray(); if(q.size()==2){a=q[0].toDouble();b=q[1].toDouble();} }; rg("zoomRange",r->camZoomMin,r->camZoomMax);rg("pitchRange",r->camPitchMin,r->camPitchMax);rg("yawRange",r->camYawMin,r->camYawMax); r->widescreenMax=c["widescreenMax"].toDouble(21./9);
    for(auto v:o["patches"].toArray()){ auto p=v.toObject(); if(!p["enabled"].toBool(true)) continue; if(p.contains("revision")&&p["revision"].toInt()!=rev) continue; for(auto x:p["codes"].toArray()){ auto s=x.toString().split(' '); if(s.size()==2) r->arCodes.push_back({s[0].toUInt(nullptr,16),s[1].toUInt(nullptr,16)}); } }
    // rules -> hashes
    auto each=[&](const QJsonObject& q,auto f){ uint64_t h; if(hashOf(q["hash"],h)){ f(h,std::string()); return; } if(!pk) return; if(q.contains("model")){ std::string g=S(q["model"]),sr=S(q["source"]); for(auto&m:pk->models) if(nitro::globMatch(g,m.name)&&(sr.empty()||nitro::globMatch(sr,m.source))) for(auto t:m.textures) f(t,m.name); return; }
        std::string n=S(q["name"]),s=S(q["source"]),pl=S(q["palette"]); for(auto&t:pk->textures) if((n.empty()||nitro::globMatch(n,t.name))&&(s.empty()||nitro::globMatch(s,t.source))&&(pl.empty()||nitro::globMatch(pl,t.palette))) f(t.hash,t.name); };
    for(auto v:o["textures"].toArray()){ auto q=v.toObject(); each(q["match"].toObject(),[&](uint64_t h,const std::string& n){ auto&t=r->textures[h]; if(!n.empty())t.name=n; if(q.contains("filter"))t.filter=filterId(q["filter"]); if(q.contains("scale"))t.scale=q["scale"].toInt(-1); if(q.contains("exclude"))t.exclude=q["exclude"].toBool(); if(q.contains("noShadow"))t.noShadowCast=q["noShadow"].toBool(); if(q.contains("noRim"))t.noRim=q["noRim"].toBool(); if(q.contains("noAO"))t.noAO=q["noAO"].toBool(); for(auto g:q["tags"].toArray()){ auto i=tagNames().find(g.toString()); if(i!=tagNames().end())t.tags|=i->second; } }); }
    for(auto v:o["models"].toArray()){ auto q=v.toObject(); ModelRule m; auto s=q["smoothing"].toString(); m.smoothing=s=="none"?0:s=="normal"?1:s=="strong"?2:-1; m.amount=q["amount"].toDouble(-1);m.subdiv=q["subdiv"].toInt(-1); each(q["match"].toObject(),[&](uint64_t h,const std::string&){r->modelsByTexture[h]=m;}); }
    for(auto v:o["billboards"].toArray()){ auto q=v.toObject(); BillboardPref b; auto i=modes().find(q["mode"].toString()); if(i!=modes().end())b.mode=i->second; b.depth=q["depth"].toDouble(.35); each(q["match"].toObject(),[&](uint64_t h,const std::string&){r->billboards[h]=b;}); }
    for(auto v:o["compose"].toArray()){ auto q=v.toObject(); ComposeRule k; k.id=S(q["id"]);k.source=S(q["source"]); if(k.source=="sky"){ r->skyAbove=true; continue; } auto a=q["from"].toArray(),b=q["to"].toArray(); for(int i=0;i<4;i++){k.srcRect[i]=a[i].toDouble();k.dstRect[i]=b[i].toDouble();} k.threshold=q["threshold"].toDouble(.1);k.gain=q["gain"].toDouble(1);k.nightOnly=q["nightOnly"].toBool(true); r->compose.push_back(k); }
    if(pk){ r->meshes=pk->meshes; r->text=pk->text; if(pk->text)r->atlas=pk->text->atlas; }
    if(!r->text&&found){ r->text=found; r->atlas=found->atlas; r->autoText=true; }
    return r;
}
ProfileManager::ProfileManager(const QString& dir,QObject* p):QObject(p),d(new Impl)
{
    d->data=dir; const QString exe=QCoreApplication::applicationDirPath(); d->shipped={exe+"/profiles"}; QDir u(exe); for(int i=0;i<5;i++){ d->shipped<<u.absoluteFilePath("vibeDS/profiles"); if(!u.cdUp()) break; } d->shipped<<":/profiles"; QDir().mkpath(dir+"/profiles"); d->scan();
}
ProfileManager::~ProfileManager(){ if(d->worker.joinable()) d->worker.join(); }
void ProfileManager::setShippedDirs(const QStringList& l){ d->shipped=l; reload(); }
void ProfileManager::reload(){ d->scan(); emit listChanged(); if(d->haveGame){ const QString r=d->rom; PackPtr keep; std::shared_ptr<const HiresText> fonts; QString file; { std::lock_guard l(d->mx); keep=d->pack; fonts=d->found; file=d->packFile; d->rom.clear(); } identify(r); if(keep&&!d->eff["pack"].toObject().isEmpty()){ std::lock_guard l(d->mx); d->pack=keep; d->packFile=file; d->rt=d->make(d->eff,keep); d->status="ready"; d->prog=1; } else if(fonts&&d->eff["pack"].toObject().isEmpty()){ std::lock_guard l(d->mx); d->found=fonts; d->rt=d->make(d->eff,nullptr); } emit runtimeChanged(); emit packChanged(); } }
void ProfileManager::identify(const QString& rom)
{
    std::string c,t; int rv=0; uint32_t cr=0; if(!nitro::Rom::readHeader(rom.toStdString(),c,t,rv,cr)){ emit notice("The game file cannot be read: "+rom); unload(); return; }
    QString err; { std::lock_guard l(d->mx); if(d->haveGame&&d->rom==rom&&d->code==c&&d->rev==rv) return; const Entry* e=d->find(c,rv,cr); if(!e) for(auto&x:d->entries) if(x.id=="default"&&x.error.isEmpty()) e=&x; d->rom=rom;d->code=c;d->rev=rv;d->crc=cr;d->haveGame=true;d->pack=nullptr;d->found=nullptr;d->packFile.clear();d->status="none";d->prog=0;d->stage.clear(); if(e){d->cur=*e;d->eff=d->resolve(*e,&err);} else {d->cur={};d->eff=QJsonObject{{"id","default"},{"name","Standard"}};} d->rt=d->make(d->eff,nullptr); }
    if(!err.isEmpty()) emit notice(err); emit runtimeChanged(); emit packChanged(); emit packsChanged();
}
bool ProfileManager::prepare(const QString& path,std::function<void(float,const char*)> pg)
{
    std::lock_guard one(d->buildMx); bool same; { std::lock_guard l(d->mx); same=d->haveGame&&d->rom==path; if(same&&d->pack) { if(pg)pg(1,"Profile ready"); return true; } }
    if(!same) identify(path); // signals are queued to receivers in other threads
    QJsonObject eff; { std::lock_guard l(d->mx); eff=d->eff; } { std::lock_guard l(d->mx); d->prog=.01; } if(pg)pg(.01f,"Preparing cartridge");
    nitro::Rom rom; std::string err; if(!rom.open(path.toStdString(),&err)){ emit notice(QString::fromStdString(err)); return false; }
    if(eff["pack"].toObject().isEmpty()){ auto f=findFonts(rom,d->stop); { std::lock_guard l(d->mx); if(d->rom==path){ d->status="none"; d->prog=0; if(f){ d->found=f; d->rt=d->make(eff,nullptr); } } } if(f) emit runtimeChanged(); emit packChanged(); if(pg)pg(1,"Profile ready"); return true; } // generic profile: nothing to build
    QString code=QString::fromStdString(rom.gameCode); for(QChar&c:code) if(!c.isLetterOrNumber()) c='_'; const QString file=QString("%1/packs/%2_%3/pack.bin").arg(d->data,code).arg(rom.revision); const QByteArray st=packStamp(eff,rom);
    auto rep=[&](float f,const char* s){ { std::lock_guard l(d->mx); f=float(std::max<double>(f,d->prog)); d->prog=f;d->stage=s; } emit packChanged(); if(pg)pg(f,s); return true; };
    { std::lock_guard l(d->mx); d->status="building"; } rep(.02f,"Preparing cartridge"); PackPtr p=loadPack(file,st); const bool cached=!!p; if(!p){ p=duo::buildPack(rom,eff,rep,&err); if(p&&!savePack(*p,file,st)) emit notice("The profile pack could not be saved to "+file); }
    { std::lock_guard l(d->mx); if(d->rom!=path) return false; d->packFile=file; if(p){ d->pack=p; d->rt=d->make(eff,p); } d->status=p?"ready":"error"; d->prog=p?1:0; } if(!err.empty()) emit notice(QString::fromStdString("Profile pack: "+err)); (void)cached;
    if(pg)pg(1,"Profile ready"); emit runtimeChanged(); emit packChanged(); emit packsChanged(); return p!=nullptr;
}
void ProfileManager::stopSearch(bool b){ d->stop=b; }
void ProfileManager::unload(){ { std::lock_guard l(d->mx); if(!d->haveGame) return; d->haveGame=false;d->rom.clear();d->packFile.clear();d->code.clear();d->rt=nullptr;d->pack=nullptr;d->eff={};d->cur={};d->status="none"; } emit runtimeChanged(); emit packChanged(); emit packsChanged(); }
ProfilePtr ProfileManager::runtime() const { if(!m_enabled) return nullptr; std::lock_guard l(d->mx); return d->rt; }
void ProfileManager::setEnabled(bool b){ if(m_enabled.exchange(b)==b) return; emit enabledChanged(); emit runtimeChanged(); }
bool ProfileManager::hasProfile(const QString& c,int r) const { std::lock_guard l(d->mx); return d->find(c.toStdString(),r,0)!=nullptr; }
QVariantMap ProfileManager::settingsMap() const { if(!m_enabled) return {}; std::lock_guard l(d->mx); return d->haveGame?d->eff["settings"].toObject().toVariantMap():QVariantMap{}; }
QVariantMap ProfileManager::controlMap() const
{
    if(!m_enabled) return {}; std::lock_guard l(d->mx); if(!d->haveGame) return {}; QVariantMap b,r; for(auto v:d->eff["controls"].toArray()){ auto c=v.toObject(); QVariantMap m; if(c.contains("key"))m["key"]=c["key"].toString(); if(c.contains("pad"))m["pad"]=c["pad"].toString(); if(!m.isEmpty()&&!c["info"].toBool()) b[c["action"].toString().toLower()]=m; } if(!b.isEmpty())r["bindings"]=b;
    auto t=d->eff["touch"].toObject(); for(auto it=t.begin();it!=t.end();++it) r[it.key()]=it->toVariant(); return r;
}
QVariantMap ProfileManager::current() const
{
    std::lock_guard l(d->mx); QVariantMap m; if(!d->haveGame){ m["id"]="";m["name"]="";m["packStatus"]="none";m["packProgress"]=0;m["features"]=QVariantList{}; return m; } auto&e=d->eff; for(const char*k:{"id","name","author","summary","version","notes"}) m[k]=e[k].toString(); m["features"]=e["features"].toArray().toVariantList(); m["controls"]=e["controls"].toArray().toVariantList(); m["specific"]=e["id"]!="default"; m["needsPack"]=!e["pack"].toObject().isEmpty(); m["gameCode"]=QString::fromStdString(d->code);m["revision"]=d->rev;m["packStatus"]=d->status;m["packProgress"]=d->prog;m["packStage"]=d->stage; m["file"]=d->cur.file;
    if(d->pack){ auto&p=*d->pack; m["packInfo"]=QString("%1 textures, %2 tree variants, %3 glyphs, %4 icons").arg(p.textures.size()).arg(p.meshes?p.meshes->recipes.size():0).arg(p.text?p.text->glyphs.size():0).arg(p.text?p.text->icons.size():0); m["packTextures"]=(int)p.textures.size(); m["packModels"]=(int)p.models.size(); } return m;
}
QVariantList ProfileManager::list() const { std::lock_guard l(d->mx); QVariantList r; for(auto&e:d->entries){ QStringList c; for(auto v:e.json["match"].toObject()["codes"].toArray()) c<<v.toString(); r<<QVariantMap{{"id",e.id},{"name",e.json["name"].toString(e.id)},{"author",e.json["author"].toString()},{"summary",e.json["summary"].toString()},{"codes",c},{"source",e.user?"user":"shipped"},{"file",e.file},{"error",e.error},{"current",d->haveGame&&e.file==d->cur.file}}; } return r; }
QVariantList ProfileManager::packs() const { QVariantList r; QString cur; { std::lock_guard l(d->mx); cur=d->packFile; } for(auto&f:QDir(d->data+"/packs").entryInfoList(QDir::Dirs|QDir::NoDotAndDotDot)){ QFileInfo p(f.filePath()+"/pack.bin"); if(p.exists()) r<<QVariantMap{{"name",f.fileName()},{"gameCode",f.fileName().section('_',0,0)},{"sizeMB",p.size()/1048576.0},{"path",p.filePath()},{"date",p.lastModified()},{"current",p.filePath()==cur}}; } return r; }
QString ProfileManager::packStatus() const { std::lock_guard l(d->mx); return d->status; } double ProfileManager::packProgress() const { std::lock_guard l(d->mx); return d->prog; } QString ProfileManager::packStage() const { std::lock_guard l(d->mx); return d->stage; }
void ProfileManager::buildPack(){ QString rom; { std::lock_guard l(d->mx); if(!d->haveGame||d->status=="building") return; rom=d->rom; if(!d->packFile.isEmpty()) QFile::remove(d->packFile); d->pack=nullptr; d->status="building"; d->prog=0; } emit packChanged(); if(d->worker.joinable()) d->worker.join(); d->worker=std::thread([this,rom]{ prepare(rom,nullptr); }); }
void ProfileManager::removePack(const QString& p){ const QString root=QFileInfo(d->data+"/packs").absoluteFilePath(); QFileInfo f(p); if(f.fileName()=="pack.bin"&&f.absoluteFilePath().startsWith(root+"/")){ QFile::remove(p); QDir().rmdir(f.path()); } emit packsChanged(); }
void ProfileManager::openFolder(){ QDesktopServices::openUrl(QUrl::fromLocalFile(d->data+"/profiles")); }
}
