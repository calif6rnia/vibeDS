// LINK: render scene fx profile core shared
// test_render_profile ROM WORKDIR PKTDIR OUTDIR PROFILES : game profile (text, icons, stars, models, camera limits) through the renderer, brightness and rear bitmap checks.
#include <QGuiApplication>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QImage>
#include <QDir>
#include <QElapsedTimer>
#include <cstdio>
#include <cmath>
#include "render/SceneRenderer.h"
#include "core/PacketIO.h"
#include "profile/ProfileManager.h"
#include "profile/ProfileRuntime.h"
using namespace duo;
struct Img{ std::vector<uint8_t> d; int w=0,h=0; };
static void save(const Img& i,const QString& f){ if(i.w) QImage(i.d.data(),i.w,i.h,i.w*4,QImage::Format_RGBX8888).copy().save(f); }
static double luma(const Img& i,double x0,double y0,double x1,double y1){ double t=0; size_t n=0; for(int y=int(y0*i.h);y<int(y1*i.h);y++)for(int x=int(x0*i.w);x<int(x1*i.w);x++,n++){ const uint8_t* p=&i.d[(size_t)(y*i.w+x)*4]; t+=.299*p[0]+.587*p[1]+.114*p[2]; } return t/std::max<size_t>(n,1); }
static bool differs(const Img&a,const Img&b){ return a.w!=b.w||a.h!=b.h||a.d!=b.d; }
int main(int argc,char** argv){ setvbuf(stdout,nullptr,_IONBF,0); QGuiApplication app(argc,argv); auto A=app.arguments(); if(A.size()<6) return 2; int fails=0;
    QSurfaceFormat f; f.setVersion(4,3); f.setProfile(QSurfaceFormat::CoreProfile); f.setRenderableType(QSurfaceFormat::OpenGL); QOpenGLContext c; c.setFormat(f); if(!c.create()) return 1; QOffscreenSurface s; s.setFormat(c.format()); s.create(); c.makeCurrent(&s);
    const QString out=A[4]; QDir().mkpath(A[2]); QDir().mkpath(out); ProfileManager m(A[2]); m.setShippedDirs({A[5]}); m.identify(A[1]); printf("pack %s\n",m.prepare(A[1],nullptr)?"ok":"FAILED"); auto rt=m.runtime(); if(!rt){ printf("FAIL no runtime\n"); return 1; }
    Settings base, prof; auto sm=m.settingsMap();
#define X(t,k,d) if(sm.contains(#k)) prof.k=sm[#k].value<t>();
    DUO_SETTINGS(X)
#undef X
    printf("profile settings: "); for(auto i=sm.begin();i!=sm.end();++i) printf("%s=%s ",qPrintable(i.key()),qPrintable(i.value().toString())); printf("\n");
    { SceneRenderer R; std::string e; if(!R.init(&e)){ printf("FAIL %s\n",e.c_str()); return 1; } R.setSynchronous(true); printf("icon sprites enabled: %d\n",(int)gOverlaySpriteTextures.load());
    auto shot=[&](PacketPtr a,PacketPtr p,const Settings& st,const ProfileRuntime* pr,bool bottom,float aspect,int h,CameraParams cam=CameraParams(),int n=10){ R.resetHistory(); SceneRenderer::Request q; q.prev=a; q.cur=p; q.s=&st; q.cam=cam; q.aspect=aspect; q.height=h; q.width=int(h*2.4); q.bottomIsMain=bottom; q.profile=pr; q.wantSecond=false; SceneRenderer::Output o; for(int i=0;i<n;i++) o=R.render(q); Img r; r.w=o.mainW; r.h=o.mainH; r.d=R.readback(o.main,r.w,r.h); return r; };
    if(A.size()>6){ // perf: town at 1080p with moving phase
        auto a=loadPacket((A[3]+"/town1.pkt").toStdString()); auto pp=std::make_shared<FramePacket>(*loadPacket((A[3]+"/town3.pkt").toStdString())); auto sc=std::make_shared<CapScene>(*pp->scene); if(sc->sceneId==a->scene->sceneId) sc->sceneId++; pp->scene=sc; PacketPtr p=pp;
        for(int k=0;k<2;k++){ Settings st=prof; const char* nm[]={"all","no shadows","no ao","no subdiv","msaa0","no replacements","no post"}; if(k==1)st.gfx_shadows=false; if(k==2)st.gfx_ao=0; if(k==3)st.gfx_subdiv=0; if(k==4)st.gfx_msaa=0; if(k==5)st.gfx_replacements=false; if(k==6){st.gfx_shadows=false;st.gfx_ao=0;st.gfx_rim=false;st.gfx_temporal=false;}
            SceneRenderer::Request q; q.prev=a; q.cur=p; q.s=&st; q.aspect=16/9.f; q.width=1920; q.height=1080; q.profile=rt.get(); q.secondW=460; q.secondH=345; double g=0,b=0,su=0,po=0; int n=0; SceneRenderer::Output o; QElapsedTimer t; for(int i=0;i<180;i++){ if(i==60) t.start(); q.t=(i%3+1)/3.f; o=R.render(q); c.swapBuffers(&s); if(i>=60){ g+=o.gpuMs;b+=o.buildMs;su+=o.submitMs;po+=o.postMs;n++; } } { Img m; m.w=o.mainW; m.h=o.mainH; m.d=R.readback(o.main,m.w,m.h); if(!k) save(m,out+(getenv("DUO_FX_FULL")?"/perf_full.png":"/perf_fast.png")); } printf("%-16s wall %.2f gpu %.2f | cpu build %.2f submit %.2f post %.2f draws %d verts %d tris %d\n",nm[k],t.nsecsElapsed()/1e6/n,g/n,b/n,su/n,po/n,o.drawCalls,o.vertices,o.triangles); }
        return 0; }
    Settings plain=base; plain.gfx_ao=0; plain.gfx_shadows=false; plain.gfx_rim=false;
    for(auto& fi:QDir(A[3]).entryInfoList({"*2.pkt"},QDir::Files,QDir::Name)){ QString n=fi.completeBaseName(); n.chop(1); auto p=loadPacket(fi.filePath().toStdString()), a=loadPacket((fi.path()+"/"+n+"1.pkt").toStdString()); if(!p) { printf("FAIL load\n"); fails++; continue; } if(!a) a=p;
        for(int b=0;b<2;b++){ const CapScreen& sc=b?p->bottom:p->top; const char* side=b?"bottom":"top"; auto x=shot(a,p,base,nullptr,b,16/9.f,1080), y=shot(a,p,prof,rt.get(),b,16/9.f,1080); save(x,out+"/profile_"+n+"_"+side+"_before.png"); save(y,out+"/profile_"+n+"_"+side+"_after.png");
            auto ov=rt->overlay(sc,true,true); int ic=0; if(ov) for(auto& q:ov->sprites) ic+=!!q.tex; auto L=rt->composeLayer(b?p->top:p->bottom); printf("%s %s 3D=%d: glyphs %d icons %d textured sprites %d stars %d, picture changed %d\n",qPrintable(n),side,sc.has3D,ov?ov->glyphs:0,ov?ov->icons:0,ic,L.any,differs(x,y));
            if(sc.has3D){ struct Rg{const char*k;double r[4];}; auto z=shot(a,p,plain,nullptr,b,4/3.f,768); auto y43=shot(a,p,prof,rt.get(),b,4/3.f,768), b43=shot(a,p,base,nullptr,b,4/3.f,768); Rg rg[]={{"ground",{.02,.68,.42,.97}},{"middle",{.3,.42,.98,.6}},{"whole",{0,0,1,1}}}; for(auto& g:rg){ double o=luma(z,g.r[0],g.r[1],g.r[2],g.r[3]), d=luma(b43,g.r[0],g.r[1],g.r[2],g.r[3]), q=luma(y43,g.r[0],g.r[1],g.r[2],g.r[3]); printf("  %s %s luma: unlit %.1f, defaults %.1f (%+.1f%%), profile %.1f (%+.1f%%)\n",qPrintable(n),g.k,o,d,(d/o-1)*100,q,(q/o-1)*100); }
                CameraParams far; far.yaw=80; far.pitch=80; far.zoom=.1f; CameraParams lim; lim.yaw=rt->camYawMax; lim.pitch=rt->camPitchMax; lim.zoom=rt->camZoomMin; shot(a,p,plain,rt.get(),b,16/9.f,360,lim); /* textures and models ready */ auto fa=shot(a,p,plain,rt.get(),b,16/9.f,360,far), li=shot(a,p,plain,rt.get(),b,16/9.f,360,lim); int mx=0; size_t nd=0; for(size_t q=0;q<fa.d.size()&&q<li.d.size();q++){ int e=std::abs(fa.d[q]-li.d[q]); mx=std::max(mx,e); nd+=e>0; } bool ok=mx<=2&&fa.d.size()==li.d.size()&&differs(shot(a,p,plain,nullptr,b,16/9.f,360,far),shot(a,p,plain,rt.get(),b,16/9.f,360,far)); printf("  camera limits: %s (max diff %d in %zu values)\n",ok?"PASS":"FAIL",mx,nd); fails+=!ok; } } }
    // rear bitmap on a scene without polygons
    { auto p=std::make_shared<FramePacket>(); auto sc=std::make_shared<CapScene>(); sc->sceneId=5; sc->dispCnt=1|8|(1<<14); sc->clearAttr1=31u<<16; sc->clearAttr2=0x7FFF|(16u<<16)|(8u<<24); sc->rearColor.resize(65536); sc->rearDepth.assign(65536,0x7FFF); for(int i=0;i<65536;i++) sc->rearColor[i]=0xFF000000u|(i&255)|((i>>8)<<8); p->scene=sc; p->bottom.has3D=true; p->bottom.above.fill(0xFF000000u);
        Settings st=plain; auto r=shot(p,p,st,nullptr,true,4/3.f,768,CameraParams(),2); double e=0; for(int y=1;y<191;y+=10)for(int x=1;x<239;x+=10){ const uint8_t* q=&r.d[(size_t)((y*4+2)*r.w+x*4+2)*4]; e=std::max({e,std::fabs(q[0]-double(x+16)),std::fabs(q[1]-double(y+8))}); } printf("rear bitmap with offset: max error %.1f %s\n",e,e<=2?"PASS":"FAIL"); fails+=e>2; }
    }
    c.doneCurrent(); printf("%s (%d failures)\n",fails?"FAIL":"PASS",fails); return fails!=0; }
