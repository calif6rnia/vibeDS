// LINK: render scene fx profile core shared
// Usage: test_render [packetDir] [outDir]. Renders packets offscreen in several configurations, checks invariants and writes PNGs.
#include <QGuiApplication>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QImage>
#include <QDir>
#include <QElapsedTimer>
#include <cstdio>
#include <cmath>
#include <algorithm>
#include "render/SceneRenderer.h"
#include "core/PacketIO.h"
#include "profile/ProfileRuntime.h"
using namespace duo;
static PacketPtr synth(){ // checker floor + box + HUD strip, enough to test the renderer without a game
    auto p=std::make_shared<FramePacket>(); auto s=std::make_shared<CapScene>(); s->sceneId=1; s->dispCnt=1|8|16; s->clearAttr1=(31u<<16)|(0x3Fu<<24)|(20<<10)|(12<<5)|6; s->clearAttr2=0x7FFF; for(auto& t:s->toon) t=0x7FFF;
    CapMatrix m{}; for(int i=0;i<4;i++) m.pos[i*5]=m.vec[i*5]=4096; m.pos[14]=-10*4096; m.pos[13]=-2*4096; float f=1/std::tan(0.4f); float n=1,F=60; m.proj[0]=int(f*0.75f*4096); m.proj[5]=int(f*4096); m.proj[10]=int(-(F+n)/(F-n)*4096); m.proj[11]=-4096; m.proj[14]=int(-2*F*n/(F-n)*4096); s->matrices.push_back(m);
    auto t=std::make_shared<CapTexture>(); t->hash=77; t->w=t->h=16; for(int i=0;i<256;i++) t->rgba.push_back(((i/16/4+i%16/4)&1)?0xFF60C060:0xFF308030); s->textures.push_back(t);
    auto quad=[&](float a[4][3],int r,int g,int b,int tex,uint32_t attr){ CapPolygon q{}; q.firstVertex=s->vertices.size(); q.count=4; q.mode=1; q.hwAccepted=true; q.group=s->polygons.size(); q.attr=attr; q.texture=tex; q.texParam=3<<16; q.viewport[2]=256; q.viewport[3]=192; for(int i=0;i<4;i++){ CapVertex v{}; for(int k=0;k<3;k++) v.pos[k]=int16_t(std::clamp(a[i][k],-7.9f,7.9f)*4096); v.color[0]=r;v.color[1]=g;v.color[2]=b; v.uv[0]=(i==1||i==2)*16*16*8; v.uv[1]=(i>1)*16*16*8; s->vertices.push_back(v);} s->polygons.push_back(q); };
    float fl[4][3]={{-7.9f,0,7.9f},{7.9f,0,7.9f},{7.9f,0,-7.9f},{-7.9f,0,-7.9f}}; quad(fl,31,31,31,0,(31<<16)|0xC0);
    for(int k=-3;k<=3;k++){ float x=k*2.2f; float a[4][3]={{x-.6f,0,1},{x+.6f,0,1},{x+.6f,2,1},{x-.6f,2,1}}; quad(a,31,10+k*3,5,-1,(31<<16)|0xC0|((k+4)<<24)); float b[4][3]={{x+.6f,0,1},{x+.6f,0,-1},{x+.6f,2,-1},{x+.6f,2,1}}; quad(b,20,6,3,-1,(31<<16)|0xC0|((k+4)<<24)); }
    p->scene=s; p->bottom.has3D=true; for(int i=0;i<256*192;i++){ int y=i/256; p->bottom.above[i]=y>=160?0x60403020u:0xFF000000u; p->bottom.below[i]=0xFF804020u; p->bottom.final[i]=0xFF804020u; p->top.final[i]=0xFF202020u+(i%256); } p->frame=1; return p; }
