#include "Nitro.h"
#include "TexHash.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
namespace duo::nitro {
static uint16_t r16(const uint8_t* p){ return p[0]|(p[1]<<8); }
static uint32_t r32(const uint8_t* p){ return p[0]|(p[1]<<8)|(p[2]<<16)|((uint32_t)p[3]<<24); }
static std::filesystem::path upath(const std::string& s){ return std::filesystem::path(std::u8string(s.begin(),s.end())); }

bool globMatch(std::string_view p, std::string_view s)
{
    size_t pi=0,si=0,star=std::string::npos,mark=0;
    auto one=[&](size_t& i,char c)->bool{ // matches one pattern element at i
        if(p[i]=='?'){i++;return true;}
        if(p[i]=='['){ size_t e=p.find(']',i+1); if(e==std::string_view::npos) return false; bool ok=false;
            for(size_t k=i+1;k<e;k++){ if(k+2<e&&p[k+1]=='-'){ if(c>=p[k]&&c<=p[k+2])ok=true; k+=2; } else if(p[k]==c) ok=true; }
            if(ok) i=e+1; return ok; }
        if(p[i]==c){i++;return true;} return false; };
    while(si<s.size()){
        if(pi<p.size()&&p[pi]=='*'){ while(pi<p.size()&&p[pi]=='*')pi++; star=pi; mark=si; continue; }
        if(pi<p.size()){ size_t t=pi; if(one(t,s[si])){pi=t;si++;continue;} }
        if(star==std::string::npos) return false;
        pi=star; si=++mark;
    }
    while(pi<p.size()&&p[pi]=='*')pi++;
    return pi==p.size();
}

Bytes decompress(const uint8_t* p, size_t n)
{
    if(n>=8&&!memcmp(p,"LZ77",4)){ p+=4; n-=4; }
    if(n<5||(p[0]!=0x10&&p[0]!=0x11)) return Bytes(p,p+n);
    const size_t len=p[1]|(p[2]<<8)|(p[3]<<16); const bool v11=p[0]==0x11;
    if(!len||len>32u<<20) return Bytes(p,p+n);
    Bytes o; o.reserve(len); size_t i=4;
    while(o.size()<len&&i<n){ uint8_t f=p[i++];
        for(int b=0;b<8&&o.size()<len;b++){
            if(!(f&(0x80>>b))){ if(i>=n) return Bytes(p,p+n); o.push_back(p[i++]); continue; }
            if(i+1>=n) return Bytes(p,p+n);
            size_t l,d;
            if(!v11){ l=(p[i]>>4)+3; d=((p[i]&15)<<8|p[i+1])+1; i+=2; }
            else { int k=p[i]>>4; if(k==0&&i+2<n){ l=((p[i]&15)<<4|p[i+1]>>4)+0x11; d=((p[i+1]&15)<<8|p[i+2])+1; i+=3; }
                else if(k==1&&i+3<n){ l=((p[i]&15)<<12|p[i+1]<<4|p[i+2]>>4)+0x111; d=((p[i+2]&15)<<8|p[i+3])+1; i+=4; }
                else { l=k+1; d=((p[i]&15)<<8|p[i+1])+1; i+=2; } }
            if(d>o.size()) return Bytes(p,p+n);       // not really compressed data
            while(l--&&o.size()<len) o.push_back(o[o.size()-d]);
        } }
    if(o.size()!=len) return Bytes(p,p+n);
    return o;
}
bool Rom::readHeader(const std::string& path,std::string& code,std::string& title,int& rev,uint32_t& crc)
{
    std::ifstream f(upath(path),std::ios::binary); uint8_t h[0x200]; if(!f.read((char*)h,sizeof h)) return false;
    title.assign((char*)h,strnlen((char*)h,12)); code.assign((char*)h+12,4); for(char& c:code) if(c<32||c>126) c='#'; rev=h[0x1e];
    crc=~0u; for(int i=0;i<0x200;i++){ crc^=h[i]; for(int k=0;k<8;k++) crc=crc&1?(crc>>1)^0xEDB88320u:crc>>1; } crc=~crc; return true;
}
bool Rom::open(const std::string& path,std::string* err)
{
    uint32_t c; if(!readHeader(path,gameCode,title,revision,c)){ if(err)*err="cannot read "+path; return false; }
    std::ifstream f(upath(path),std::ios::binary|std::ios::ate); size_t n=(size_t)f.tellg(); f.seekg(0); data.resize(n); f.read((char*)data.data(),n);
    const uint32_t fnt=r32(&data[0x40]),fs=r32(&data[0x44]),fat=r32(&data[0x48]),fas=r32(&data[0x4c]);
    if(!fs||!fas||fnt+(size_t)fs>n||fat+(size_t)fas>n) return true; // no file system: fine for homebrew
    std::function<void(int,const std::string&,int)> walk=[&](int d,const std::string& pre,int depth){
        size_t e=fnt+(size_t)(d&0xfff)*8; if(depth>16||e+8>n) return; size_t q=fnt+(size_t)r32(&data[e]); int id=r16(&data[e+4]);
        while(q<n&&data[q]){ int l=data[q]&0x7f; bool dir=data[q]&0x80; if(q+1+l+2>n) return; std::string nm((char*)&data[q+1],l); q+=1+l;
            if(dir){ walk(r16(&data[q]),pre+nm+"/",depth+1); q+=2; } else files[pre+nm]=id++; } };
    walk(0xf000,"",0); return true;
}
Bytes Rom::read(const std::string& name) const
{
    auto i=files.find(name); if(i==files.end()) return {}; size_t fat=r32(&data[0x48])+(size_t)i->second*8; if(fat+8>data.size()) return {};
    uint32_t a=r32(&data[fat]),b=r32(&data[fat+4]); if(b<=a||b>data.size()) return {}; return decompress(&data[a],b-a);
}
std::vector<std::string> Rom::glob(const std::string& p) const
{
    if(p.find_first_of("*?[")==std::string::npos){ if(files.count(p)) return {p}; return {}; }
    std::vector<std::string> v; for(auto& f:files) if(globMatch(p,f.first)) v.push_back(f.first); return v;
}
std::vector<std::pair<std::string,Bytes>> narc(const Bytes& b)
{
    std::vector<std::pair<std::string,Bytes>> r; if(b.size()<0x20||memcmp(b.data(),"NARC",4)) return r;
    size_t p=r16(&b[12]); if(p+12>b.size()||memcmp(&b[p],"BTAF",4)) return r; uint32_t n=r32(&b[p+8]); size_t fat=p+12, q=p+r32(&b[p+4]);
    if(q+8>b.size()) return r; size_t names=q+8+r32(&b[q+8>b.size()-4?0:q+8]); size_t img=q+r32(&b[q+4])+8;
    bool hasNames=r32(&b[q+4])>0x18; size_t np=names,held=0,made=0;
    for(uint32_t i=0;i<n&&fat+8*i+8<=b.size();i++){ uint32_t s=r32(&b[fat+8*i]),e=r32(&b[fat+8*i+4]); std::string nm=std::to_string(i);
        if(hasNames&&np<b.size()&&b[np]&&!(b[np]&0x80)&&np+1+b[np]<=b.size()){ nm.assign((char*)&b[np+1],b[np]); np+=1+b[np]; }
        if(e>=s&&img+e<=b.size()){ if((held+=e-s)>b.size()||made>(256u<<20)) break; /* damaged: files of an archive do not overlap */ r.push_back({nm,decompress(&b[img+s],e-s)}); made+=r.back().second.size(); } }
    return r;
}
// ---- G3D resources -------------------------------------------------------------------------------------------
struct DictItem{ std::string name; const uint8_t* d; };
static std::vector<DictItem> dict(const uint8_t* b,size_t n,size_t o)
{
    std::vector<DictItem> r; if(o+8>n) return r; int cnt=b[o+1]; size_t e=o+r16(b+o+6); if(e+4>n) return r; int us=r16(b+e),no=r16(b+e+2);
    for(int i=0;i<cnt;i++){ size_t d=e+4+(size_t)i*us,nm=e+no+(size_t)i*16; if(d+us>n||nm+16>n) break; r.push_back({std::string((char*)b+nm,strnlen((char*)b+nm,16)),b+d}); }
    return r;
}
static const uint8_t* block(const Bytes& b,const char* m,size_t& left)
{
    if(b.size()<20) return nullptr; int n=r16(&b[14]); for(int i=0;i<n&&16+4*i+4<=(int)b.size();i++){ size_t o=r32(&b[16+4*i]); if(o+8<=b.size()&&!memcmp(&b[o],m,4)){ left=b.size()-o; return &b[o]; } }
    return nullptr;
}
TexSet parseTex(const Bytes& f)
{
    TexSet s; size_t n; const uint8_t* t=block(f,"TEX0",n); if(!t||n<0x3c) return s;
    const size_t td=r32(t+0x14),cd=r32(t+0x24),ci=r32(t+0x28),pd=r32(t+0x38);
    static const int bpp[8]={0,8,2,4,8,2,8,16};
    for(auto& i:dict(t,n,r16(t+0xe))){ RawTex x; x.name=i.name; x.param=r32(i.d); x.w=8<<((x.param>>20)&7); x.h=8<<((x.param>>23)&7); x.format=(x.param>>26)&7;
        size_t o=(size_t)(x.param&0xffff)*8; x.size=(size_t)x.w*x.h*bpp[x.format]/8;
        if(x.format==5){ x.idxSize=x.size/2; if(ci+o/2+x.idxSize>n||cd+o+x.size>n) continue; x.idx=t+ci+o/2; x.data=t+cd+o; }
        else { if(td+o+x.size>n) continue; x.data=t+td+o; }
        s.tex.push_back(x); }
    for(auto& i:dict(t,n,r32(t+0x34))){ RawPal p; p.name=i.name; size_t o=pd+(size_t)r16(i.d)*8; if(o>=n) continue; p.data=t+o; p.size=n-o; s.pal.push_back(p); }
    return s;
}
bool decode(const RawTex& t,const RawPal* p,Texture& o)
{
    if(!t.data||!t.format||(!p&&t.format!=7)) return false;
    o.name=t.name; o.palName=p?p->name:""; o.w=t.w; o.h=t.h; o.format=t.format; o.param=t.param; const size_t n=(size_t)t.w*t.h; o.rgba.assign(n,0);
    auto col=[&](size_t i)->uint16_t{ return p&&i*2+2<=p->size?r16(p->data+i*2):0; }; const bool z=t.param>>29&1;
    auto e5=[](int v){return (uint32_t)(v*255/31);};
    switch(t.format){
    case 1: for(size_t i=0;i<n;i++){ int c=t.data[i]&31,a=t.data[i]>>5; a=(a<<2)+(a>>1); o.rgba[i]=(rgb15(col(c))&0xffffff)|(e5(a)<<24); } break;
    case 6: for(size_t i=0;i<n;i++){ int c=t.data[i]&7,a=t.data[i]>>3; o.rgba[i]=(rgb15(col(c))&0xffffff)|(e5(a)<<24); } break;
    case 2: for(size_t i=0;i<n;i++){ int c=t.data[i/4]>>(i%4*2)&3; o.rgba[i]=!c&&z?0:rgb15(col(c)); } break;
    case 3: for(size_t i=0;i<n;i++){ int c=t.data[i/2]>>(i%2*4)&15; o.rgba[i]=!c&&z?0:rgb15(col(c)); } break;
    case 4: for(size_t i=0;i<n;i++){ int c=t.data[i]; o.rgba[i]=!c&&z?0:rgb15(col(c)); } break;
    case 7: for(size_t i=0;i<n;i++){ uint16_t c=r16(t.data+i*2); o.rgba[i]=c&0x8000?rgb15(c):0; } break;
    case 5: for(int by=0;by<t.h/4;by++)for(int bx=0;bx<t.w/4;bx++){ size_t b=(size_t)by*(t.w/4)+bx; uint32_t bits=r32(t.data+b*4); uint16_t ix=r16(t.idx+b*2); size_t pb=(ix&0x3fff)*2; int m=ix>>14;
            uint16_t c0=col(pb),c1=col(pb+1); auto mix=[&](int a,int b2,int s){ int v=0; for(int k=0;k<15;k+=5) v|=((((c0>>k)&31)*a+((c1>>k)&31)*b2)>>s)<<k; return (uint16_t)v; };
            uint32_t c[4]={rgb15(c0),rgb15(c1),0,0};
            if(m==0) c[2]=rgb15(col(pb+2)); else if(m==1) c[2]=rgb15(mix(1,1,1)); else if(m==2){c[2]=rgb15(col(pb+2));c[3]=rgb15(col(pb+3));} else {c[2]=rgb15(mix(5,3,3));c[3]=rgb15(mix(3,5,3));}
            for(int y=0;y<4;y++)for(int x=0;x<4;x++) o.rgba[(size_t)(by*4+y)*t.w+bx*4+x]=c[bits>>((y*4+x)*2)&3]; }
        break;
    }
    return true;
}
TexPtr Texture::publish() const
{
    auto c=std::make_shared<CapTexture>(); c->w=w;c->h=h;c->rgba=rgba;c->tag=name; for(uint32_t v:rgba){ int a=v>>24; if(a<255)c->hasAlpha=true; if(a&&a<255)c->translucent=true; }
    c->hash=texHash(w,h,rgba.data()); return c;
}
// ---- Models ----------------------------------------------------------------------------------------------------
struct M43{ float m[12]={1,0,0,0,1,0,0,0,1,0,0,0}; };
static M43 mul(const M43& a,const M43& b){ M43 r; for(int i=0;i<4;i++)for(int j=0;j<3;j++){ float s=i==3?b.m[9+j]:0; for(int k=0;k<3;k++) s+=a.m[i*3+k]*b.m[k*3+j]; r.m[i*3+j]=s; } return r; } // row vectors: a first
static void displayList(const uint8_t* d,size_t n,M43 cur,const std::vector<M43>& stack,ModelPart& part,int tw,int th)
{
    std::vector<ModelVertex> strip; int mode=-1; ModelVertex v{}; v.color[0]=v.color[1]=v.color[2]=31; float px=0,py=0,pz=0; float scale[3]={1,1,1};
    static const uint8_t cnt[0x80]={0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, 1,0,1,1,1,0,16,12,16,12,9,3,3,0,0,0, 1,1,1,2,1,1,1,1,1,1,1,1,0,0,0,0, 1,1,1,1,32,0,0,0,0,0,0,0,0,0,0,0, 1,0};
    auto fx=[](int32_t x){return x/4096.f;};
    auto emit=[&]{ ModelVertex o=v; float x=px*scale[0],y=py*scale[1],z=pz*scale[2]; for(int j=0;j<3;j++) o.pos[j]=x*cur.m[j]+y*cur.m[3+j]+z*cur.m[6+j]+cur.m[9+j];
        for(int j=0;j<3;j++) o.normal[j]=v.normal[0]*cur.m[j]+v.normal[1]*cur.m[3+j]+v.normal[2]*cur.m[6+j]; strip.push_back(o); size_t k=strip.size(); auto& t=part.v;
        auto tri=[&](size_t a,size_t b,size_t c){t.push_back(strip[a]);t.push_back(strip[b]);t.push_back(strip[c]);};
        if(mode==0&&k%3==0) tri(k-3,k-2,k-1); else if(mode==1&&k%4==0){tri(k-4,k-3,k-2);tri(k-4,k-2,k-1);}
        else if(mode==2&&k>=3){ if(k&1) tri(k-3,k-2,k-1); else tri(k-2,k-3,k-1);} else if(mode==3&&k>=4&&k%2==0){tri(k-4,k-3,k-1);tri(k-4,k-1,k-2);} };
    size_t p=0; while(p+4<=n){ uint8_t c[4]; memcpy(c,d+p,4); p+=4;
        for(int i=0;i<4;i++){ int op=c[i]; if(op>=0x72) continue; int k=cnt[op]; if(p+4u*k>n) return; const uint8_t* a=d+p; p+=4u*k;
            auto s16=[&](int o){return (int16_t)r16(a+o);}; uint32_t w=k?r32(a):0; auto s10=[&](int s){ int q=w>>s&0x3ff; return q&0x200?q-0x400:q; };
            switch(op){
            case 0x14: if((w&31)<stack.size()) cur=stack[w&31]; break;
            case 0x1b: for(int j=0;j<3;j++) scale[j]*=fx((int32_t)r32(a+4*j)); break;
            case 0x20: v.color[0]=w&31;v.color[1]=w>>5&31;v.color[2]=w>>10&31; break;
            case 0x21: for(int j=0;j<3;j++) v.normal[j]=s10(j*10)/512.f; break;
            case 0x22: v.uv[0]=s16(0)/16.f/tw; v.uv[1]=s16(2)/16.f/th; break;
            case 0x23: px=fx(s16(0));py=fx(s16(2));pz=fx(s16(4)); emit(); break;
            case 0x24: px=s10(0)/64.f;py=s10(10)/64.f;pz=s10(20)/64.f; emit(); break;
            case 0x25: px=fx(s16(0));py=fx(s16(2)); emit(); break; case 0x26: px=fx(s16(0));pz=fx(s16(2)); emit(); break; case 0x27: py=fx(s16(0));pz=fx(s16(2)); emit(); break;
            case 0x28: px+=s10(0)/4096.f;py+=s10(10)/4096.f;pz+=s10(20)/4096.f; emit(); break;
            case 0x40: mode=w&3; strip.clear(); break; case 0x41: mode=-1; break; } } }
}
std::vector<Model> parseModels(const Bytes& f,bool geometry)
{
    std::vector<Model> out; size_t n; const uint8_t* b=block(f,"MDL0",n); if(!b) return out;
    for(auto& mi:dict(b,n,8)){ size_t mo=r32(mi.d); if(mo+0x40>n) continue; const uint8_t* m=b+mo; size_t ml=n-mo; Model M; M.name=mi.name;
        const size_t oS=r32(m+4),oM=r32(m+8),oH=r32(m+12); if(oS>=ml||oM+4>=ml||oH>=ml) continue; const float posScale=(int32_t)r32(m+0x1c)/4096.f;
        const uint8_t* ms=m+oM; size_t mn=ml-oM; auto mats=dict(ms,mn,4); std::vector<std::string> mt(mats.size()),mp(mats.size());
        auto assign=[&](size_t o,std::vector<std::string>& dst){ for(auto& t:dict(ms,mn,o)){ size_t lo=r16(t.d); int c=t.d[2]; for(int i=0;i<c&&lo+i<mn;i++) if(ms[lo+i]<dst.size()) dst[ms[lo+i]]=t.name; } };
        assign(r16(ms),mt); assign(r16(ms+2),mp);
        for(size_t i=0;i<mats.size();i++) if(!mt[i].empty()) M.texPal.push_back({mt[i],mp[i]});
        for(int j=0;j<3;j++){M.min[j]=1e9f;M.max[j]=-1e9f;}
        if(geometry){
            // node matrices
            auto nodes=dict(m,ml,0x40); std::vector<M43> local(nodes.size());
            for(size_t i=0;i<nodes.size();i++){ size_t o=0x40+r32(nodes[i].d); if(o+4>ml) continue; const uint8_t* q=m+o; int fl=r16(q); int16_t m0=(int16_t)r16(q+2); q+=4; M43& L=local[i]; auto f32=[&]{float v=(int32_t)r32(q)/4096.f;q+=4;return v;}; auto f16=[&]{float v=(int16_t)r16(q)/4096.f;q+=2;return v;};
                float T[3]={0,0,0},S[3]={1,1,1}; if(!(fl&1)) for(float& x:T)x=f32();
                if(!(fl&2)){ if(fl&8){ float A=f16(),B=f16(); int row=fl>>4&3,neg=fl>>8; int piv=fl>>4&15; (void)row; float one=neg&1?-1.f:1.f,C=neg&2?-B:B,D=neg&4?-A:A; float r[9]={0}; int pr=piv/3,pc=piv%3; int r1=pr==0?1:0,r2=pr==2?1:2,c1=pc==0?1:0,c2=pc==2?1:2; r[pr*3+pc]=one;r[r1*3+c1]=A;r[r1*3+c2]=B;r[r2*3+c1]=C;r[r2*3+c2]=D; memcpy(L.m,r,36); }
                    else { L.m[0]=m0/4096.f; for(int j=1;j<9;j++) L.m[j]=f16(); } }
                if(!(fl&4)) for(float& x:S)x=f32(); for(int r=0;r<3;r++)for(int c=0;c<3;c++) L.m[r*3+c]*=S[r]; for(int j=0;j<3;j++)L.m[9+j]=T[j]; }
            std::vector<M43> stack(32); M43 cur; int mat=0; auto shapes=dict(m+oH,ml-oH,0); TexSet ts=parseTex(f);
            size_t s=oS; while(s<ml){ int op=m[s]&31,fl=m[s]>>5; s++; if(op==1) break;
                switch(op){ case 0:break; case 2:s+=2;break; case 3: if(s<ml)cur=stack[m[s]&31]; s++;break; case 4: mat=m[s++]; break;
                case 5:{ int si=m[s++]; if((size_t)si<shapes.size()){ size_t so=oH+r32(shapes[si].d); if(so+16<=ml){ size_t o=so+r32(m+so+8),l=r32(m+so+12); if(o+l<=ml){ ModelPart P; P.material=mat; int tw=8,th=8; if((size_t)mat<mats.size()){ P.texture=mt[mat];P.palette=mp[mat]; size_t mdo=r32(mats[mat].d); if(mdo+0x24<=mn){ P.texParam=r32(ms+mdo+0x14); tw=r16(ms+mdo+0x20); th=r16(ms+mdo+0x22);} if(!tw)tw=8; if(!th)th=8; }
                    displayList(m+o,l,cur,stack,P,tw,th); for(auto& v:P.v)for(int j=0;j<3;j++){ v.pos[j]*=posScale; M.min[j]=std::min(M.min[j],v.pos[j]);M.max[j]=std::max(M.max[j],v.pos[j]); } M.parts.push_back(std::move(P)); } } } break; }
                case 6:{ int node=m[s]; s+=3; int st=-1,rs=-1; if(fl&1) st=m[s++]; if(fl&2) rs=m[s++]; if(rs>=0) cur=stack[rs&31]; if((size_t)node<local.size()) { M43 L=local[node]; for(int j=0;j<3;j++) L.m[9+j]/=posScale?posScale:1; cur=mul(L,cur);} if(st>=0) stack[st&31]=cur; break; }
                case 7: case 8: { s++; if(fl&1)s++; if(fl&2)s++; break; }
                case 9: { s++; int c=m[s++]; s+=3u*c; break; } case 10: s+=8;break; case 11:break; case 12: case 13: s+=2;break; default: s=ml; } }
        }
        out.push_back(std::move(M)); }
    return out;
}
}
