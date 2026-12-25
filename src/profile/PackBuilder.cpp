#include "MeshLibrary.h"
#include <QCryptographicHash>
#include <QDataStream>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <set>
#include <thread>
#include <unordered_set>
namespace duo {
using namespace nitro;
static std::string S(const QJsonValue& v){ return v.toString().toStdString(); }
static double now(){ return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
// ---- mesh library ------------------------------------------------------------------------------------------------
MeshLibrary::~MeshLibrary(){ for(auto&b:busy) if(b.second.valid()) b.second.wait(); }
MeshPtr MeshLibrary::make(int i) const
{
    auto&r=recipes[i]; QJsonObject p{{"snow",r.snow},{"density",r.density},{"leafSize",r.leafSize},{"layers",r.layers}};
    auto m=std::const_pointer_cast<ReplacementMesh>(makeTree(r.model>=0?&models[r.model]:nullptr,r.leaves,r.trunk,r.style,p)); m->id=r.id; m->sourceTextures={r.leafHash}; m->alsoHide={r.trunkHash}; return m;
}
const ReplacementMesh* MeshLibrary::get(uint64_t h,bool wait) const
{
    auto it=byHash.find(h); if(it==byHash.end()) return nullptr; const int i=it->second; std::shared_future<MeshPtr> f;
    { std::lock_guard l(mx); auto d=done.find(i); if(d!=done.end()) return d->second.get(); auto&b=busy[i]; if(!b.valid()) b=std::async(std::launch::async,[this,i]{return make(i);}).share(); f=b; }
    if(!wait&&f.wait_for(std::chrono::seconds(0))!=std::future_status::ready) return nullptr;
    MeshPtr m=f.get(); std::lock_guard l(mx); return (done[i]=m).get();
}
QByteArray packStamp(const QJsonObject& p,const Rom& rom)
{
    QCryptographicHash h(QCryptographicHash::Sha1); h.addData(QByteArray::number(kPackVersion)); h.addData(QByteArray::fromStdString(rom.gameCode)+QByteArray::number(rom.revision)+QByteArray::number((qulonglong)rom.data.size()));
    if(rom.data.size()>=0x200) h.addData(QByteArrayView((const char*)rom.data.data(),0x200)); h.addData(QJsonDocument(p["pack"].toObject()).toJson(QJsonDocument::Compact)); return h.result().toHex();
}
// Nintendo's own font file (NFTR): 2-bit letters where 1 is the ink and 2 its drop shadow. "nftr" names the file, or a file and its number in a NARC archive ("a/0/2/3:0").
static const char* addNitroFont(HiresText& t,const Bytes& b,const std::string& name,bool guess=false);
static void addNitroFont(HiresText& t,const Rom& rom,const QJsonObject& f,std::string* err)
{
    std::string path=S(f["nftr"]); int sub=-1; if(auto c=path.rfind(':');c!=std::string::npos){ sub=std::atoi(path.c_str()+c+1); path.resize(c); }
    Bytes b=rom.read(path); if(sub>=0){ auto files=narc(b); b=(size_t)sub<files.size()?files[sub].second:Bytes(); }
    if(auto why=addNitroFont(t,b,S(f["name"]));why&&err) *err+="font "+S(f["name"])+": "+why+"; ";
}
// guess: nobody has looked at this font, so its use of the four tones is checked first. Returns what is wrong, or null.
static const char* addNitroFont(HiresText& t,const Bytes& b,const std::string& name,bool guess)
{
    if(b.size()<32||memcmp(b.data(),"RTFN",4)) return "file missing";
    auto u16=[&](size_t o){ return o+2<=b.size()?b[o]|b[o+1]<<8:0; }; auto u32=[&](size_t o){ return (uint32_t)u16(o)|(uint32_t)u16(o+2)<<16; };
    size_t cells=0; int w=0,h=0,size=0,n=0,bits=2; std::map<int,int> code; // glyph number -> character
    for(size_t o=u16(12);o+8<=b.size();){ const uint32_t len=u32(o+4); if(len<8||len>b.size()-o) break;
        if(!memcmp(&b[o],"PLGC",4)&&len>=16){ w=b[o+8];h=b[o+9];size=u16(o+10); bits=b[o+14]; if((bits!=2&&!(guess&&bits==1))||w<1||h<1||w>16||h>16||size<3+(w*h*bits+7)/8) return "unexpected layout"; n=int((len-16)/size); cells=o+16; }
        else if(!memcmp(&b[o],"PAMC",4)&&len>=20){ const int a=u16(o+8),z=u16(o+10),type=u16(o+12); if(type==0) for(int c=a;c<=z&&c<0xFFFF;c++) code.emplace(u16(o+20)+c-a,c); else if(type==1) for(int c=a;c<=z&&c<0xFFFF;c++){ const int g=u16(o+20+2*size_t(c-a)); if(g!=0xFFFF) code.emplace(g,c); } else if(type==2) for(int k=0,m=u16(o+20);k<m;k++) code.emplace(u16(o+24+4*size_t(k)),u16(o+22+4*size_t(k))); }
        o+=(len+3)&~3u; }
    if(!cells||n<1||cells+(size_t)n*size>b.size()) return "no letters";
    auto tone=[&](const uint8_t* p,int i){ return bits==1?p[3+i/8]>>(7-i%8)&1:p[3+i/4]>>(6-i%4*2)&3; };
    if(guess&&bits==2){ size_t c[4]={0}; for(int g=0;g<n;g++) for(int i=0;i<w*h;i++) c[tone(&b[cells+(size_t)g*size],i)]++; if(c[1]<c[2]/2||c[3]*20>c[1]) return "shades of grey"; }
    const int fi=(int)t.fontNames.size(); t.fontNames.push_back(name);
    for(int g=0;g<n;g++){ auto c=code.find(g); if(c==code.end()||c->second>=0x2000) continue; /* western letters; signs and Asian scripts keep their pixels */ const uint8_t* p=&b[cells+(size_t)g*size]; uint16_t ink[18]={0},shade[18]={0}; int x0=16,x1=-1,y0=16,y1=-1;
        for(int y=0;y<h;y++)for(int x=0;x<w;x++){ const int i=y*w+x,v=tone(p,i); if(v==2) shade[y+1]|=1<<x; if(v!=1) continue; ink[y]|=1<<x; x0=std::min(x0,x);x1=std::max(x1,x);y0=std::min(y0,y);y1=std::max(y1,y); }
        if(x1<0) continue; Glyph q; q.font=(uint8_t)fi; q.code=(uint16_t)c->second; q.advance=p[2]; q.ox=x0;q.oy=y0;q.w=x1-x0+1;q.h=y1-y0+1; for(int y=0;y<q.h;y++) q.rows[y]=ink[y0+y]>>x0; for(int y=0;y<q.h+2;y++) q.shade[y]=((uint32_t)shade[y0+y]<<1)>>x0; for(int y=0;y<q.h;y++)for(int x=0;x<q.w;x++) q.pixels+=q.rows[y]>>x&1; while(!(q.rows[q.anchor]&1))q.anchor++;
        bool dup=false; for(auto&o:t.glyphs) if(o.w==q.w&&o.h==q.h&&!memcmp(o.rows,q.rows,sizeof q.rows)&&o.font==q.font&&o.oy==q.oy){dup=true;break;} if(!dup) t.glyphs.push_back(q); }
    return nullptr;
}
static void addFont(HiresText& t,const Rom& rom,const QJsonObject& f,std::vector<std::vector<float>>& cov,std::string* err)
{
    if(f.contains("nftr")){ addNitroFont(t,rom,f,err); return; }
    Bytes img=rom.read(S(f["image"])),attr=rom.read(S(f["attr"])),head=rom.read(S(f["head"])); if(img.empty()||attr.size()<4||head.size()<8){ if(err)*err+="font "+S(f["name"])+": files missing; "; return; }
    const int n=head[0]|head[1]<<8,w=head[4]|head[5]<<8,h=head[6]|head[7]<<8; if(n<=0||w>16||h>16||(size_t)n*w*h/8>img.size()){ if(err)*err+="font "+S(f["name"])+": unexpected layout; "; return; }
    const int fi=(int)t.fontNames.size(); t.fontNames.push_back(S(f["name"])); const int bpr=w/8;
    for(int g=0;g<n;g++){ uint16_t cell[16]={0}; int x0=16,x1=-1,y0=16,y1=-1; for(int y=0;y<h;y++)for(int x=0;x<w;x++) if(img[(size_t)g*bpr*h+y*bpr+x/8]>>(7-x%8)&1){ cell[y]|=1<<x; x0=std::min(x0,x);x1=std::max(x1,x);y0=std::min(y0,y);y1=std::max(y1,y); }
        if(x1<0) continue; Glyph q; q.font=(uint8_t)fi; if((size_t)g*4+4<=attr.size()){ q.code=attr[g*4]|attr[g*4+1]<<8; q.advance=attr[g*4+2]; } q.ox=x0;q.oy=y0;q.w=x1-x0+1;q.h=y1-y0+1; for(int y=0;y<q.h;y++) q.rows[y]=cell[y0+y]>>x0; for(int y=0;y<q.h;y++)for(int x=0;x<q.w;x++) q.pixels+=q.rows[y]>>x&1; while(!(q.rows[q.anchor]&1))q.anchor++;
        bool dup=false; for(auto&o:t.glyphs) if(o.w==q.w&&o.h==q.h&&!memcmp(o.rows,q.rows,sizeof q.rows)&&o.font==q.font&&o.oy==q.oy){dup=true;break;} if(!dup) t.glyphs.push_back(q); }
}
static void atlasFor(HiresText& t,const std::vector<std::vector<float>>& cov,int sc)
{
    const int W=2048; std::vector<int> ord(t.glyphs.size()); for(size_t i=0;i<ord.size();i++)ord[i]=(int)i; std::sort(ord.begin(),ord.end(),[&](int a,int b){return t.glyphs[a].h>t.glyphs[b].h;});
    int x=0,y=0,rh=0; std::vector<std::pair<int,int>> pos(ord.size()); for(int i:ord){ auto&g=t.glyphs[i]; int w=(g.w+2)*sc,h=(g.h+2)*sc; if(x+w>W){x=0;y+=rh;rh=0;} pos[i]={x,y}; x+=w; rh=std::max(rh,h); }
    auto a=std::make_shared<AtlasImage>(); a->w=W;a->h=((y+rh)+15)&~15; a->rgba.assign((size_t)W*a->h,0x00FFFFFF);
    for(size_t i=0;i<t.glyphs.size();i++){ auto&g=t.glyphs[i]; int w=(g.w+2)*sc,h=(g.h+2)*sc; for(int r=0;r<h;r++)for(int c=0;c<w;c++) a->rgba[(size_t)(pos[i].second+r)*W+pos[i].first+c]=0x00FFFFFF|(uint32_t)(cov[i][(size_t)r*w+c]*255+.5f)<<24; g.u0=float(pos[i].first)/W;g.v0=float(pos[i].second)/a->h;g.u1=float(pos[i].first+w)/W;g.v1=float(pos[i].second+h)/a->h; }
    t.atlas=a;
}
template<class F> static void parallel(size_t n,F f){ std::atomic<size_t> k{0}; std::vector<std::thread> t; unsigned c=std::clamp(std::thread::hardware_concurrency()-1u,2u,12u); /* one left for the window */ for(unsigned i=0;i<c;i++) t.emplace_back([&]{ size_t j; while((j=k++)<n) f(j); }); for(auto&x:t)x.join(); }
std::shared_ptr<HiresText> findFonts(const Rom& rom,const std::atomic<bool>& stop)
{
    std::vector<const std::string*> names; for(auto& f:rom.files) names.push_back(&f.first); std::vector<std::vector<Bytes>> found(names.size()); const size_t fat=rom.data.size()>=0x200?(size_t)rom.data[0x48]|(size_t)rom.data[0x49]<<8|(size_t)rom.data[0x4a]<<16|(size_t)rom.data[0x4b]<<24:0;
    auto u32=[&](size_t o){ return o+4<=rom.data.size()?(size_t)rom.data[o]|(size_t)rom.data[o+1]<<8|(size_t)rom.data[o+2]<<16|(size_t)rom.data[o+3]<<24:0; };
    parallel(names.size(),[&](size_t i){ if(stop) return; const size_t e=fat+(size_t)rom.files.at(*names[i])*8,a=u32(e),z=u32(e+4); if(!fat||z<=a||z>rom.data.size()) return;
        if(std::string_view((const char*)&rom.data[a],z-a).find("RTFN")==std::string_view::npos) return; // compressed files start with their first letters as they are
        std::function<void(Bytes,int)> look=[&](Bytes b,int depth){ if(b.size()<32) return; if(!memcmp(b.data(),"RTFN",4)) found[i].push_back(std::move(b)); else if(depth<2&&!memcmp(b.data(),"NARC",4)) for(auto& s:narc(b)) look(decompress(s.second.data(),s.second.size()),depth+1); }; try{ look(rom.read(*names[i]),0); }catch(const std::exception&){ found[i].clear(); } });
    auto t=std::make_shared<HiresText>(); int no=0; for(auto& v:found) for(auto& b:v){ if(t->fontNames.size()>=8||t->glyphs.size()>2000) break; addNitroFont(*t,b,"found"+std::to_string(no++),true); } if(t->glyphs.empty()||stop) return nullptr;
    std::vector<std::vector<float>> cov(t->glyphs.size()); parallel(cov.size(),[&](size_t i){ if(stop) return; auto& g=t->glyphs[i]; cov[i]=renderGlyph(g.rows,g.w,g.h,8,HiresText::kPad); }); if(stop) return nullptr; atlasFor(*t,cov,8); t->finish(); return t;
}
PackPtr buildPack(const Rom& rom,const QJsonObject& prof,const PackProgress& pg,std::string* err)
{
    const double t0=now(); double ts=t0; auto d=std::make_shared<PackData>(); d->meshes=std::make_shared<MeshLibrary>(); d->fileCount=(int)rom.files.size(); const QJsonObject P=prof["pack"].toObject(); std::string warn;
    auto stage=[&](const char* n){ double t=now(); d->stageSeconds.push_back({n,t-ts}); ts=t; }; auto step=[&](float f,const char* s){ return !pg||pg(f,s); };
    if(!step(.02f,"Preparing cartridge")) return nullptr;
    // 1. replacement models: recipes from the original geometry, foliage colours and trunk picture
    if(!step(.04f,"Loading models")) return nullptr; int treeNo=0,treeCount=0; for(auto v:P["trees"].toArray()) treeCount+=(int)rom.glob(S(v.toObject()["models"])).size();
    for(auto v:P["trees"].toArray()){ auto o=v.toObject(); auto mfs=rom.glob(S(o["models"])); std::reverse(mfs.begin(),mfs.end()); /* sizes share artwork: the full-grown tree defines the shape */ for(auto&mf:mfs){ if(!step(std::min(.21f,.04f+.17f*treeNo++/std::max(1,treeCount)),"Loading models")) return nullptr; auto ms=parseModels(rom.read(mf),true); if(ms.empty()) continue; std::string stem=mf.substr(mf.rfind('/')+1); stem=stem.substr(0,stem.rfind('.')); Bytes tb=rom.read(S(o["textureDir"])+"/"+stem+".nsbtx"); TexSet t=parseTex(tb); if(t.tex.empty()) continue;
            const RawTex*lt=nullptr,*tt=nullptr; for(auto&x:t.tex){ if(globMatch(S(o["leaf"]),x.name))lt=&x; if(globMatch(S(o["trunk"]),x.name))tt=&x; } if(!lt||!tt) continue; int mi=(int)d->meshes->models.size(); d->meshes->models.push_back(ms[0]);
            std::vector<Bytes> pb{tb}; for(auto&f:rom.glob(S(o["palettes"]))) pb.push_back(rom.read(f)); for(auto&b:pb){ TexSet ps=parseTex(b); const RawPal* tp=nullptr; for(auto&p:ps.pal) if(globMatch(S(o["trunkPalette"]),p.name)) tp=&p; if(!tp) continue; for(auto&p:ps.pal) if(globMatch(S(o["leafPalette"]),p.name)){ TreeRecipe r; r.style=S(o["style"]); r.id=stem+"/"+p.name; r.model=mi; if(!decode(*lt,&p,r.leaves)||!decode(*tt,tp,r.trunk)) continue; r.leafHash=texHash(r.leaves.w,r.leaves.h,r.leaves.rgba.data()); r.trunkHash=texHash(r.trunk.w,r.trunk.h,r.trunk.rgba.data()); r.snow=!stem.empty()&&stem.back()=='w'; r.density=o["density"].toDouble(1); r.leafSize=o["leafSize"].toDouble(.225); r.layers=o["layers"].toInt(6); d->meshes->add(std::move(r)); } } } }
    stage("models");
    // 2. index of every texture and model of the listed folders
    std::vector<std::string> files; { std::unordered_set<std::string> seen; for(auto v:P["index"].toArray()) for(auto&f:rom.glob(S(v))) if(seen.insert(f).second) files.push_back(f); }
    if(!step(.22f,"Loading textures")) return nullptr;
    struct Out{std::vector<PackTexture> t;std::vector<PackModel> m;}; std::vector<Out> outs(files.size()); std::atomic<size_t> done{0}; std::atomic<bool> stop{false}; std::mutex pm;
    parallel(files.size(),[&](size_t i){ if(stop) return; std::vector<std::pair<std::string,Bytes>> subs; Bytes b=rom.read(files[i]); if(b.size()>4&&!memcmp(b.data(),"NARC",4)){ for(auto&s:narc(b)) subs.push_back({files[i]+":"+s.first,std::move(s.second)}); } else subs.push_back({files[i],std::move(b)});
        for(auto&[name,by]:subs){ if(by.size()<20||(memcmp(by.data(),"BMD0",4)&&memcmp(by.data(),"BTX0",4))) continue; TexSet ts2=parseTex(by); auto models=parseModels(by,false); std::map<std::string,uint64_t> h;
            auto addT=[&](const RawTex& t,const RawPal* p){ Texture o; if(!decode(t,p,o)) return uint64_t(0); PackTexture e; e.hash=texHash(o.w,o.h,o.rgba.data()); e.name=t.name; e.palette=p?p->name:""; e.source=name; e.w=o.w;e.h=o.h; outs[i].t.push_back(e); return e.hash; };
            std::unordered_set<std::string> did; for(auto&m:models){ PackModel pm2; pm2.name=m.name; pm2.source=name; for(auto&tp:m.texPal){ auto key=tp.first+"/"+tp.second; auto it=h.find(key); uint64_t v=0; if(it!=h.end()) v=it->second; else { const RawTex* t=nullptr; const RawPal* p=nullptr; for(auto&x:ts2.tex) if(x.name==tp.first)t=&x; for(auto&x:ts2.pal) if(x.name==tp.second)p=&x; if(t) v=addT(*t,p); h[key]=v; did.insert(tp.first); } if(v) pm2.textures.push_back(v); } outs[i].m.push_back(pm2); }
            for(size_t k=0;k<ts2.tex.size();k++){ auto&t=ts2.tex[k]; if(did.count(t.name)) continue; const RawPal* p=nullptr; for(auto&x:ts2.pal) if(x.name==t.name+"_pl"||x.name==t.name) p=&x; if(!p&&!ts2.pal.empty()) p=&ts2.pal[std::min(k,ts2.pal.size()-1)]; addT(t,p); } }
        size_t n=++done; if(n%32==0){ std::lock_guard l(pm); if(!step(.22f+.14f*n/files.size(),"Loading textures")) stop=true; } });
    if(stop) return nullptr; for(auto&o:outs){ d->textures.insert(d->textures.end(),o.t.begin(),o.t.end()); d->models.insert(d->models.end(),o.m.begin(),o.m.end()); } stage("textures");
    // 3. palettes that the game swaps in at run time (seasons, colours)
    size_t swaps=0; for(auto k:{"materialSets","paletteSets"}) for(auto v:P[k].toArray()) swaps+=rom.glob(S(v.toObject()["textures"])).size();
    done=0; auto swapped=[&]{ const size_t n=++done; std::lock_guard l(pm); step(.36f+.18f*n/std::max<size_t>(1,swaps),"Loading textures"); }; if(!step(.36f,"Loading textures")) return nullptr;
    for(auto v:P["materialSets"].toArray()){ auto o=v.toObject(); // textures and materials live in different files: take the pairs from the models
        std::set<std::pair<std::string,std::string>> pairs; for(auto&f:rom.glob(S(o["models"]))){ Bytes b=rom.read(f); std::vector<std::pair<std::string,Bytes>> subs; if(b.size()>4&&!memcmp(b.data(),"NARC",4)) subs=narc(b); else subs.push_back({f,std::move(b)}); for(auto&q:subs) if(q.second.size()>20&&!memcmp(q.second.data(),"BMD0",4)) for(auto&m:parseModels(q.second,false)) for(auto&tp:m.texPal) pairs.insert(tp); }
        auto fs=rom.glob(S(o["textures"])); std::vector<std::vector<PackTexture>> res(fs.size()); parallel(fs.size(),[&](size_t i){ Bytes b=rom.read(fs[i]); TexSet t=parseTex(b); for(auto&pr:pairs) for(auto&x:t.tex) if(x.name==pr.first) for(auto&p:t.pal) if(p.name==pr.second){ Texture dt; if(decode(x,&p,dt)) res[i].push_back({texHash(dt.w,dt.h,dt.rgba.data()),x.name,p.name,fs[i],(uint16_t)dt.w,(uint16_t)dt.h}); } swapped(); }); for(auto&r:res) d->textures.insert(d->textures.end(),r.begin(),r.end()); }
    for(auto v:P["paletteSets"].toArray()){ auto o=v.toObject(); std::vector<Bytes> pb; std::vector<std::pair<std::string,TexSet>> ps; auto pf=rom.glob(S(o["palettes"])); pb.reserve(pf.size()); for(auto&f:pf){ pb.push_back(rom.read(f)); ps.push_back({f,parseTex(pb.back())}); }
        for(auto&f:rom.glob(S(o["textures"]))){ Bytes b=rom.read(f); TexSet t=parseTex(b); std::unordered_set<uint64_t> seen; for(auto&x:t.tex) for(auto pr:o["pairs"].toArray()){ if(!globMatch(S(pr.toArray()[0]),x.name)) continue; std::string pat=S(pr.toArray()[1]); for(auto&q:ps) for(auto&p:q.second.pal) if(globMatch(pat,p.name)){ Texture dt; if(!decode(x,&p,dt)) continue; uint64_t h=texHash(dt.w,dt.h,dt.rgba.data()); if(seen.insert(h).second) d->textures.push_back({h,x.name,p.name,f,(uint16_t)dt.w,(uint16_t)dt.h}); } } swapped(); } }
    stage("palettes");
    // 4. fonts and icons
    if(!step(.55f,"Loading sprites")) return nullptr;
    auto tx=std::make_shared<HiresText>(); std::vector<std::vector<float>> cov; for(auto v:P["fonts"].toArray()) addFont(*tx,rom,v.toObject(),cov,&warn);
    if(!tx->glyphs.empty()){ cov.resize(tx->glyphs.size()); done=0; parallel(tx->glyphs.size(),[&](size_t i){ auto&g=tx->glyphs[i]; cov[i]=renderGlyph(g.rows,g.w,g.h,8,HiresText::kPad); const size_t n=++done; if(n%16==0){ std::lock_guard l(pm); step(.56f+.27f*n/tx->glyphs.size(),"Loading sprites"); } }); atlasFor(*tx,cov,8); }
    if(!step(.84f,"Loading sprites")) return nullptr;
    for(auto v:P["icons"].toArray()){ auto o=v.toObject(); Bytes pal=rom.read(S(o["palette"])); const int base=(int)tx->palettes.size(); if(base==0) for(size_t p=0;p+32<=pal.size();p+=32){ std::array<uint32_t,16> a; for(int k=0;k<16;k++) a[k]=rgb15(pal[p+k*2]|pal[p+k*2+1]<<8); tx->palettes.push_back(a); }
        const int sz=o["size"].toInt(16),tl=sz/8; for(auto&f:rom.glob(S(o["images"]))){ Bytes b=rom.read(f); std::string stem=f.substr(f.rfind('/')+1); stem=stem.substr(0,stem.rfind('.')); size_t each=(size_t)sz*sz/2; const int sw=o["sheetTiles"].toInt(0); /* tiles per sheet row, 0 = tiles of an icon are consecutive */ for(size_t n=0;(n+1)*each<=b.size();n++){ Icon ic; ic.w=ic.h=sz; ic.idx.assign((size_t)sz*sz,0); int nz=0; for(int ty=0;ty<tl;ty++)for(int txx=0;txx<tl;txx++)for(int y=0;y<8;y++)for(int x=0;x<8;x++){ size_t tile=sw?(n/(sw/tl)*tl+ty)*sw+(n%(sw/tl))*tl+txx:n*tl*tl+ty*tl+txx; if(tile*32+32>b.size()) continue; uint8_t q=b[tile*32+y*4+x/2]; int c=x&1?q>>4:q&15; ic.idx[(ty*8+y)*sz+txx*8+x]=(uint8_t)c; nz+=c!=0; } if(nz<12) continue; ic.name=stem+"#"+std::to_string(n); bool dup=false; for(auto&e:tx->icons) if(e.idx==ic.idx){dup=true;break;} if(!dup) tx->icons.push_back(std::move(ic)); } } }
    // icons with a detailed model in the ROM are rendered from it
    { struct Job{size_t icon;std::string model;float yaw,pitch,roll;}; std::vector<Job> jobs; for(auto v:P["iconModels"].toArray()){ auto o=v.toObject(); auto mf=rom.glob(S(o["models"])); QJsonArray ids=o["icons"].toArray(); for(int k=0;k<ids.size()&&k<(int)mf.size();k++) for(size_t i=0;i<tx->icons.size();i++) if(tx->icons[i].name==S(ids[k])) jobs.push_back({i,mf[k],(float)o["yaw"].toDouble(25),(float)o["pitch"].toDouble(20),0}); }
        parallel(jobs.size(),[&](size_t j){ Bytes b=rom.read(jobs[j].model); auto ms=parseModels(b,true); TexSet ts2=parseTex(b); if(ms.empty()||ts2.tex.empty()) return; auto m=meshFromModel(ms[0],ts2,nullptr,4); auto&M=ms[0]; SoftView v; v.w=v.h=128; v.cx=(M.min[0]+M.max[0])/2;v.cy=(M.min[1]+M.max[1])/2;v.cz=(M.min[2]+M.max[2])/2; v.yaw=jobs[j].yaw;v.pitch=jobs[j].pitch; float e=0; for(int k=0;k<3;k++)e=std::max(e,M.max[k]-M.min[k]); v.extent=e*1.15f; auto t=std::make_shared<CapTexture>(); t->w=t->h=128; t->rgba=softRender(*m,v); t->hasAlpha=t->translucent=true; t->hash=texHash(128,128,t->rgba.data()); t->tag="icon:"+tx->icons[jobs[j].icon].name; tx->icons[jobs[j].icon].hires=t; }); }
    // icons whose item also exists as a larger picture in the ROM use that picture
    for(auto v:P["iconTextures"].toArray()){ auto o=v.toObject(); Bytes b=rom.read(S(o["file"])); if(b.empty()) continue; TexSet ts=parseTex(b); const QJsonObject mp=o["map"].toObject(); /* const: the threads below only read it */
        parallel(tx->icons.size(),[&](size_t i){ auto&ic=tx->icons[i]; if(ic.hires) return; const std::string want=S(mp[QString::fromStdString(ic.name)]); if(want.empty()) return;
            const RawTex* rt=nullptr; const RawPal* rp=nullptr; for(auto&t:ts.tex) if(t.name==want) rt=&t; for(auto&q:ts.pal) if(q.name==want+"_pl") rp=&q; Texture x; if(!rt||!rp||!decode(*rt,rp,x)||x.w<=ic.w) return;
            const int k=std::max(2,8*ic.w/x.w); auto t=std::make_shared<CapTexture>(); t->rgba=vectorUpscale(x.rgba.data(),x.w,x.h,k); t->w=x.w*k; t->h=x.h*k; t->hasAlpha=t->translucent=true; t->hash=texHash(t->w,t->h,t->rgba.data()); t->tag="icon:"+ic.name; ic.hires=t; }); }
    tx->finish(); d->text=tx; stage("sprites"); if(err&&!warn.empty()) *err=warn; d->buildSeconds=now()-t0; step(.96f,"Saving the profile"); return d;
}
// ---- cache file ---------------------------------------------------------------------------------------------------
static QDataStream& operator<<(QDataStream& s,const std::string& v){ return s<<QByteArray::fromStdString(v); }
static QDataStream& operator>>(QDataStream& s,std::string& v){ QByteArray b; s>>b; v=b.toStdString(); return s; }
static void wpx(QDataStream& s,const std::vector<uint32_t>& v){ s<<qCompress((const uchar*)v.data(),(int)v.size()*4,1); }
static void rpx(QDataStream& s,std::vector<uint32_t>& v){ QByteArray b; s>>b; b=qUncompress(b); v.resize(b.size()/4); memcpy(v.data(),b.constData(),v.size()*4); }
static void wt(QDataStream& s,const Texture& t){ s<<t.name<<t.palName<<t.w<<t.h<<t.format<<t.param; wpx(s,t.rgba); }
static void rt(QDataStream& s,Texture& t){ s>>t.name>>t.palName>>t.w>>t.h>>t.format>>t.param; rpx(s,t.rgba); }
bool savePack(const PackData& d,const QString& file,const QByteArray& stamp)
{
    QDir().mkpath(QFileInfo(file).path()); QSaveFile f(file); if(!f.open(QIODevice::WriteOnly)) return false; QDataStream s(&f); s.setVersion(QDataStream::Qt_6_5); s<<QByteArray("DUOPACK")<<stamp<<d.fileCount<<d.buildSeconds;
    s<<(quint32)d.textures.size(); for(auto&t:d.textures) s<<(quint64)t.hash<<t.name<<t.palette<<t.source<<t.w<<t.h; s<<(quint32)d.models.size(); for(auto&m:d.models){ s<<m.name<<m.source<<(quint32)m.textures.size(); for(auto h:m.textures) s<<(quint64)h; }
    auto&L=*d.meshes; s<<(quint32)L.models.size(); for(auto&m:L.models){ s<<m.name<<(quint32)m.parts.size(); for(auto&p:m.parts){ s<<p.texture<<p.palette<<(quint32)p.v.size(); s.writeRawData((const char*)p.v.data(),(int)(p.v.size()*sizeof(ModelVertex))); } }
    s<<(quint32)L.recipes.size(); for(auto&r:L.recipes){ s<<r.style<<r.id<<r.model<<r.snow<<r.density<<r.leafSize<<r.layers<<(quint64)r.leafHash<<(quint64)r.trunkHash; wt(s,r.leaves);wt(s,r.trunk); }
    auto&T=*d.text; s<<(quint32)T.fontNames.size(); for(auto&n:T.fontNames)s<<n; s<<(quint32)T.glyphs.size(); s.writeRawData((const char*)T.glyphs.data(),(int)(T.glyphs.size()*sizeof(Glyph))); s<<(T.atlas?T.atlas->w:0)<<(T.atlas?T.atlas->h:0); if(T.atlas) wpx(s,T.atlas->rgba);
    s<<(quint32)T.palettes.size(); s.writeRawData((const char*)T.palettes.data(),(int)(T.palettes.size()*64)); s<<(quint32)T.icons.size(); for(auto&i:T.icons){ s<<i.name<<i.w<<i.h<<QByteArray((const char*)i.idx.data(),(int)i.idx.size())<<bool(i.hires); if(i.hires){ s<<i.hires->w<<i.hires->h; wpx(s,i.hires->rgba); } }
    return s.status()==QDataStream::Ok&&f.commit();
}
PackPtr loadPack(const QString& file,const QByteArray& stamp)
{
    QFile f(file); if(!f.open(QIODevice::ReadOnly)) return nullptr; QByteArray all=f.readAll(); QDataStream s(all); s.setVersion(QDataStream::Qt_6_5); QByteArray m,st; s>>m>>st; if(m!="DUOPACK"||st!=stamp) return nullptr;
    auto d=std::make_shared<PackData>(); quint32 n; s>>d->fileCount>>d->buildSeconds; auto lim=[&](quint32 v){ return s.status()==QDataStream::Ok&&v<5000000u; }; s>>n; if(!lim(n)) return nullptr; d->textures.resize(n); for(auto&t:d->textures){ quint64 h; s>>h>>t.name>>t.palette>>t.source>>t.w>>t.h; t.hash=h; }
    s>>n; if(!lim(n)) return nullptr; d->models.resize(n); for(auto&x:d->models){ quint32 k; s>>x.name>>x.source>>k; if(!lim(k)) return nullptr; for(;k;k--){ quint64 h; s>>h; x.textures.push_back(h); } }
    d->meshes=std::make_shared<MeshLibrary>(); auto&L=*d->meshes; s>>n; if(!lim(n)) return nullptr; L.models.resize(n); for(auto&x:L.models){ quint32 k; s>>x.name>>k; if(!lim(k)) return nullptr; x.parts.resize(k); for(auto&p:x.parts){ quint32 c; s>>p.texture>>p.palette>>c; if(!lim(c)) return nullptr; p.v.resize(c); s.readRawData((char*)p.v.data(),(int)(c*sizeof(ModelVertex))); } }
    s>>n; if(!lim(n)) return nullptr; for(;n;n--){ TreeRecipe r; quint64 a,b; s>>r.style>>r.id>>r.model>>r.snow>>r.density>>r.leafSize>>r.layers>>a>>b; r.leafHash=a;r.trunkHash=b; rt(s,r.leaves);rt(s,r.trunk); if(s.status()!=QDataStream::Ok||r.model>=(int)L.models.size()) return nullptr; L.add(std::move(r)); }
    auto T=std::make_shared<HiresText>(); s>>n; if(!lim(n)) return nullptr; T->fontNames.resize(n); for(auto&x:T->fontNames)s>>x; s>>n; if(!lim(n)) return nullptr; T->glyphs.resize(n); s.readRawData((char*)T->glyphs.data(),(int)(n*sizeof(Glyph))); auto a=std::make_shared<AtlasImage>(); s>>a->w>>a->h; if(a->w){ rpx(s,a->rgba); if(a->rgba.size()!=(size_t)a->w*a->h) return nullptr; T->atlas=a; }
    s>>n; if(!lim(n)) return nullptr; T->palettes.resize(n); s.readRawData((char*)T->palettes.data(),(int)n*64); s>>n; if(!lim(n)) return nullptr; T->icons.resize(n); for(auto&i:T->icons){ QByteArray b; bool h; s>>i.name>>i.w>>i.h>>b>>h; i.idx.assign(b.begin(),b.end()); if((int)i.idx.size()!=i.w*i.h) return nullptr; if(h){ auto t=std::make_shared<CapTexture>(); s>>t->w>>t->h; rpx(s,t->rgba); t->hasAlpha=t->translucent=true; t->hash=texHash(t->w,t->h,t->rgba.data()); i.hires=t; } }
    if(s.status()!=QDataStream::Ok) return nullptr; T->finish(); d->text=T; return d;
}
}
