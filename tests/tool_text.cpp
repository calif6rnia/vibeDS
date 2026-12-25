// LINK: core shared profile
// tool_text OUTPREFIX A.pkt B.pkt ... : what the automatic lettering makes of saved frames, in this order. Per screen a picture with the original on the left and the redrawn letters on the right (4x), and the time it took.
#include "core/PacketIO.h"
#include "profile/HiresText.h"
#include "profile/ProfileRuntime.h"
#include <QFileInfo>
#include <QImage>
#include <chrono>
#include <cstdio>
using namespace duo;
int main(int c,char** v){ std::vector<LetterLine> seen[2]; HiresText T[2]; for(auto& t:T) t.finish(); double worst=0,sum=0; int n=0; for(int a=2;a<c;a++){ auto p=loadPacket(v[a]); if(!p){ printf("cannot read %s\n",v[a]); continue; }
    for(int k=0;k<2;k++){ const CapScreen& s=k?p->bottom:p->top; const auto t0=std::chrono::steady_clock::now(); auto o=T[k].process(s,true,false,&seen[k]); const double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t0).count(); worst=std::max(worst,ms); sum+=ms; n++; if(!o->glyphs) continue;
        const int Z=4,W=256*Z,H=192*Z; QImage im(W*2,H,QImage::Format_RGBA8888); const auto& src=s.has3D?s.above:s.final; auto px=[&](int x,int y){ return (uint32_t*)im.scanLine(y)+x; };
        for(int y=0;y<H;y++)for(int x=0;x<W;x++){ const size_t i=(size_t)(y/Z)*256+x/Z; auto over=[&](uint32_t q){ if(!s.has3D) return q|0xFF000000u; const uint32_t f=0x604838; const float w=(q>>24)/255.f; uint32_t r=0xFF000000u; for(int b=0;b<24;b+=8) r|=(uint32_t)std::min(255.f,(q>>b&255)+(f>>b&255)*w)<<b; return r; }; *px(x,y)=over(src[i]); *px(W+x,y)=over(o->above[i]); }
        for(auto& q:o->sprites) if(q.tex) for(int y=0;y<q.h*Z;y++)for(int x=0;x<q.w*Z;x++){ const int X=int(q.x*Z)+x,Y=int(q.y*Z)+y; if(X<0||Y<0||X>=W||Y>=H) continue; float cov=0; const int S=q.tex->w/int(q.w)/Z; for(int j=0;j<S;j++)for(int i=0;i<S;i++) cov+=(q.tex->rgba[(size_t)(y*S+j)*q.tex->w+x*S+i]>>24)/255.f; cov/=S*S; uint32_t* d=px(W+X,Y); uint32_t r=0xFF000000u; for(int b=0;b<3;b++) r|=(uint32_t)(q.color[b]*255*cov+(*d>>(8*b)&255)*(1-cov)+.5f)<<(8*b); *d=r; }
        const QString f=QString("%1%2_%3.png").arg(v[1],QFileInfo(v[a]).completeBaseName(),k?"b":"t"); im.save(f); printf("%s %d letters %.2f ms\n",qPrintable(f),o->glyphs,ms); } }
    printf("%d screens, mean %.2f ms, worst %.2f ms\n",n,sum/std::max(1,n),worst); }