struct Img{ std::vector<uint8_t> d; int w=0,h=0; };
static void save(const Img& i,const QString& f){ if(i.w) QImage(i.d.data(),i.w,i.h,i.w*4,QImage::Format_RGBX8888).copy().save(f); }
int main(int argc,char** argv){ setvbuf(stdout,nullptr,_IONBF,0);
    QGuiApplication app(argc,argv); QSurfaceFormat f; f.setVersion(4,3); f.setProfile(QSurfaceFormat::CoreProfile); f.setRenderableType(QSurfaceFormat::OpenGL);
    QOpenGLContext c; c.setFormat(f); if(!c.create()){ printf("FAIL no context\n"); return 1; } QOffscreenSurface s; s.setFormat(c.format()); s.create(); c.makeCurrent(&s);
    QString in=argc>1?argv[1]:"build_logs/packets", out=argc>2?argv[2]:"build_logs/render"; QDir().mkpath(out); int fails=0;
    std::vector<std::pair<QString,PacketPtr>> pk; for(auto& e:QDir(in).entryInfoList({argc>3?QString(argv[3]):QString("*.pkt")},QDir::Files,QDir::Name)){ auto p=loadPacket(e.filePath().toStdString()); if(p) pk.push_back({e.completeBaseName(),p}); else { printf("FAIL cannot load %s\n",qPrintable(e.filePath())); fails++; } }
    pk.push_back({"synthetic",synth()});
    SceneRenderer::Output lo;
    { SceneRenderer R; std::string err; if(!R.init(&err)){ printf("FAIL init %s\n",err.c_str()); return 1; } R.setSynchronous(true);
    printf("GPU: %s\n",(const char*)c.functions()->glGetString(0x1F01)); 
    auto shot=[&](PacketPtr p,Settings st,CameraParams cam,float aspect,int w,int h,int warm=24){ SceneRenderer::Request q; q.prev=p; q.cur=p; q.s=&st; q.cam=cam; q.width=w; q.height=h; q.aspect=aspect; q.bottomIsMain=p->bottom.has3D||!p->top.has3D; for(int i=0;i<warm;i++){ lo=R.render(q); if(i==0) R.readback(lo.main,1,1); } Img r; r.w=lo.mainW; r.h=lo.mainH; r.d=R.readback(lo.main,r.w,r.h); return r; };
    auto lowDiff=[&](const Img& a,const CapScreen& sc){ double t=0; for(int y=0;y<192;y++)for(int x=0;x<256;x++){ int X0=x*a.w/256,X1=(x+1)*a.w/256,Y0=y*a.h/192,Y1=(y+1)*a.h/192; for(int k=0;k<3;k++){ double m=0; int n=0; for(int Y=Y0;Y<Y1;Y++)for(int X=X0;X<X1;X++,n++) m+=a.d[(size_t)(Y*a.w+X)*4+k]; t+=std::fabs(m/std::max(n,1)-((sc.final[y*256+x]>>(8*k))&255)); } } return t/(256*192*3); };
    for(auto& [name,p]:pk){ bool has=p->bottom.has3D||p->top.has3D; const CapScreen& ms=(p->bottom.has3D||!p->top.has3D)?p->bottom:p->top; CameraParams id; R.resetHistory(); QString b=out+"/"+name+"_";
        Settings st; st.gfx_remaster=false; auto a=shot(p,st,id,16/9.f,1024,768,2); save(a,b+"standard.png"); int bad=0; for(int y=0;y<192;y++)for(int x=0;x<256;x++){ size_t o=((size_t)(y*4+2)*a.w+x*4+2)*4; uint32_t v=a.d[o]|a.d[o+1]<<8|a.d[o+2]<<16; bad+=v!=(ms.final[y*256+x]&0xFFFFFF); } printf("%s standard exact: %s (%d px differ)\n",qPrintable(name),bad?"FAIL":"PASS",bad); fails+=bad!=0;
        if(!has) { auto z=shot(p,Settings(),id,0,1440,1080,3); save(z,b+"2d_filtered.png"); continue; }
        Settings pl; pl.gfx_ao=0; pl.gfx_shadows=false; pl.gfx_rim=false; pl.gfx_subdiv=0; pl.gfx_smooth=false; pl.gfx_temporal=false; pl.gfx_billboards=false; pl.gfx_replacements=false; pl.gfx_texfilter=0; pl.gfx_texscale=1; pl.gfx_uifilter=0;
        auto p43=shot(p,pl,id,4/3.f,1024,768); save(p43,b+"plain43.png"); printf("%s plain 4:3 vs final: mean abs diff %.2f/255 draws=%d\n",qPrintable(name),lowDiff(p43,ms),lo.drawCalls);
        auto p169=shot(p,pl,id,16/9.f,1366,768); save(p169,b+"plain169.png"); { double t=0; size_t n=0; int ox=(p169.w-p43.w)/2; for(int y=0;y<p43.h;y++)for(int x=0;x<p43.w;x++)for(int k=0;k<3;k++,n++) t+=std::abs(p43.d[(size_t)(y*p43.w+x)*4+k]-p169.d[(size_t)(y*p169.w+x+ox)*4+k]); t/=n; printf("%s 16:9 centre vs 4:3: %.2f/255 %s\n",qPrintable(name),t,t<6?"PASS":"FAIL"); fails+=t>=6; }
        Settings fu; auto r=shot(p,fu,id,16/9.f,1920,1080); save(r,b+"remaster169.png"); QElapsedTimer tm; tm.start(); { SceneRenderer::Request q; q.prev=p;q.cur=p;q.s=&fu;q.width=1920;q.height=1080;q.aspect=16/9.f;q.bottomIsMain=&ms==&p->bottom; double g=0,B=0,Su=0,Po=0; std::vector<double> gs; for(int i=0;i<60;i++){ lo=R.render(q); g+=lo.gpuMs; gs.push_back(lo.gpuMs); B+=lo.buildMs; Su+=lo.submitMs; Po+=lo.postMs; } std::sort(gs.begin(),gs.end()); printf("  gpu median %.2f min %.2f; cpu build %.2f submit %.2f post %.2f\n",gs[30],gs[0],B/60,Su/60,Po/60); R.readback(lo.main,1,1); printf("%s 1080p remaster: gpu %.2f ms, wall %.2f ms/frame, draws %d, scene %dx%d\n",qPrintable(name),g/60,tm.nsecsElapsed()/60e6,lo.drawCalls,lo.sceneW,lo.sceneH); }
        save(shot(p,fu,id,4/3.f,1440,1080),b+"remaster43.png"); CameraParams z; z.zoom=0.7f; save(shot(p,fu,z,16/9.f,1280,720),b+"zoom.png"); z=CameraParams(); z.perspective=0.7f; save(shot(p,fu,z,16/9.f,1280,720),b+"persp.png"); z=CameraParams(); z.yaw=25; z.pitch=-10; save(shot(p,fu,z,16/9.f,1280,720),b+"yaw.png"); Settings wf; wf.gfx_wireframe=true; save(shot(p,wf,id,16/9.f,1280,720),b+"wire.png"); }
    }
    // 2D-only and second-screen paths, GL state restoration, dual-3D reuse
    if(pk.size()>1){ SceneRenderer R; std::string e; R.init(&e); R.setSynchronous(true); Settings st; auto p=pk[0].second; auto q2=std::make_shared<FramePacket>(*p); bool bm=p->bottom.has3D; SceneRenderer::Request q; q.prev=q.cur=p; q.s=&st; q.width=1280; q.height=720; q.aspect=16/9.f; q.bottomIsMain=bm;
        for(int i=0;i<4;i++) lo=R.render(q); auto a=R.readback(lo.main,lo.mainW,lo.mainH); Img se; se.w=lo.secondW; se.h=lo.secondH; se.d=R.readback(lo.second,se.w,se.h); save(se,out+"/second.png");
        auto& ms=bm?q2->bottom:q2->top; ms.has3D=false; ms.bitmapDisplay=true; q2->frame++; q.prev=p; q.cur=q2; auto o2=R.render(q); auto b=R.readback(o2.main,o2.mainW,o2.mainH); bool same=a==b; printf("dual-3D reuse of the hi-res picture: %s\n",same?"PASS":"FAIL"); fails+=!same;
        ms.final.fill(0xFF0000FF); q2->frame++; o2=R.render(q); b=R.readback(o2.main,o2.mainW,o2.mainH); bool red=o2.mainW*3==o2.mainH*4&&b[0]==255&&b[1]==0; printf("dual-3D mismatch shows the bitmap: %s\n",red?"PASS":"FAIL"); fails+=!red;
        auto* g=c.functions(); GLint prog=1,fb=1; g->glGetIntegerv(0x8B8D,&prog); g->glGetIntegerv(0x8CA6,&fb); bool ok=!prog&&!fb&&!g->glIsEnabled(0x0BE2)&&!g->glIsEnabled(0x0B71)&&g->glGetError()==0; printf("GL state clean, no GL errors: %s\n",ok?"PASS":"FAIL"); fails+=!ok; }
    if(pk.size()>2){ SceneRenderer R; std::string e; R.init(&e); R.setSynchronous(true); Settings st; SceneRenderer::Request q; q.prev=pk[0].second; q.cur=pk[1].second; q.s=&st; q.width=1280; q.height=720; q.aspect=16/9.f; q.bottomIsMain=q.cur->bottom.has3D; for(int i=1;i<=3;i++){ q.t=i/3.f; lo=R.render(q); Img m; m.w=lo.mainW; m.h=lo.mainH; m.d=R.readback(lo.main,m.w,m.h); save(m,out+QString("/interp%1.png").arg(i)); } }
    c.doneCurrent(); printf("%s (%d failures)\n",fails?"FAIL":"PASS",fails); return fails?1:0;
}
