// GLSL sources for SceneRenderer. OWNER: render.
#pragma once
namespace duo::rsh {
static const char* kHead = "#version 430 core\n";
static const char* kSceneVS = R"(
layout(location=0) in vec3 aPos; layout(location=1) in vec3 aPrev; layout(location=2) in vec3 aN; layout(location=3) in vec2 aUV; layout(location=4) in vec4 aCol;
uniform mat4 uView, uProj, uPrevVP, uOrigVP; uniform float uZBias,uNear; uniform int uWBuf; uniform uint uAttr; flat out float vNear;
out vec4 vCol; out vec2 vUV; out vec3 vN; noperspective out float vDummy; out vec4 vClip; out vec4 vPrev; out vec4 vOrig; out vec3 vEye;
void main(){
  vec4 e=uView*vec4(aPos,1); vec4 c=uProj*e; vClip=c; vPrev=uPrevVP*vec4(aPrev,1); vOrig=uOrigVP*vec4(aPos,1);
  vN=mat3(uView)*aN; vEye=e.xyz; vUV=aUV; vCol=aCol; vDummy=0;
  gl_ClipDistance[0]=uNear>0.0?min(c.z+c.w,-e.z-uNear):c.z+c.w;           // near plane by hand: depth clamp stays on for the far plane
  vNear=-e.z;
  c.z-=uZBias*c.w;
  if(uNear<=0.0&&(uAttr&8u)==0u) c.z+=float(gl_VertexID&255)*2.5e-8*c.w; // polygons in one plane: the one drawn first wins everywhere, as on the DS, instead of pixel by pixel (always less than uZBias of a decal)
  gl_Position=c;
})";
static const char* kSceneFS = R"(
in vec4 vCol; in vec2 vUV; in vec3 vN; noperspective in float vDummy; in vec4 vClip; in vec4 vPrev; in vec4 vOrig; in vec3 vEye;
layout(location=0) out vec4 oCol; layout(location=1) out vec4 oN; layout(location=2) out vec2 oMot; layout(location=3) out uint oAttr; layout(location=4) out float oDs; layout(location=5) out vec4 oAux;
layout(binding=0) uniform sampler2D uTex;
uniform int uPass;      // 0 opaque, 1 opaque texels of a translucent draw, 2 translucent, 3 shadow mask, 4 wireframe
uniform int uMode, uHasTex, uCut, uA2C, uHighlight, uWBuf; uniform float uAlphaRef, uWhite, uFlat; uniform uint uAttr; uniform vec2 uIdFog; uniform vec3 uToon[32]; uniform int uStatic; uniform float uNear,uBlob; uniform vec2 uTexDs; uniform int uLid; uniform vec3 uLidS,uLidL; flat in float vNear;
//FLATTEN//
vec4 shade(){
  vec4 v=vCol; v.rgb=clamp(v.rgb,0,1); float toonIdx=v.r;
  if(uFlat>0.5) v.rgb=duoFlattenVertexColour(v.rgb,uWhite,uFlat);
  vec3 toon=uToon[int(clamp(toonIdx,0,1)*31.0+0.01)];
  if(uMode==2) v.rgb = uHighlight==0 ? toon : v.rrr;
  vec4 c=v;
  if(uHasTex==1){ vec4 t=texture(uTex,vUV);
    if(uLid==1){ vec3 d=uLidL-uLidS; float k=clamp(dot(t.rgb-uLidS,d)/dot(d,d),0.0,1.0); t.rgb*=mix(vec3(1),uLidS/uLidL,k*(1.0-smoothstep(0.05,0.20,distance(t.rgb,uLidS+d*k)))); } // closed eyelids are painted paler than the skin around them; under a real light they would glow
    if((uMode&1)==1) c=vec4(mix(v.rgb,t.rgb,t.a),v.a); else c=v*t; }
  if(uMode==2 && uHighlight==1) c.rgb=min(c.rgb+toon,1.0);
  return c;
}
void main(){
  oN=vec4(0); oMot=vec2(0); oAttr=uAttr; oDs=1; oAux=vec4(uIdFog,0,1);
  if(uNear>0.0&&vNear<uNear*1.3) discard;           // whole leaves go before they stretch in front of a moved camera
  if(uPass==3){ oCol=vec4(0); return; }
  if(uPass==4){ oCol=vec4(vec3(0.05,0.09,0.16)*0.6,0.6); return; }
  vec4 c=shade();
  float fade=1.0; // a cut-out seen edge-on fades as a whole instead of breaking into splinters: by its angle, and when more than 4 to 10 of its texels fall on one pixel in one direction only
  if(uCut==1&&uNear<=0.0){ vec3 f=cross(dFdx(vEye),dFdy(vEye)); fade=smoothstep(0.025,0.07,abs(dot(normalize(f),normalize(vEye)))); vec2 x=dFdx(vUV)*uTexDs,y=dFdy(vUV)*uTexDs; float A=dot(x,x)+dot(y,y),D=abs(x.x*y.y-x.y*y.x),q=sqrt(max(A*A-4.0*D*D,0.0)),mj=sqrt((A+q)*0.5),mn=sqrt(max((A-q)*0.5,0.0)); fade*=1.0-smoothstep(4.0,10.0,mj)*smoothstep(3.0,6.0,mj/max(mn,1e-4)); }
  if(uPass==0){
    if(uCut==1){ float w=length(vec2(dFdx(c.a),dFdy(c.a)))*1.5; float a=clamp((c.a-0.5)/max(w,1e-3)+0.5,0,1)*fade; /* outline 1.5 pixels wide in every direction */ if(uA2C==1){ if(a<=0.02) discard; c.a=a; } else if(uA2C==2){ if(a<0.5) discard; c.a=1; } else { if(c.a<0.5||fade<0.5) discard; c.a=1; } }
    else c.a=1;
  } else if(uPass==1){ if(c.a<30.5/31.0) discard; c.a=1; }
  else { if(c.a<0.5/31.0 || c.a*31.0<=uAlphaRef) discard; if(uCut==2 && c.a>=30.5/31.0) discard; }
  if(uPass==2) c.a*=uBlob; // the round shadow the game draws under figures, lighter where they cast a real one
  oCol = uPass==0&&uA2C==1&&uCut==1 ? c : vec4(c.rgb*c.a,c.a);
  vec3 n=normalize(vN); if(!(dot(n,n)>0.5)) n=normalize(cross(dFdx(vEye),dFdy(vEye)));
  if(dot(n,vEye)>0) n=-n;
  oN=vec4(n,1);
  if(uStatic==0 && vPrev.w>1e-5) { vec2 a=vClip.xy/vClip.w, b=vPrev.xy/vPrev.w; oMot=(a-b)*0.5; }
  oDs = uWBuf==1 ? vOrig.w/4096.0 : clamp(vOrig.z/max(vOrig.w,1e-6)*0.5+0.5,0,1);
})";
// Rear bitmap (256x256, wraps with its scroll offset); mirrored beyond the 4:3 centre
static const char* kRearFS = R"(
in vec2 vP; layout(location=0) out vec4 oCol; layout(location=1) out vec4 oN; layout(location=2) out vec2 oMot; layout(location=3) out uint oAttr; layout(location=4) out float oDs; layout(location=5) out vec4 oAux;
layout(binding=0) uniform sampler2D tC; layout(binding=1) uniform usampler2D tZ; uniform float uWide, uId; uniform vec2 uOff; uniform int uW;
void main(){ float x=(vP.x-0.5)*uWide*256.0+128.0; x=x<0.0?-x:x>256.0?512.0-x:x; vec2 q=vec2(clamp(x,0.0,255.99),(1.0-vP.y)*192.0)+uOff;
  vec4 c=texture(tC,q/256.0); uint d=texelFetch(tZ,ivec2(floor(q))&255,0).r; float z=(float(d&0x7FFFu)*512.0+511.0)/16777216.0;
  oCol=vec4(c.rgb*c.a,c.a); oN=vec4(0); oMot=vec2(0); oAttr=4u; oDs=z; oAux=vec4(uId,(d>>15)!=0u?1.0:0.0,0,1); gl_FragDepth=(uW==1||(d&0x7FFFu)==0x7FFFu)?1.0:z; })";
