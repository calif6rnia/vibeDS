// LINK: core shared profile
// Headless play tool: tool_play ROM SAV STATE_IN|- STATE_OUT|- OUTPREFIX "cmd;cmd;..."
// cmds: w N (wait frames) | k KEYS N (hold keys A,B,X,Y,L,R,U,D,<,>,S(tart),E(select) for N frames, then 4 idle) | t X Y [N] (touch) | s NAME (shot) | m N (mash A every 12 frames for N frames) | v NAME (save state)
#include "core/EmuSession.h"
#include "core/PacketIO.h"
#include <QImage>
#include <QFile>
#include <QStringList>
#include <QElapsedTimer>
#include <cstdio>
using namespace duo;
int main(int c,char** v){ if(c<7) return 1; EmuSession e; e.setPersistSaves(true); e.setRtc(2026,10,24,19,30,0); std::string err; if(!e.load(v[1],v[2],[](float,const char*){},&err)){ printf("load: %s\n",err.c_str()); return 2; }
    auto rd=[](const char* p){ QFile f(p); f.open(QIODevice::ReadOnly); return f.readAll(); }; if(QString(v[3])!="-"){ auto b=rd(v[3]); if(!e.loadState((const uint8_t*)b.data(),b.size(),&err)){ printf("state: %s\n",err.c_str()); return 3; } }
    PacketPtr p; int n=0; QElapsedTimer t; t.start(); auto run=[&](InputFrame f,int k){ while(k-->0){ p=e.runFrame(f,k<2); ++n; } }; const QString pre=v[5]; const char* K="ABES><UDRLXY";
    auto save=[&](const QString& path){ std::vector<uint8_t> o; e.saveState(o); QFile f(path); f.open(QIODevice::WriteOnly); f.write((char*)o.data(),o.size()); };
    for(QString s:QString(v[6]).split(';',Qt::SkipEmptyParts)){ auto a=s.trimmed().split(' ',Qt::SkipEmptyParts); if(a.isEmpty()) continue; InputFrame f;
        if(a[0]=="w") run(f,a[1].toInt()); else if(a[0]=="k"){ for(QChar q:a[1]) for(int i=0;i<12;i++) if(K[i]==q.toLatin1()) f.keys&=~(1u<<i); run(f,a.value(2,"6").toInt()); run({},4); }
        else if(a[0]=="t"){ f.touching=true; f.x=a[1].toInt(); f.y=a[2].toInt(); run(f,a.value(3,"6").toInt()); run({},6); }
        else if(a[0]=="m"){ for(int i=0;i<a[1].toInt()/12;i++){ InputFrame g; g.keys&=~1u; run(g,4); run({},8);} }
        else if(a[0]=="s"){ QImage im(256,384,QImage::Format_RGBA8888); memcpy(im.bits(),p->top.final.data(),256*192*4); memcpy(im.bits()+256*192*4,p->bottom.final.data(),256*192*4); im.save(pre+a[1]+".png"); }
        else if(a[0]=="p"&&p){ savePacket(*p,(pre+a[1]+".pkt").toStdString()); }
        else if(a[0]=="v") save(pre+a[1]+".mln"); }
    if(QString(v[4])!="-") save(v[4]); e.flushSave(); printf("%d frames %.2f ms/frame polys %zu 3D top %d bottom %d\n",n,t.elapsed()/double(std::max(1,n)),p&&p->scene?p->scene->polygons.size():0,p&&p->top.has3D,p&&p->bottom.has3D); }
