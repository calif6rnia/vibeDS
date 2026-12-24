// Rules of the "Flex font" for every glyph of the ROM's fonts. No window, no OpenGL, no Qt.
// Build: g++ -O2 -std=c++20 duolume/tests/test_font.cpp duolume/src/profile/Nitro.cpp -o test_font.exe      Usage: test_font <rom>
#include "../src/profile/FlexGlyph.h"
#include "../src/profile/Nitro.h"
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
static int fails=0;
#define CHECK(c,...) do{ bool ok_=(c); if(!ok_)fails++; printf("%s  ",ok_?"PASS":"FAIL"); printf(__VA_ARGS__); printf("\n"); }while(0)
struct G{ std::string font; int code,w,h,px; uint16_t r[16]; };
// pieces of ink (v=1) or enclosed counters (v=0) of a picture; diag: corners connect
static int pieces(const std::vector<uint8_t>& m,int W,int H,int v,bool diag,int least)
{
    std::vector<uint8_t> seen(m.size(),0); int n=0; std::vector<int> q; for(int i=0;i<W*H;i++) if(!seen[i]&&m[i]==v){ bool rim=false; q.assign(1,i); seen[i]=1; for(size_t k=0;k<q.size();k++){ const int x=q[k]%W,y=q[k]/W; if(!x||!y||x==W-1||y==H-1) rim=true; for(int b=-1;b<=1;b++)for(int a=-1;a<=1;a++){ if((a&&b&&!diag)||x+a<0||y+b<0||x+a>=W||y+b>=H) continue; const int j=(y+b)*W+x+a; if(!seen[j]&&m[j]==v){ seen[j]=1; q.push_back(j); } } } if((int)q.size()>=least&&(v||!rim)) n++; } return n;
}
int main(int argc,char** argv)
{
    duo::nitro::Rom rom; std::string err; if(argc<2||!rom.open(argv[1],&err)){ printf("cannot open the ROM: %s\n",err.c_str()); return 2; } std::vector<G> all;
    for(std::string n:{"fontA","fontASub","fontB","fontC","fontD"}){ auto I=rom.read("font/"+n+"_img.bin"),A=rom.read("font/"+n+"_attr.bin"),H=rom.read("font/"+n+"_head.bin"); if(I.empty()||H.size()<8) continue; const int N=H[0]|H[1]<<8,W=H[4]|H[5]<<8,Hh=H[6]|H[7]<<8;
        for(int g=0;g<N;g++){ uint16_t c[16]={0}; int x0=16,x1=-1,y0=16,y1=-1,px=0; for(int y=0;y<Hh;y++)for(int x=0;x<W;x++) if(I[(size_t)g*(W/8)*Hh+y*(W/8)+x/8]>>(7-x%8)&1){ c[y]|=1<<x; px++; x0=std::min(x0,x);x1=std::max(x1,x);y0=std::min(y0,y);y1=std::max(y1,y); } if(x1<0) continue; G q{n,(size_t)g*4+4<=A.size()?A[g*4]|A[g*4+1]<<8:0,x1-x0+1,y1-y0+1,px,{0}}; for(int y=0;y<q.h;y++) q.r[y]=c[y0+y]>>x0; all.push_back(q); } }
    CHECK(all.size()>400,"%zu glyphs read",all.size());
    const int S=8; int ws=0,wbad=0,bare=0; std::string bares; int broken=0,wrong=0,known=0; std::string shapes,wrongs; int heavy=0,ascii=0,asciiHeavy=0,runs=0,crooked=0,outside=0,scale=0; float worst=0; std::string list;
    for(auto& g:all){ auto on=[&](int x,int y){return x>=0&&y>=0&&x<g.w&&y<g.h&&(g.r[y]>>x&1);}; auto a=duo::flexDraw(g.r,g.w,g.h,S,1); const int W=(g.w+2)*S,H=(g.h+2)*S; double ink=0; for(float v:a) ink+=v; const float d=(float)(ink/(S*S)/g.px-1); const bool letter=g.code>32&&g.code<127&&(g.font=="fontA"||g.font=="fontB"); ascii+=letter;
        if(std::fabs(d)>.13f){ heavy++; asciiHeavy+=letter; worst=std::max(worst,std::fabs(d)); list+=" "+g.font+":"+std::to_string(g.code); }
        bool out=false; for(int y=0;y<H;y++)for(int x=0;x<W;x++) if(a[(size_t)y*W+x]>.1f&&(x<S*3/4||y<S*3/4||x>=W-S*3/4||y>=H-S*3/4)) out=true; outside+=out; // stays on its place: at most a quarter pixel over the ink box
        { // as many strokes and counters as the pixels have. Pixels that touch at a corner may count as joined or as apart, so there is a range; a counter that vanished or a sliver that appeared is outside of it
            const int pw=g.w+2,ph=g.h+2; std::vector<uint8_t> p((size_t)pw*ph,0),m(a.size()); for(int y=0;y<g.h;y++)for(int x=0;x<g.w;x++) p[(size_t)(y+1)*pw+x+1]=on(x,y); for(size_t i=0;i<a.size();i++) m[i]=a[i]>.5f; const int i0=pieces(p,pw,ph,1,true,1),i1=pieces(p,pw,ph,1,false,1),h0=pieces(p,pw,ph,0,true,1),h1=pieces(p,pw,ph,0,false,1),i=pieces(m,W,H,1,false,1),o=pieces(m,W,H,0,true,1);
            if(i<i0||i>i1||o<h0||o>h1){ broken++; shapes+=" "+g.font+":"+std::to_string(g.code)+"("+std::to_string(i)+" pieces of "+std::to_string(i0)+".."+std::to_string(i1)+", "+std::to_string(o)+" holes of "+std::to_string(h0)+".."+std::to_string(h1)+")"; }
            // what the letter itself must have, whatever the pixels touch: separate parts and counters
            int wantI=-1,wantO=-1; const bool badge=g.font=="fontC"&&g.code>=97&&g.code<=103; if(letter){ const std::string two="%,2;B,2;8,2;&,2",one="ADOPQRabdegopq0469@"; wantO=0; if(one.find((char)g.code)!=std::string::npos) wantO=1; if(two.find(std::string(1,(char)g.code)+",2")!=std::string::npos) wantO=2; if(g.code=='#') wantO=1; if(g.code=='$') wantO=2; wantI=strchr("ij!?:;=\"~",g.code)&&!(g.code=='~'&&g.font=="fontA")?2:g.code=='%'?3:1; }
            else if(g.font=="fontA"||g.font=="fontB"){ switch(g.code){ case 132: case 147: case 148: wantI=2;wantO=0;break; case 174: wantI=2;wantO=2;break; case 169: wantI=2;wantO=1;break; case 170: wantI=2;wantO=1;break; case 188: case 189: case 190: wantI=3;wantO=1;break; case 137: wantO=3;break; case 240: wantI=1;wantO=1;break; default: break; } if(g.code>=192&&g.code<=255&&strchr("\300\301\302\303\322\323\324\325\340\341\342\343\350\351\352\362\363\364\365",g.code)) wantO=1; }
            else if(badge){ const int L[7][2]={{3,1},{3,1},{3,2},{3,0},{4,0},{3,1},{3,0}}; wantI=1+L[g.code-97][1]; wantO=L[g.code-97][0]; }
            if(wantI>=0||wantO>=0){ known++; if((wantI>=0&&i!=wantI)||(wantO>=0&&o!=wantO)){ wrong++; wrongs+=" "+g.font+":"+std::to_string(g.code)+"("+std::to_string(i)+"/"+std::to_string(wantI)+" parts, "+std::to_string(o)+"/"+std::to_string(wantO)+" counters)"; } } }
        if(letter||(g.font=="fontA"&&g.code>=192)) for(int y=0;y<g.h;y++)for(int x=0;x<g.w;x++) if(on(x,y)){ int nb=0; for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++) nb+=(i||j)&&on(x+i,y+j); if(nb!=1||(y<2&&strchr("\303\321\325\343\361\365",g.code))) continue; /* the tilde over a letter is an even wave, not its four pixels */ double c=0; for(int j=0;j<S;j++)for(int i=0;i<S;i++) c+=a[(size_t)((y+1)*S+j)*W+(x+1)*S+i]; if(c/(S*S)<.4){ bare++; bares+=" "+g.font+":"+std::to_string(g.code)+"@"+std::to_string(x)+","+std::to_string(y); } } // stroke ends reach as far as their last pixel
        if(letter&&(g.code=='W'||g.code=='w')){ // like in the trailer: straight strokes that lean inwards, narrow feet, a pointed middle, no filled wedges
            ws++; auto run=[&](float y,int x0,int x1,float& a0,float& a1){ const int Y=(int)((y+1)*S); a0=99;a1=-1; for(int x=x0;x<x1;x++) if(a[(size_t)Y*W+x]>.5f){ a0=std::min(a0,x/(float)S-1); a1=std::max(a1,(x+1)/(float)S-1); } }; float t0,t1,m0,m1,f0,f1,p0,p1; const int M=W/2; run(.5f,0,M,t0,t1); run(g.h*.5f,0,M-S,m0,m1); run(g.h-.5f,0,M,f0,f1); int peak=0; while(peak<g.h&&!(g.r[peak]>>2&1)) peak++; run(peak+.5f,M-S,M+S,p0,p1);
            const bool ok=f0-t0>.2f&&f0-t0<.6f&&std::fabs(m0-(t0+f0)/2)<.15f&&t1-t0>.8f&&t1-t0<1.05f&&f1-f0<.95f&&p1-p0<1.3f; if(!ok){ wbad++; printf("      %s %c: top %.2f..%.2f middle %.2f foot %.2f..%.2f peak %.2f\n",g.font.c_str(),g.code,t0,t1,m0,f0,f1,p1-p0); } }
        for(int s:{3,4,6}){ auto b=duo::flexDraw(g.r,g.w,g.h,s,1); double k=0; for(float v:b) k+=v; if(std::fabs(k/(s*s)/g.px-1-d)>.03) scale++; }
        // free standing stems and bars of five pixels and more: exactly one source pixel wide, edges on the grid
        for(int ax=0;ax<2;ax++) for(int c=0;c<(ax?g.w:g.h);c++) for(int k=0,n=ax?g.h:g.w;k<n;k++){ auto at=[&](int cr,int q){return ax?on(cr,q):on(q,cr);}; if(!at(c,k)) continue; int j=k; while(at(c,j+1)) j++; int lo=k,hi=j; k=j; if(hi-lo<4) continue;
            for(int q=lo+2;q<=hi-2;q++){ bool alone=true; for(int e=-2;e<=2;e++) if(at(c-1,q+e)||at(c+1,q+e)) alone=false; if(!alone||!letter||g.code=='W'||g.code=='w') continue; /* the W stands on leaning strokes, see below */ runs++; bool ok=true; for(int s=0;s<S;s++) for(int t=-S;t<2*S;t++){ int u=(c+1)*S+t,v=(q+1)*S+s; if(u<0||u>=(ax?W:H)) continue; float m=ax?a[(size_t)v*W+u]:a[(size_t)u*W+v]; bool in=t>=0&&t<S; if(t>=-S/2&&t<S+S/2&&(in?m<.98f:m>.02f)) ok=false; } if(!ok){ crooked++; printf("      not straight: %s %c %s %d\n",g.font.c_str(),g.code,ax?"stem":"bar",c); } } } }
    CHECK(heavy<=3&&asciiHeavy==0,"weight within 13%% of the pixels: %d of %zu differ more (%s ), worst %.0f%%, letters and digits %d of %d",heavy,all.size(),list.c_str(),worst*100,asciiHeavy,ascii);
    CHECK(!broken,"strokes and counters as in the pixels: %d of %zu differ%s",broken,all.size(),shapes.c_str());
    CHECK(known>200&&!wrong,"letters, signs and day badges have the parts and counters of their letter: %d of %d differ%s",wrong,known,wrongs.c_str());
    CHECK(!bare,"every stroke reaches its last pixel: %d do not%s",bare,bares.c_str());
    CHECK(runs>100&&!crooked,"stems and bars straight and one pixel wide: %d places, %d not",runs,crooked); CHECK(ws==4&&!wbad,"W and w lean to narrow feet: %d of %d do not",wbad,ws); CHECK(!outside,"%d glyphs leave their place",outside); CHECK(!scale,"same weight at 3x, 4x, 6x and 8x: %d differ",scale);
    auto z=duo::flexDraw(all[0].r,all[0].w,all[0].h,S,1),z2=duo::flexDraw(all[0].r,all[0].w,all[0].h,S,1); CHECK(z==z2,"the same glyph always gives the same picture"); printf(fails?"FAILED\n":"OK\n"); return fails?1:0;
}