static const char* kFullVS = R"(
out vec2 vP; void main(){ vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2); vP=p; gl_Position=vec4(p*2-1,0,1); })";
// Resolve: per-sample fog, un-premultiply, edge marking, sample 0 for geometry data
static const char* kResolveFS = R"(
in vec2 vP;
#if SAMPLES>1
#define S2 sampler2DMS
#define U2 usampler2DMS
#define F(t,p,s) texelFetch(t,p,s)
#else
#define S2 sampler2D
#define U2 usampler2D
#define F(t,p,s) texelFetch(t,p,0)
#endif
layout(binding=0) uniform S2 tCol; layout(binding=1) uniform S2 tN; layout(binding=2) uniform S2 tMot; layout(binding=3) uniform U2 tAttr; layout(binding=4) uniform S2 tDs; layout(binding=5) uniform S2 tAux; 
#if SPLIT
layout(binding=6) uniform sampler2D tZ; layout(binding=7) uniform S2 tZm;
#define FZ(p) texelFetch(tZ,p,0)
#define ZS(p,s) F(tZm,p,s).r
layout(location=0) out vec4 oCol;
#else
layout(binding=6) uniform S2 tZ;
#define FZ(p) F(tZ,p,0)
#define ZS(p,s) F(tZ,p,s).r
layout(location=0) out vec4 oCol; layout(location=1) out vec4 oN; layout(location=2) out vec2 oMot; layout(location=3) out uint oAttr;
#endif
// Outlines: a pixel can hold two surfaces, but light, normal and depth are known for one of them only (the first sample, or the geometry pass). So its
// samples are sorted: oNear.rgb = colour of that surface alone, oFar.rgb = colour of the rest, oFar.a = share of the rest, oFarZ = its distance (0 = sky). The effects light both and mix them.
layout(location=4) out vec4 oNear; layout(location=5) out vec4 oFar; layout(location=6) out float oFarZ; uniform vec4 uZK;
float zl(float d){ if(d>=1.0) return 0.0; float n=d*2.0-1.0; return max((uZK.y-n*uZK.w)/(uZK.x-n*uZK.z),1e-4); }
bool same(float a,float b){ return a<=0.0||b<=0.0?a<=0.0&&b<=0.0:abs(a-b)<0.008*min(a,b); }
uniform int uFog, uFogAlphaOnly, uFogOffset, uFogShift, uEdge, uEdgeR; uniform vec4 uFogCol; uniform float uDens[34]; uniform vec3 uEdgeCol[8]; uniform float uEdgeA;
float dens(float d){ int z=int(d*16777216.0); if(z<uFogOffset) return uDens[0]; uint u=(uint(z-uFogOffset)>>2)<<uint(uFogShift); int i=int(u>>17); if(i>=32) return uDens[32]; return mix(uDens[i],uDens[i+1],float(u&0x1FFFFu)/131072.0); }
// Crack between two tiles of one surface (up to about two pixels): whatever lies far behind must not shine through. Returns the depth limit of the surface.
float nearest(ivec2 p){ float m=1.0; for(int s=0;s<SAMPLES;s++) m=min(m,F(tDs,p,s).r); return m; }
float farthest(ivec2 p){ float m=0.0; for(int s=0;s<SAMPLES;s++) m=max(m,F(tDs,p,s).r); return m; }
bool farther(float x,float y){ return x>y&&(1.0-x<0.93*(1.0-y)||x>1.07*y); }
bool crack(ivec2 p,ivec2 sz,float far,out ivec2 d,out float lim){ const ivec2 D[4]=ivec2[4](ivec2(0,1),ivec2(1,0),ivec2(1,1),ivec2(1,-1)); d=ivec2(0); lim=1.0;
  if(any(lessThan(p,ivec2(1)))||any(greaterThanEqual(p,sz))) return false;
  if(!farther(far,F(tDs,p+D[0],0).r)&&!farther(far,F(tDs,p-D[0],0).r)&&!farther(far,F(tDs,p+D[1],0).r)&&!farther(far,F(tDs,p-D[1],0).r)) return false;
  for(int i=0;i<4;i++){ d=D[i]; float x=nearest(p+d),y=nearest(p-d); lim=max(x,y); if(farther(x,y)||farther(y,x)||!farther(far,lim)) continue;
    // Solid ground on both sides, else this is no crack but the outline of something, running along d: filling that would undo its smoothing.
    if(!farther(farthest(p+d),lim)&&!farther(farthest(p-d),lim)) return true;
    ivec2 a=clamp(p+2*d,ivec2(0),sz),b=clamp(p-2*d,ivec2(0),sz); if(!farther(farthest(a),lim)&&!farther(farthest(b),lim)&&!farther(nearest(a),nearest(b))&&!farther(nearest(b),nearest(a))) return true; }
  return false; }
