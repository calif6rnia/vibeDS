// LINK: shared profile
// The automatic lettering on pictures made here: finds writing in an unknown font, on plain and patterned ground, with soft edges and letter by letter, and leaves artwork alone.
#include "profile/HiresText.h"
#include "profile/ProfileRuntime.h"
#include "shared/FramePacket.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
using namespace duo;
static int bad=0; static void ok(bool b,const char* w){ printf("%s %s\n",b?"PASS":"FAIL",w); bad+=!b; }
static const char* F[]={"01110100011000111111100011000110001","11110100011000111110100011000111110","01111100001000010000100001000001111","11111100001000011110100001000011111","10001100011000111111100011000110001","10000100001000010000100001000011111","01110100011000110001100011000101110","11110100011000111110101001001010001","11111001000010000100001000010000100"}; // A B C E H L O R T
using Img=std::vector<uint32_t>;
static void letter(Img& m,int c,int x,int y,uint32_t col){ for(int j=0;j<7;j++)for(int i=0;i<5;i++) if(F[c][j*5+i]=='1') m[(size_t)(y+j)*256+x+i]=col; }
static void word(Img& m,const char* s,int x,int y,uint32_t col){ const char* k="ABCEHLORT"; for(;*s;s++,x+=6) for(int c=0;c<9;c++) if(k[c]==*s) letter(m,c,x,y,col); }
static CapScreen scr(const Img& m){ CapScreen s; s.has3D=false; std::copy(m.begin(),m.end(),s.final.begin()); return s; }
int main(){
    const uint32_t navy=0xFF402010,white=0xFFFFFFFF; HiresText T; T.finish(); std::vector<LetterLine> seen;
    Img a(256*192,navy); word(a,"THE CAROL",20,30,white); word(a,"BOAT",20,44,white); auto o=T.process(scr(a),true,false,&seen); ok(o->changed&&o->glyphs==12,"two lines in an unknown font: 12 letters");
    { bool clean=true; for(uint32_t p:o->above) clean&=p==navy; ok(clean,"their pixels are gone from the picture below"); } ok(seen.size()==2,"two lines remembered");
    ok(!T.process(scr(a),true,false,nullptr)->changed,"switched off: nothing is touched");
    { Img b(256*192,navy); letter(b,0,20,30,white); std::vector<LetterLine> none; ok(T.process(scr(b),true,false,&none)->glyphs==0,"a single shape alone is not writing"); ok(T.process(scr(b),true,false,&seen)->glyphs==1,"but it is where a text stood before (typed text)"); }
    { Img b(256*192); for(int i=0;i<256*192;i++) b[i]=0xFF000000u|(uint32_t)(40+(i%256)/8)<<16|(uint32_t)(20+(i/256)/8)<<8|30; word(b,"HELLO",60,100,white); std::vector<LetterLine> k; auto r=T.process(scr(b),true,false,&k); ok(r->glyphs==5,"on a colour gradient"); }
    { Img b(256*192,navy); auto mix=[&](float t){ uint32_t r=0xFF000000u; for(int s=0;s<24;s+=8) r|=(uint32_t)((navy>>s&255)*(1-t)+(white>>s&255)*t)<<s; return r; }; word(b,"THE",40,60,white); word(b,"LOCAL",64,60,white); Img c=b; for(int y=1;y<191;y++)for(int x=1;x<255;x++) if(b[y*256+x]==navy&&(b[y*256+x+1]==white&&b[(y+1)*256+x]==white)) c[y*256+x]=mix(.4f); for(int y=60;y<67;y++) for(int x=40;x<94;x++) if(b[y*256+x]==white&&b[(y-1)*256+x]!=white) c[y*256+x]=mix(.8f); std::vector<LetterLine> k; auto r=T.process(scr(c),true,false,&k); ok(r->glyphs==8,"letters with soft edges"); }
    { const uint32_t black=0xFF000000; Img b(256*192,white); word(b,"HELLO",60,100,black); std::vector<LetterLine> k; ok(T.process(scr(b),true,false,&k)->glyphs==5,"black on white"); }
    { Img b(256*192,0xFFB08040); word(b,"HELLO",61,101,0xFF000000); word(b,"HELLO",60,100,white); std::vector<LetterLine> k; auto r=T.process(scr(b),true,false,&k); bool clean=true; for(uint32_t p:r->above) clean&=p==0xFFB08040; ok(r->glyphs==5&&clean&&r->sprites.size()==15,"white with a black shadow: both redrawn"); }
    { Img b(256*192,navy); word(b,"HELLO",20,60,white); word(b,"BOAT",120,60,white); std::vector<LetterLine> k; T.process(scr(b),true,false,&k); ok(k.size()==2,"two texts side by side are both remembered"); Img c(256*192,navy); letter(c,0,20,60,white); word(c,"BOAT",120,60,white); ok(T.process(scr(c),true,false,&k)->glyphs==5,"the left one shrinks to a letter"); std::vector<LetterLine> other; T.process(scr(b),true,false,&other); ok(other.size()==2,"a second reader of the same picture remembers them too"); }
    { CapScreen q; q.has3D=true; q.above.fill(0xFF000000u); q.final.fill(0xFF000000u); Img b(256*192,0xFF000000u); word(b,"HELLO",60,100,0x00FFFFFF); std::copy(b.begin(),b.end(),q.above.begin()); std::vector<LetterLine> k; ok(T.process(q,true,false,&k)->glyphs==5,"above the 3D picture"); for(auto& p:q.above) if(p==0x00FFFFFF) p=0x807F7F7F; k.clear(); ok(T.process(q,true,false,&k)->glyphs==0,"half transparent letters keep the blend of the game"); }
    { srand(7); int hits=0; for(int n=0;n<20;n++){ Img b(256*192); for(auto& p:b) p=0xFF000000u|(uint32_t)(rand()%24*8)<<16|(uint32_t)(rand()%24*8)<<8|(uint32_t)(rand()%24*8); std::vector<LetterLine> k; hits+=T.process(scr(b),true,false,&k)->glyphs; } ok(!hits,"noise is not writing"); }
    { Img b(256*192,navy); for(int y=0;y<192;y+=8)for(int x=0;x<256;x+=8) for(int j=0;j<4;j++)for(int i=0;i<4;i++) b[(size_t)(y+j)*256+x+i]=white; for(int x=0;x<256;x++) b[100*256+x]=white; std::vector<LetterLine> k; ok(T.process(scr(b),true,false,&k)->glyphs==0,"tiles and lines are not writing"); }
    printf(bad?"%d FAILED\n":"all passed\n",bad); return bad!=0; }
