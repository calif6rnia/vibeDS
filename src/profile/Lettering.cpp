#include "Lettering.h"
#include "Runs.h"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <numeric>
namespace duo {
namespace {
inline int lum(uint32_t c){ return (int(c&255)*77+int(c>>8&255)*150+int(c>>16&255)*29)>>8; }
inline int apart(uint32_t a,uint32_t b){ int d=std::abs(lum(a)-lum(b)); for(int s=0;s<24;s+=8) d=std::max(d,std::abs(int(a>>s&255)-int(b>>s&255))*2/3); return std::max(d,std::abs(int(a>>24)-int(b>>24))/2); }
struct Group { std::vector<int> m; int x0,y0,x1,y1; };
struct Dsu { std::vector<int> p; explicit Dsu(size_t n):p(n){ std::iota(p.begin(),p.end(),0); } int at(int i){ while(p[i]!=i) i=p[i]=p[p[i]]; return i; } void join(int a,int b){ p[at(a)]=at(b); } };
}
// Letters whose edges are mixed from the ink and one plain ground colour. For each of the main ground colours, the pieces that differ from it are looked at in one tone (ink or not);
// the lines found there are writing, and count as soft when a good part of their pixels is a mixture.
void Lettering::find(const uint32_t* img,int W,int H,const uint8_t* skip,const std::vector<LetterLine>& known,uint32_t none)
{
    soft.clear(); std::vector<uint8_t> done; const int N=W*H; struct Back{ uint32_t c; int n; }; std::vector<Back> back; // colours of long runs, not of dots
    { std::vector<std::pair<uint32_t,int>> r; for(int y=0;y<H;y++) for(int x=0;x<W;){ const uint32_t c=img[y*W+x]; int e=x+1; while(e<W&&img[y*W+e]==c) e++; if(e-x>=5&&c!=none) r.push_back({c,e-x}); x=e; } std::sort(r.begin(),r.end()); for(size_t i=0;i<r.size();){ size_t j=i; int n=0; while(j<r.size()&&r[j].first==r[i].first) n+=r[j++].second; if(n>=250) back.push_back({r[i].first,n}); i=j; } std::sort(back.begin(),back.end(),[](auto&a,auto&b){return a.n>b.n;}); if(back.size()>4) back.resize(4); }
    std::vector<int> q,id; Runs runs; std::vector<uint32_t> flat; Lettering one;
    for(auto& B:back){ struct Piece{ int x0,y0,x1,y1,from,n; uint32_t ink; bool mixed; }; std::vector<Piece> ps; std::vector<int> px; id.assign(N,-1); bool anyMixed=false; int b[4]; for(int k=0;k<4;k++) b[k]=B.c>>(8*k)&255;
        runs.build(W,H,[&](int i){ return img[i]!=B.c; },[](int,int){ return true; });
        for(auto& R:runs.first){ const auto& c=runs.box[R]; if(c.x0==0||c.y0==0||c.x1==W||c.y1==H||c.x1-c.x0>40||c.y1-c.y0>20||c.n<2) continue; const int x0=c.x0,y0=c.y0,x1=c.x1-1,y1=c.y1-1; int far=0; uint32_t ink=0; bool taken=false; q.clear();
            for(int r=R;r>=0;r=runs.next[r]) for(int i=runs.y[r]*W+runs.a[r],e=runs.y[r]*W+runs.b[r];i<e;i++){ q.push_back(i); taken|=(skip&&skip[i])||(!done.empty()&&done[i]); const uint32_t v=img[i]; int d=0; for(int s=0;s<4;s++) d+=std::abs(int(v>>(8*s)&255)-b[s]); if(d>far){ far=d; ink=v; } }
            if(taken||far<110||(none&&(ink>>24)>8)) continue; // ink that lets the scene through stays with the game: its own blend is right
            int a[4]; float aa=0; for(int s=0;s<4;s++){ a[s]=int(ink>>(8*s)&255)-b[s]; aa+=float(a[s]*a[s]); } int mid=0; bool ok=true; for(int p:q){ const uint32_t v=img[p]; float d=0; int e[4]; for(int s=0;s<4;s++){ e[s]=int(v>>(8*s)&255)-b[s]; d+=float(e[s]*a[s]); } const float t=d/aa; float r=0; for(int s=0;s<4;s++){ const float z=e[s]-t*a[s]; r+=z*z; } if(t<-.02f||r>aa*.0121f){ ok=false; break; } mid+=t>.1f&&t<.9f; } if(!ok) continue;
            for(int p:q) id[p]=(int)ps.size(); ps.push_back({x0,y0,x1+1,y1+1,(int)px.size(),(int)q.size(),ink,mid*100>=(int)q.size()*12}); px.insert(px.end(),q.begin(),q.end()); anyMixed|=ps.back().mixed; }
        if(!anyMixed) continue;
        // letters of one text can have slightly different strongest tones: the strongest of all counts
        for(auto& p:ps) for(auto& o:ps) if(o.ink!=p.ink&&apart(o.ink,p.ink)<40&&apart(o.ink,B.c)>apart(p.ink,B.c)) p.ink=o.ink;
        flat.assign(N,none); auto tone=[&](int p,uint32_t ink){ float d=0,aa=0; for(int s=0;s<4;s++){ const int a=int(ink>>(8*s)&255)-b[s]; d+=float(a*(int(img[p]>>(8*s)&255)-b[s])); aa+=float(a*a); } return std::clamp(d/aa,0.f,1.f); };
        for(auto& p:ps) for(int k=p.from;k<p.from+p.n;k++) if(tone(px[k],p.ink)>=.42f) flat[px[k]]=p.ink;
        one.hard(flat.data(),W,H,nullptr,known,none); std::vector<std::vector<int>> of(one.lines.size()); for(auto& s:one.shapes) for(int y=0;y<s.h;y++)for(int x=0;x<s.w;x++) if(s.rows[y]>>x&1){ const int i=id[(s.y+y)*W+s.x+x]; if(i>=0&&std::find(of[s.line].begin(),of[s.line].end(),i)==of[s.line].end()) of[s.line].push_back(i); }
        for(size_t l=0;l<of.size();l++){ int mix=0,all=0; for(int i:of[l]) for(int k=ps[i].from;k<ps[i].from+ps[i].n;k++){ const float t=tone(px[k],ps[i].ink); mix+=t>.1f&&t<.9f; all++; } if(mix*100<all*15) continue; lines.push_back(one.lines[l]); if(done.empty()) done.assign(N,0);
            for(int i:of[l]){ auto& p=ps[i]; if(done[px[p.from]]) continue; SoftShape s; s.x=p.x0;s.y=p.y0;s.w=p.x1-p.x0;s.h=p.y1-p.y0;s.color=p.ink;s.back=B.c; s.cov.assign((size_t)s.w*s.h,0); for(int k=p.from;k<p.from+p.n;k++){ const int X=px[k]%W-s.x,Y=px[k]/W-s.y; s.cov[(size_t)Y*s.w+X]=(uint8_t)(tone(px[k],p.ink)*255+.5f); done[px[k]]=1; } soft.push_back(std::move(s)); } } }
    std::vector<LetterLine> softLines; softLines.swap(lines); if(!done.empty()&&skip) for(int i=0;i<N;i++) done[i]|=skip[i]; hard(img,W,H,done.empty()?skip:done.data(),known,none); lines.insert(lines.end(),softLines.begin(),softLines.end());
}
void Lettering::hard(const uint32_t* img,int W,int H,const uint8_t* skip,const std::vector<LetterLine>& known,uint32_t none)
{
    shapes.clear(); lines.clear(); if(W<8||H<6) return;
    // 1. connected pieces of one colour that have the size of a letter
    std::vector<LetterShape> all; Runs runs; runs.build(W,H,[&](int i){ return img[i]!=none&&!(skip&&skip[i]); },[&](int i,int j){ return img[i]==img[j]; });
    struct Ref{ uint64_t key; int r; }; /* colour, then place from left to right */ std::vector<Ref> refs; for(int R:runs.first){ const auto& B=runs.box[R]; if(B.x1-B.x0<=32&&B.y1-B.y0<=16) if(!none||(img[runs.y[R]*W+runs.a[R]]>>24)<=8) refs.push_back({(uint64_t)img[runs.y[R]*W+runs.a[R]]<<32|(uint32_t)B.x0,R}); }
    std::sort(refs.begin(),refs.end(),[](auto&a,auto&b){ return a.key!=b.key?a.key<b.key:a.r<b.r; }); all.reserve(refs.size()); // artwork has thousands of tiny pieces: only colours with something as tall as a letter are looked at
    for(size_t i=0;i<refs.size();){ size_t e=i; bool body=false; while(e<refs.size()&&refs[e].key>>32==refs[i].key>>32){ auto& B=runs.box[refs[e++].r]; body|=B.y1-B.y0>=5&&B.n>=5; } if(!body){ i=e; continue; }
    for(;i<e;i++){ const int R=refs[i].r; const auto& B=runs.box[R]; const int w=B.x1-B.x0,h=B.y1-B.y0; LetterShape s; s.x=B.x0;s.y=B.y0;s.w=w;s.h=h;s.n=B.n;s.color=img[runs.y[R]*W+runs.a[R]]; for(int r=R;r>=0;r=runs.next[r]) s.rows[runs.y[r]-B.y0]|=(uint32_t)((1ull<<(runs.b[r]-runs.a[r]))-1)<<(runs.a[r]-B.x0);
        bool thick=false; for(int y=0;y+3<h&&!thick;y++){ uint32_t r=s.rows[y]&s.rows[y+1]&s.rows[y+2]&s.rows[y+3]; thick=(r&r>>1&r>>2&r>>3)!=0; } if(thick) continue; // a filled patch, not a stroke
        if(s.n==w*h&&(w>12||(h>2&&w>3))) continue; // a bar or a box
        all.push_back(s); } }
    if(all.empty()) return;
    auto edge=[&](const LetterShape& s,int& strong,int& total,int& up){ const int l=lum(s.color); for(int y=0;y<s.h;y++)for(int x=0;x<s.w;x++) if(s.rows[y]>>x&1) for(int k=0;k<4;k++){ const int X=s.x+x+(k==0)-(k==1),Y=s.y+y+(k==2)-(k==3); if(X<0||Y<0||X>=W||Y>=H) continue; const uint32_t v=img[Y*W+X]; if(v==s.color) continue; total++; strong+=apart(v,s.color)>=48; up+=l>=lum(v); } };
    for(size_t a=0;a<all.size();){ size_t e=a+1; while(e<all.size()&&all[e].color==all[a].color) e++; const int n=int(e-a); LetterShape* S=&all[a]; const uint32_t color=S->color; a=e; int ink=0; for(int i=0;i<n;i++) ink+=S[i].n; if(ink<6||n>1500) continue;
        // 2. neighbours that share their rows form a line; marks (dots, commas, accents) join afterwards
        Dsu d(n); auto tall=[&](const LetterShape& s){ return s.h>=4||(s.h==3&&s.n>=6); }; for(int i=0;i<n;i++){ if(!tall(S[i])) continue; for(int j=i+1;j<n;j++){ if(S[j].x-S[i].x-S[i].w>11) { if(S[j].x-S[i].x>44) break; continue; } if(!tall(S[j])) continue; const int o=std::min(S[i].y+S[i].h,S[j].y+S[j].h)-std::max(S[i].y,S[j].y); if(o*2>=std::min(S[i].h,S[j].h)) d.join(i,j); } }
        std::vector<Group> g; std::vector<int> of(n,-1); { std::vector<int> id(n,-1); for(int i=0;i<n;i++){ if(!tall(S[i])) continue; int& r=id[d.at(i)]; if(r<0){ r=(int)g.size(); g.push_back({{},W,H,0,0}); } auto& G=g[r]; G.m.push_back(i); of[i]=r; G.x0=std::min(G.x0,S[i].x);G.y0=std::min(G.y0,S[i].y);G.x1=std::max(G.x1,S[i].x+S[i].w);G.y1=std::max(G.y1,S[i].y+S[i].h); } }
        for(auto& G:g) if(G.y1-G.y0>18) G.m.clear();
        for(int pass=0;pass<4;pass++){ bool any=false; for(int i=0;i<n;i++) if(of[i]<0){ int best=-1,bd=99; for(size_t k=0;k<g.size();k++){ auto& G=g[k]; if(G.m.empty()) continue; const int dx=std::max({0,G.x0-S[i].x-S[i].w,S[i].x-G.x1}),top=std::min(G.y0,S[i].y),bot=std::max(G.y1,S[i].y+S[i].h); if(dx>8||bot-top>18||S[i].y+S[i].h<G.y0-3||S[i].y>G.y1+2) continue; const int m=dx*2+std::max({0,G.y0-S[i].y,S[i].y+S[i].h-G.y1}); if(m<bd){ bd=m; best=(int)k; } } if(best<0) continue; auto& G=g[best]; of[i]=best; any=true; G.m.push_back(i); G.x0=std::min(G.x0,S[i].x);G.x1=std::max(G.x1,S[i].x+S[i].w); } if(!any) break; }
        // 3. is it writing?
        struct Mark{ int k; bool sure; }; std::vector<Mark> good; bool sureColour=false;
        for(int pass=0;pass<2;pass++) for(size_t k=0;k<g.size();k++){ auto& G=g[k]; if(G.m.empty()||std::any_of(good.begin(),good.end(),[&](auto& m){return m.k==(int)k;})) continue;
            int px=0,big=0,strong=0,total=0,up=0,kinds=0; std::vector<int> body; for(int i:G.m){ px+=S[i].n; edge(S[i],strong,total,up); if(S[i].h>=5&&S[i].n>=5){ big++; body.push_back(i); } }
            if(!total||strong*100<total*80) continue; const int side=std::max(up,total-up); // on a photo the light may be on both sides, but not half and half
            for(size_t i=0;i<body.size();i++){ bool dup=false; for(size_t j=0;j<i&&!dup;j++) dup=S[body[i]].w==S[body[j]].w&&S[body[i]].h==S[body[j]].h&&!std::memcmp(S[body[i]].rows,S[body[j]].rows,sizeof S[0].rows); kinds+=!dup; }
            const int w=G.x1-G.x0,h=G.y1-G.y0; int inside=0; for(int y=G.y0;y<G.y1;y++)for(int x=G.x0;x<G.x1;x++) inside+=img[y*W+x]==color; const bool alone=(inside-px)*100<=px*12, fill=px*100>=w*h*7&&px*100<=w*h*62; if(!alone||!fill) continue; // other shapes of the colour run through it: part of a picture
            // letters of a line stand on one line or hang from one; pieces of characters (Japanese) fill the height of the band
            int base[24]={0},head[24]={0},lo=0,hi=0; for(int i:body){ base[std::clamp(S[i].y+S[i].h-G.y0,0,23)]++; head[std::clamp(S[i].y-G.y0,0,23)]++; } for(int i=0;i<23;i++){ lo=std::max(lo,base[i]+base[i+1]); hi=std::max(hi,head[i]+head[i+1]); } const bool level=std::max(lo,hi)*100>=big*55;
            bool sure=pass==0&&big>=3&&kinds>=3&&w>=14&&side*100>=total*78&&level&&h>=5;
            if(!sure&&big>=1&&h>=5){ for(auto& l:known) if(l.color==color&&G.y0>=l.y0-2&&G.y1<=l.y1+2&&G.x0>=l.x0-3&&G.x0<=l.x1+12&&side*100>=total*70) sure=true; }
            if(!sure&&pass==1&&sureColour&&big>=2&&w>=9&&side*100>=total*78&&level) sure=true; // a short word beside clear lines of the same colour
            if(sure){ good.push_back({(int)k,true}); sureColour=true; } }
        for(auto& m:good){ auto& G=g[m.k]; LetterLine L; L.color=color; L.x0=G.x0;L.x1=G.x1;L.y0=H;L.y1=0; for(int i:G.m){ L.y0=std::min(L.y0,S[i].y); L.y1=std::max(L.y1,S[i].y+S[i].h); }
            // 4. drop shadow: one other colour right below the ink, but not on the upper left of it
            auto has=[&](int X,int Y){ return X>=0&&Y>=0&&X<W&&Y<H&&img[Y*W+X]==color; }; int num[4]={0}; std::vector<uint32_t> tone[4]; const int dx[4]={1,1,0,-1},dy[4]={1,0,1,-1}; for(int i:G.m) for(int y=0;y<S[i].h;y++)for(int x=0;x<S[i].w;x++) if(S[i].rows[y]>>x&1) for(int k=0;k<4;k++){ const int X=S[i].x+x+dx[k],Y=S[i].y+y+dy[k]; if(X<0||Y<0||X>=W||Y>=H||has(X,Y)) continue; num[k]++; tone[k].push_back(img[Y*W+X]); }
            auto most=[](std::vector<uint32_t>& v,uint32_t& c){ std::sort(v.begin(),v.end()); int b=0; for(size_t i=0;i<v.size();){ size_t j=i; while(j<v.size()&&v[j]==v[i]) j++; if(int(j-i)>b){ b=int(j-i); c=v[i]; } i=j; } return b; }; uint32_t t=0; const int b=most(tone[0],t);
            if(num[0]&&b*100>=num[0]*78&&t!=none){ auto share=[&](int k){ return num[k]?int(std::count(tone[k].begin(),tone[k].end(),t)*100/num[k]):0; }; const int r=share(1),u=share(2),o=share(3); if(o<45){ L.shadow=t; L.shadowX=L.shadowY=1; L.shadowBoth=r>=60&&u>=60; } }
            const int id=(int)lines.size(); lines.push_back(L); for(int i:G.m){ S[i].line=id; shapes.push_back(S[i]); } } }
    // 5. the drop shadow of a line looks like writing too: it is redrawn with its line
    std::vector<int> to(lines.size()); int kept=0; std::vector<LetterLine> keep; for(size_t i=0;i<lines.size();i++){ auto& b=lines[i]; const bool under=std::any_of(lines.begin(),lines.end(),[&](auto& a){ return a.shadowX&&a.shadow==b.color&&a.color!=b.color&&b.x0>=a.x0-1&&b.x1<=a.x1+2&&b.y0>=a.y0-1&&b.y1<=a.y1+2; }); to[i]=under?-1:kept++; if(!under) keep.push_back(b); }
    if(keep.size()<lines.size()){ lines.swap(keep); std::erase_if(shapes,[&](auto& s){ return to[s.line]<0; }); for(auto& s:shapes) s.line=to[s.line]; }
}
}