void main(){
  ivec2 p=ivec2(gl_FragCoord.xy), 
#if SAMPLES>1
  sz=textureSize(tCol)-1;
#else
  sz=textureSize(tCol,0)-1;
#endif
  vec4 acc=vec4(0); float lim=1.0,most=0.0,least=1.0; ivec2 d; for(int s=0;s<SAMPLES;s++){ float x=F(tDs,p,s).r; most=max(most,x); least=min(least,x); } bool gap=crack(p,sz,most,d,lim); int kept=0;
  bool two=SAMPLES>1&&!gap&&(1.0-most<0.995*(1.0-least)||most>1.005*least); float zr=two?zl(FZ(p).r):0.0,zb=0.0,nb=0.0; vec4 A=vec4(0),B=vec4(0);
  for(int s=0;s<SAMPLES;s++){ vec4 c=F(tCol,p,s);
    if(uFog==1 && F(tAux,p,s).g>0.5){ float d=dens(F(tDs,p,s).r); vec3 st=c.a>0?c.rgb/c.a:vec3(0); if(uFogAlphaOnly==0) st=mix(st,uFogCol.rgb,d); float a=mix(c.a,uFogCol.a,d); c=vec4(st*a,a); }
    if(gap&&farther(F(tDs,p,s).r,lim)) continue;
    if(two){ float z=zl(ZS(p,s)); if(same(z,zr)) A+=c; else { B+=c; if(z>0.0){ zb+=z; nb++; } } }
    acc+=c; kept++; }
  if(kept==0) for(int k=-1;k<=1;k+=2) for(int s=0;s<SAMPLES;s++) if(!farther(F(tDs,p+d*k,s).r,lim)){ acc+=F(tCol,p+d*k,s); kept++; }
  acc/=float(max(kept,1));
  vec4 o=vec4(acc.a>0.0005?acc.rgb/acc.a:vec3(0),acc.a);
  oNear=o; oFar=vec4(0); oFarZ=0.0; if(B.a>0.0005){ oFar=vec4(B.rgb/B.a,B.a/(A.a+B.a)); if(nb>0.0) oFarZ=zb/nb; if(A.a>0.0005) oNear.rgb=A.rgb/A.a; }
  if(uEdge==1){ int id=int(F(tAux,p,0).r*63.0+0.5); float z=F(tDs,p,0).r; bool m=false; ivec2 D[4]=ivec2[4](ivec2(uEdgeR,0),ivec2(-uEdgeR,0),ivec2(0,uEdgeR),ivec2(0,-uEdgeR));
    if(FZ(p).r<1.0) for(int i=0;i<4;i++){ ivec2 q=clamp(p+D[i],ivec2(0),sz); int j=int(F(tAux,q,0).r*63.0+0.5); if(j!=id && z<F(tDs,q,0).r) m=true; }
    if(m){ o.rgb=mix(o.rgb,uEdgeCol[id>>3],uEdgeA); oNear.rgb=mix(oNear.rgb,uEdgeCol[id>>3],uEdgeA); } }
  oCol=o;
#if !SPLIT
  oN=F(tN,p,0); oMot=F(tMot,p,0).rg; oAttr=F(tAttr,p,0).r; gl_FragDepth=F(tZ,p,0).r;
#endif
})";
// Final composite of one physical screen at output resolution. Output row 0 = top.
// LAYERS 1: only filters the two 2D layers of a screen, into two pictures of the size of the output; they are kept as long as the layers do not change.
// LAYERS 2: puts the screen together from them. LAYERS 0: both in one go (filters that cost next to nothing).
static const char* kCompFS = R"(
in vec2 vP; out vec4 o;
layout(binding=0) uniform sampler2D tAbove; layout(binding=1) uniform sampler2D tBelow; layout(binding=2) uniform sampler2D tScene; layout(binding=3) uniform sampler2D tSide; layout(binding=4) uniform sampler2D tComp; layout(binding=5) uniform usampler2D tAttr; layout(binding=6) uniform sampler2D tEdge; uniform float uSoft; // tEdge: 1 beside an outline
uniform int uHas3D, uFilter, uHideUi, uHaveScene, uComp, uCompSky; uniform float uWide, uScale, uScroll; uniform vec4 uCompRect; uniform vec2 uOut; uniform float uTop; // uTop: share of the picture that shows the joined upper screen (tComp, 768x192)
// uWide = aspect/(4/3)
const ivec2 M=ivec2(255,191);
vec4 px(sampler2D t, ivec2 p){ return texelFetch(t,clamp(p,ivec2(0),M),0); }
float key(vec4 c){ return dot(c,vec4(0.299*1.6,0.587*1.6,0.114*1.6,-1.0))*48.0; }
vec4 df(vec4 a, vec4 b){ return abs(a-b); }
bvec4 eq(vec4 a, vec4 b){ return lessThan(abs(a-b),vec4(3.0)); }
vec4 b2f(bvec4 b){ return vec4(b); }
vec4 wd(vec4 a,vec4 b,vec4 c,vec4 d,vec4 e,vec4 f,vec4 g,vec4 h){ return df(a,b)+df(a,c)+df(d,e)+df(d,f)+4.0*df(g,h); }
vec4 xbr(sampler2D t, vec2 q){
  ivec2 b=ivec2(floor(q)); vec2 fp=q-vec2(b);
  vec4 A=px(t,b+ivec2(-1,-1)),B=px(t,b+ivec2(0,-1)),C=px(t,b+ivec2(1,-1)),D=px(t,b+ivec2(-1,0)),E=px(t,b),F=px(t,b+ivec2(1,0)),G=px(t,b+ivec2(-1,1)),H=px(t,b+ivec2(0,1)),I=px(t,b+ivec2(1,1));
  float ke=key(E); vec4 kb=vec4(key(B),key(D),key(H),key(F)), kc=vec4(key(C),key(A),key(G),key(I));
  if(all(eq(kb,vec4(ke))) && all(eq(kc,vec4(ke)))) return E;
  vec4 i4=vec4(key(px(t,b+ivec2(2,1))),key(px(t,b+ivec2(1,-2))),key(px(t,b+ivec2(-2,-1))),key(px(t,b+ivec2(-1,2))));
  vec4 i5=vec4(key(px(t,b+ivec2(1,2))),key(px(t,b+ivec2(2,-1))),key(px(t,b+ivec2(-1,-2))),key(px(t,b+ivec2(-2,1))));
  vec4 h5=vec4(key(px(t,b+ivec2(0,2))),key(px(t,b+ivec2(2,0))),key(px(t,b+ivec2(0,-2))),key(px(t,b+ivec2(-2,0))));
  vec4 bb=kb,cc=kc,dd=bb.yzwx,ee=vec4(ke),ff=bb.wxyz,gg=cc.zwxy,hh=bb.zwxy,ii=cc.wxyz,f4=h5.yzwx;
  const vec4 Ao=vec4(1,-1,-1,1),Bo=vec4(1,1,-1,-1),Co=vec4(1.5,0.5,-0.5,0.5),Ax=vec4(1,-1,-1,1),Bx=vec4(0.5,2,-0.5,-2),Cx=vec4(1,1,-0.5,0),Ay=vec4(1,-1,-1,1),By=vec4(2,0.5,-2,-0.5),Cy=vec4(2,0,-1,0.5),Ci=vec4(0.25);
  vec4 fx=Ao*fp.y+Bo*fp.x, fl=Ax*fp.y+Bx*fp.x, fu=Ay*fp.y+By*fp.x;
  float s=1.0/max(uScale,1.0); vec4 dl=vec4(s), dL=vec4(0.5*s,s,0.5*s,s), dU=dL.yxwz;
  vec4 lv0=b2f(notEqual(ee,ff))*b2f(notEqual(ee,hh));
  vec4 n1=max(max(max(b2f(not(eq(ff,bb)))*b2f(not(eq(ff,cc))), b2f(not(eq(hh,dd)))*b2f(not(eq(hh,gg)))), b2f(eq(ee,ii))*max(b2f(not(eq(ff,f4)))*b2f(not(eq(ff,i4))), b2f(not(eq(hh,h5)))*b2f(not(eq(hh,i5))))), max(b2f(eq(ee,gg)),b2f(eq(ee,cc))));
  vec4 lv1=lv0*n1, l2l=b2f(notEqual(ee,gg))*b2f(notEqual(dd,gg)), l2u=b2f(notEqual(ee,cc))*b2f(notEqual(bb,cc));
  vec4 f45i=clamp((fx+dl-Co-Ci)/(2.0*dl),0,1), f45=clamp((fx+dl-Co)/(2.0*dl),0,1), f30=clamp((fl+dL-Cx)/(2.0*dL),0,1), f60=clamp((fu+dU-Cy)/(2.0*dU),0,1);
  vec4 w1=wd(ee,cc,gg,ii,h5,f4,hh,ff), w2=wd(hh,dd,i5,ff,i4,bb,ee,ii);
  vec4 edri=b2f(lessThanEqual(w1,w2))*lv0, edr=b2f(lessThan(w1,w2))*lv1;
  vec4 el=b2f(lessThanEqual(2.0*df(ff,gg),df(hh,cc)))*l2l*edr, eu=b2f(greaterThanEqual(df(ff,gg),2.0*df(hh,cc)))*l2u*edr;
  vec4 mx=max(max(el*f30,eu*f60),max(edr*f45,edri*f45i));
  vec4 pxs=b2f(lessThanEqual(df(ee,ff),df(ee,hh)));
  vec4 r1=mix(E,mix(H,F,pxs.x),mx.x); r1=mix(r1,mix(B,D,pxs.z),mx.z);
  vec4 r2=mix(E,mix(F,B,pxs.y),mx.y); r2=mix(r2,mix(D,H,pxs.w),mx.w);
  return abs(key(r1)-ke)>=abs(key(r2)-ke)?r1:r2;
}
// Shapes of one colour with smooth outlines: every pixel of the surroundings votes for its colour, further along the local edge than across it. The two strongest colours meet
// in a line one output pixel wide. Curves stay curves here, where xbr() makes corners; strokes one or two pixels wide (small letters) keep their shape better with xbr().
vec4 fitted(sampler2D t, vec2 q){
  ivec2 b=ivec2(floor(q)); vec4 E0=px(t,b); bool flat_=true; for(int i=0;i<9&&flat_;i++) flat_=px(t,b+ivec2(i%3-1,i/3-1))==E0; if(flat_) return E0;
  ivec2 o=ivec2(floor(q-0.5))-2; vec4 C[36]; for(int i=0;i<36;i++) C[i]=px(t,o+ivec2(i%6,i/6)); vec2 f=vec2(o)+0.5-q; float E=0.0,F=0.0,G=0.0;
  for(int j=0;j<5;j++) for(int i=0;i<5;i++){ int k=j*6+i; vec4 u=C[k+7]-C[k], v=C[k+1]-C[k+6], gx=u+v, gy=u-v; vec2 d=f+vec2(i,j)+0.5; float w=exp(-dot(d,d)*0.35); E+=w*dot(gx,gx); G+=w*dot(gy,gy); F+=w*dot(gx,gy); }
  float A=sqrt((E-G)*(E-G)+4.0*F*F)/(E+G+4e-4), an=0.5*atan(2.0*F,E-G+1e-9); vec2 dir=vec2(-sin(an),cos(an)); float su=0.55+1.1*A*A, iu=0.5/(su*su);
  vec4 rep[8], sum[8]; float n[8]; int m=0; for(int k=0;k<36;k++){ vec2 d=f+vec2(k%6,k/6); float u=dot(d,dir), v=d.x*dir.y-d.y*dir.x, w=exp(-u*u*iu-v*v*2.0); int c=0; for(;c<m;c++) if(dot(abs(C[k]-rep[c]),vec4(1.0))<0.17) break; if(c==8) continue; if(c==m){ rep[c]=C[k]; sum[c]=vec4(0); n[c]=0.0; m++; } sum[c]+=C[k]*w; n[c]+=w; }
  int x=0,y=-1; for(int k=1;k<m;k++) if(n[k]>n[x]) x=k; for(int k=0;k<m;k++) if(k!=x&&(y<0||n[k]>n[y])) y=k; vec4 a=sum[x]/max(n[x],1e-9); if(y<0||n[y]<1e-6) return a;
  return mix(sum[y]/n[y],a,clamp(0.5+0.42*(n[x]-n[y])/(n[x]+n[y])*max(uScale,1.0),0.0,1.0));
}
vec4 layer(sampler2D t, vec2 q){          // q in DS pixels, top-left origin
#if LAYERS!=2
  if(uFilter==2) return fitted(t,q);
#endif
  vec2 g=q-0.5, b=floor(g), f=g-b;
  if(uFilter==0) f=clamp((f-0.5)*max(uScale,1.0)+0.5,0,1);   // nearest with one output pixel of coverage at texel borders
  return mix(mix(px(t,ivec2(b)),px(t,ivec2(b)+ivec2(1,0)),f.x),mix(px(t,ivec2(b)+ivec2(0,1)),px(t,ivec2(b)+ivec2(1,1)),f.x),f.y);
}
vec4 sharp(vec2 uv){                      // Catmull-Rom up to a little minified, 4 taps when minified more. straight alpha
  vec2 ts=vec2(textureSize(tScene,0)); float r=ts.y/uOut.y;
  if(r>1.34){ vec2 d=0.25/uOut; vec4 a=vec4(0); for(int i=0;i<4;i++){ vec4 c=textureLod(tScene,uv+d*vec2((i&1)*2-1,(i>>1)*2-1),0); a+=vec4(c.rgb*c.a,c.a);} a*=0.25; return vec4(a.a>0?a.rgb/a.a:vec3(0),a.a); }
  if(r>0.98&&r<1.02) return textureLod(tScene,uv,0);
  vec2 sp=uv*ts, t1=floor(sp-0.5)+0.5, f=sp-t1; vec2 w0=f*(-0.5+f*(1.0-0.5*f)), w1=1.0+f*f*(-2.5+1.5*f), w2=f*(0.5+f*(2.0-1.5*f)), w3=f*f*(-0.5+0.5*f), w12=w1+w2;
  vec2 p0=(t1-1.0)/ts, p3=(t1+2.0)/ts, p12=(t1+w2/w12)/ts;
  vec4 c=textureLod(tScene,vec2(p12.x,p0.y),0)*w12.x*w0.y+textureLod(tScene,vec2(p0.x,p12.y),0)*w0.x*w12.y+textureLod(tScene,p12,0)*w12.x*w12.y+textureLod(tScene,vec2(p3.x,p12.y),0)*w3.x*w12.y+textureLod(tScene,vec2(p12.x,p3.y),0)*w12.x*w3.y;
  c/=(w12.x*w0.y+w0.x*w12.y+w12.x*w12.y+w3.x*w12.y+w12.x*w3.y); return clamp(c,0,1);
}
// Outlines get a wider, tent-shaped filter: every crossing passes through at least two in-between tones, wherever it lies on the pixel grid. Everything
// else stays sharp. An enlarged picture has wide steps already, so it needs less.
vec4 scene(vec2 uv){
  vec4 s=sharp(uv); float m=uSoft>0.0?smoothstep(0.0,0.6,textureLod(tEdge,uv,0).r)*uSoft:0.0; if(m<=0.0) return s;
  float r=float(textureSize(tScene,0).y)/uOut.y; vec2 d=clamp((r-0.15)/0.7,0.4,1.0)/uOut; const float O[4]=float[4](-1.11,-0.37,0.37,1.11),W[4]=float[4](0.125,0.375,0.375,0.125);
  vec4 a=vec4(0); for(int j=0;j<4;j++) for(int i=0;i<4;i++){ vec4 c=textureLod(tScene,uv+d*vec2(O[i],O[j]),0); a+=vec4(c.rgb*c.a,c.a)*(W[i]*W[j]); } a.rgb=a.a>0.0005?a.rgb/a.a:s.rgb; return mix(s,a,m);
}
#if LAYERS==1
layout(location=1) out vec4 oB;
#elif LAYERS==2
#define layer(t,q) texelFetch(t,ivec2(gl_FragCoord.xy),0)
#endif
void main(){
  vec2 p=vec2(vP.x,(vP.y-uTop)/(1.0-uTop)); float cx=(p.x-0.5)*uWide+0.5; vec2 q=vec2(cx*256.0,p.y*192.0); bool side=cx<0.0||cx>1.0;
  float mxp=q.x<0.0?-q.x:(q.x>256.0?512.0-q.x:q.x); mxp=clamp(mxp,0.0,256.0);
#if LAYERS==1
  o=side?vec4(0):layer(tAbove,q); oB=uHas3D==0?vec4(0):layer(tBelow,vec2(mxp,q.y));
#else
  if(uHas3D==0){ o=vec4(side?vec3(0):layer(tAbove,q).rgb,1); return; }
  vec3 col=layer(tBelow,vec2(mxp,q.y)).rgb;
  vec2 suv=vec2(p.x+uScroll/(256.0*uWide),1.0-vP.y);
  if(p.y<0.0){                            // joined upper screen: its last line lies on the first line of this one, 3D objects reach into it
    vec2 g=vec2(q.x+256.0,q.y+192.0)-0.5, b=floor(g), f=clamp((g-b-0.5)*max(uScale,1.0)*0.5+0.5,0,1); col=textureLod(tComp,(b+f+0.5)/vec2(768,192),0).rgb;
    if(uHaveScene==1 && suv.x>=0.0 && suv.x<=1.0){ ivec2 as=textureSize(tAttr,0),c=ivec2(suv*vec2(as)); float n=0.0; for(int i=0;i<9;i++){ uint a=texelFetch(tAttr,clamp(c+ivec2(i%3-1,i/3-1),ivec2(0),as-1),0).r; if((a&5u)==1u) n+=1.0; } col=mix(col,scene(suv).rgb,n/9.0); }
    o=vec4(col,1); return; }
  float sa=0.0,sky=1.0;
  if(uHaveScene==1 && suv.x>=0.0 && suv.x<=1.0){ vec4 s=scene(suv); col=mix(col,s.rgb,s.a); sa=s.a;
    if(uComp==1){ ivec2 as=textureSize(tAttr,0); vec2 g=suv*vec2(as)-0.5,b=floor(g),f=g-b; sky=0.0; for(int i=0;i<4;i++){ ivec2 k=ivec2(i&1,i>>1); uint a=texelFetch(tAttr,clamp(ivec2(b)+k,ivec2(0),as-1),0).r; vec2 w=mix(1.0-f,f,vec2(k)); if((a&5u)!=1u) sky+=w.x*w.y; } } } // stars end softly behind an outline
  if(uComp==1){ vec2 d=(p-uCompRect.xy)/uCompRect.zw; if(all(greaterThanEqual(d,vec2(0)))&&all(lessThanEqual(d,vec2(1)))&&(uCompSky==0||sky>0.0)){ vec4 c=texture(tComp,d); col=mix(col,c.rgb,uCompSky==0?c.a:c.a*sky); } }
  if(uHideUi==0){ vec4 a=side?texture(tSide,vec2(cx<0.0?0.25:0.75,p.y)):layer(tAbove,q); col=clamp(a.rgb+a.a*col,0,1); }
  o=vec4(col,1);
#endif
})";
static const char* kSprVS = R"(
layout(location=0) in vec4 aR; layout(location=1) in vec4 aT; layout(location=2) in vec4 aC; uniform float uWide; out vec2 vT; out vec4 vC;
void main(){ vec2 k=vec2(gl_VertexID&1,gl_VertexID>>1); vec2 p=(aR.xy+aR.zw*k)/vec2(256,192); vT=mix(aT.xy,aT.zw,k); vC=aC; p.x=(p.x-0.5)/uWide+0.5; gl_Position=vec4(p*2-1,0,1); })"; // row 0 = top: no flip
// Rain: one straight thin line from the first to the last pixel of a streak, fading out upwards. aR = ends in DS pixels, aT.x = width in DS pixels
static const char* kLineVS = R"(
layout(location=0) in vec4 aR; layout(location=1) in vec4 aT; layout(location=2) in vec4 aC; uniform float uWide; uniform vec2 uOut; out vec4 vC; noperspective out vec2 vS; flat out float vH;
void main(){ vec2 k=vec2(gl_VertexID&1,gl_VertexID>>1), a=aR.xy/vec2(256,192), b=aR.zw/vec2(256,192); a.x=(a.x-0.5)/uWide+0.5; b.x=(b.x-0.5)/uWide+0.5; a*=uOut; b*=uOut; vec2 d=normalize(b-a),n=vec2(-d.y,d.x);
  vH=max(aT.x*uOut.y/384.0,0.5); vS=vec2((k.x*2.0-1.0)*(vH+1.0),k.y); vC=aC; vec2 p=mix(a,b,k.y)+n*vS.x; gl_Position=vec4(p/uOut*2.0-1.0,0,1); })";
static const char* kLineFS = R"(
in vec4 vC; noperspective in vec2 vS; flat in float vH; out vec4 o; void main(){ o=vec4(vC.rgb,vC.a*clamp(vH+0.5-abs(vS.x),0.0,1.0)*smoothstep(0.0,0.6,vS.y)*(1.0-smoothstep(0.97,1.0,vS.y)*0.5)); })";
static const char* kHoldFS = R"(
layout(binding=0) uniform sampler2D t; uniform vec3 uGain,uOffset; uniform vec4 uPlace; uniform vec2 uSize; out vec4 o; void main(){ vec2 p=gl_FragCoord.xy/uSize; vec4 c=texture(t,(p-0.5)*uPlace.x+0.5+uPlace.yz); o=vec4(clamp(c.rgb*uGain+uOffset,0.0,1.0),c.a); })";
static const char* kSprFS = R"(
in vec2 vT; in vec4 vC; out vec4 o; layout(binding=0) uniform sampler2D t; uniform int uGlyph;
void main(){ if(uGlyph==0){ o=texture(t,vT)*vC; return; }
  // letters: exact average over the screen pixel instead of mip levels, so stems stay crisp at every window size; a little steeper when enlarged beyond the atlas
  vec2 dx=dFdx(vT),dy=dFdy(vT); float a=0; for(int j=0;j<4;j++) for(int i=0;i<4;i++) a+=textureLod(t,vT+dx*((float(i)+0.5)/4-0.5)+dy*((float(j)+0.5)/4-0.5),0).a; a/=16;
  float f=length(dx*vec2(textureSize(t,0))); if(f<1) a=clamp((a-0.5)/max(f,0.4)+0.5,0.0,1.0); o=vec4(vC.rgb,vC.a*a); })";
}
