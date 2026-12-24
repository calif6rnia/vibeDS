// GLSL sources for SceneRenderer. OWNER: render.
#pragma once
namespace duo::rsh {
static const char* kHead = "#version 430 core\n";
static const char* kSceneVS = R"(
layout(location=0) in vec3 aPos; layout(location=1) in vec3 aPrev; layout(location=2) in vec3 aN; layout(location=3) in vec2 aUV; layout(location=4) in vec4 aCol;
uniform mat4 uView, uProj, uPrevVP, uOrigVP; uniform float uZBias,uNear; uniform int uWBuf; flat out float vNear;
out vec4 vCol; out vec2 vUV; out vec3 vN; noperspective out float vDummy; out vec4 vClip; out vec4 vPrev; out vec4 vOrig; out vec3 vEye;
void main(){
  vec4 e=uView*vec4(aPos,1); vec4 c=uProj*e; vClip=c; vPrev=uPrevVP*vec4(aPrev,1); vOrig=uOrigVP*vec4(aPos,1);
  vN=mat3(uView)*aN; vEye=e.xyz; vUV=aUV; vCol=aCol; vDummy=0;
  gl_ClipDistance[0]=uNear>0.0?min(c.z+c.w,-e.z-uNear):c.z+c.w;           // near plane by hand: depth clamp stays on for the far plane
  vNear=-e.z;
  c.z-=uZBias*c.w; gl_Position=c;
})";
static const char* kSceneFS = R"(
in vec4 vCol; in vec2 vUV; in vec3 vN; noperspective in float vDummy; in vec4 vClip; in vec4 vPrev; in vec4 vOrig; in vec3 vEye;
layout(location=0) out vec4 oCol; layout(location=1) out vec4 oN; layout(location=2) out vec2 oMot; layout(location=3) out uint oAttr; layout(location=4) out float oDs; layout(location=5) out vec4 oAux;
layout(binding=0) uniform sampler2D uTex;
uniform int uPass;      // 0 opaque, 1 opaque texels of a translucent draw, 2 translucent, 3 shadow mask, 4 wireframe
uniform int uMode, uHasTex, uCut, uA2C, uHighlight, uWBuf; uniform float uAlphaRef, uWhite, uFlat; uniform uint uAttr; uniform vec2 uIdFog; uniform vec3 uToon[32]; uniform int uStatic; uniform float uNear; flat in float vNear;
//FLATTEN//
vec4 shade(){
  vec4 v=vCol; v.rgb=clamp(v.rgb,0,1); float toonIdx=v.r;
  if(uFlat>0.5) v.rgb=duoFlattenVertexColour(v.rgb,uWhite,uFlat);
  vec3 toon=uToon[int(clamp(toonIdx,0,1)*31.0+0.01)];
  if(uMode==2) v.rgb = uHighlight==0 ? toon : v.rrr;
  vec4 c=v;
  if(uHasTex==1){ vec4 t=texture(uTex,vUV);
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
  if(uPass==0){
    if(uCut==1){ float w=fwidth(c.a); float a=clamp((c.a-0.5)/max(w,1e-3)+0.5,0,1); if(uA2C==1){ if(a<=0.02) discard; c.a=a; } else { if(c.a<0.5) discard; c.a=1; } }
    else c.a=1;
  } else if(uPass==1){ if(c.a<30.5/31.0) discard; c.a=1; }
  else { if(c.a<0.5/31.0 || c.a*31.0<=uAlphaRef) discard; if(uCut==2 && c.a>=30.5/31.0) discard; }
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
layout(binding=0) uniform S2 tCol; layout(binding=1) uniform S2 tN; layout(binding=2) uniform S2 tMot; layout(binding=3) uniform U2 tAttr; layout(binding=4) uniform S2 tDs; layout(binding=5) uniform S2 tAux; layout(binding=6) uniform S2 tZ;
layout(location=0) out vec4 oCol; layout(location=1) out vec4 oN; layout(location=2) out vec2 oMot; layout(location=3) out uint oAttr;
uniform int uFog, uFogAlphaOnly, uFogOffset, uFogShift, uEdge, uEdgeR; uniform vec4 uFogCol; uniform float uDens[34]; uniform vec3 uEdgeCol[8]; uniform float uEdgeA;
float dens(float d){ int z=int(d*16777216.0); if(z<uFogOffset) return uDens[0]; uint u=(uint(z-uFogOffset)>>2)<<uint(uFogShift); int i=int(u>>17); if(i>=32) return uDens[32]; return mix(uDens[i],uDens[i+1],float(u&0x1FFFFu)/131072.0); }
void main(){
  ivec2 p=ivec2(gl_FragCoord.xy), 
#if SAMPLES>1
  sz=textureSize(tCol)-1;
#else
  sz=textureSize(tCol,0)-1;
#endif
  vec4 acc=vec4(0);
  for(int s=0;s<SAMPLES;s++){ vec4 c=F(tCol,p,s);
    if(uFog==1 && F(tAux,p,s).g>0.5){ float d=dens(F(tDs,p,s).r); vec3 st=c.a>0?c.rgb/c.a:vec3(0); if(uFogAlphaOnly==0) st=mix(st,uFogCol.rgb,d); float a=mix(c.a,uFogCol.a,d); c=vec4(st*a,a); }
    acc+=c; }
  acc/=float(SAMPLES);
  vec4 o=vec4(acc.a>0.0005?acc.rgb/acc.a:vec3(0),acc.a);
  if(uEdge==1){ int id=int(F(tAux,p,0).r*63.0+0.5); float z=F(tDs,p,0).r; bool m=false; ivec2 D[4]=ivec2[4](ivec2(uEdgeR,0),ivec2(-uEdgeR,0),ivec2(0,uEdgeR),ivec2(0,-uEdgeR));
    if(F(tZ,p,0).r<1.0) for(int i=0;i<4;i++){ ivec2 q=clamp(p+D[i],ivec2(0),sz); int j=int(F(tAux,q,0).r*63.0+0.5); if(j!=id && z<F(tDs,q,0).r) m=true; }
    if(m){ o.rgb=mix(o.rgb,uEdgeCol[id>>3],uEdgeA); } }
  oCol=o; oN=F(tN,p,0); oMot=F(tMot,p,0).rg; oAttr=F(tAttr,p,0).r; gl_FragDepth=F(tZ,p,0).r;
})";
// Final composite of one physical screen at output resolution. Output row 0 = top.
static const char* kCompFS = R"(
in vec2 vP; out vec4 o;
layout(binding=0) uniform sampler2D tAbove; layout(binding=1) uniform sampler2D tBelow; layout(binding=2) uniform sampler2D tScene; layout(binding=3) uniform sampler2D tSide; layout(binding=4) uniform sampler2D tComp; layout(binding=5) uniform usampler2D tAttr;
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
vec4 layer(sampler2D t, vec2 q){          // q in DS pixels, top-left origin
  if(uFilter==2) return xbr(t,q);
  vec2 g=q-0.5, b=floor(g), f=g-b;
  if(uFilter==0) f=clamp((f-0.5)*max(uScale,1.0)+0.5,0,1);   // nearest with one output pixel of coverage at texel borders
  return mix(mix(px(t,ivec2(b)),px(t,ivec2(b)+ivec2(1,0)),f.x),mix(px(t,ivec2(b)+ivec2(0,1)),px(t,ivec2(b)+ivec2(1,1)),f.x),f.y);
}
vec4 scene(vec2 uv){                      // Catmull-Rom when magnified, 4 taps when minified. straight alpha
  vec2 ts=vec2(textureSize(tScene,0)); float r=ts.y/uOut.y;
  if(r>1.02){ vec2 d=0.25/uOut; vec4 a=vec4(0); for(int i=0;i<4;i++){ vec4 c=textureLod(tScene,uv+d*vec2((i&1)*2-1,(i>>1)*2-1),0); a+=vec4(c.rgb*c.a,c.a);} a*=0.25; return vec4(a.a>0?a.rgb/a.a:vec3(0),a.a); }
  if(r>0.98) return textureLod(tScene,uv,0);
  vec2 sp=uv*ts, t1=floor(sp-0.5)+0.5, f=sp-t1; vec2 w0=f*(-0.5+f*(1.0-0.5*f)), w1=1.0+f*f*(-2.5+1.5*f), w2=f*(0.5+f*(2.0-1.5*f)), w3=f*f*(-0.5+0.5*f), w12=w1+w2;
  vec2 p0=(t1-1.0)/ts, p3=(t1+2.0)/ts, p12=(t1+w2/w12)/ts;
  vec4 c=textureLod(tScene,vec2(p12.x,p0.y),0)*w12.x*w0.y+textureLod(tScene,vec2(p0.x,p12.y),0)*w0.x*w12.y+textureLod(tScene,p12,0)*w12.x*w12.y+textureLod(tScene,vec2(p3.x,p12.y),0)*w3.x*w12.y+textureLod(tScene,vec2(p12.x,p3.y),0)*w12.x*w3.y;
  c/=(w12.x*w0.y+w0.x*w12.y+w12.x*w12.y+w3.x*w12.y+w12.x*w3.y); return clamp(c,0,1);
}
void main(){
  vec2 p=vec2(vP.x,(vP.y-uTop)/(1.0-uTop)); float cx=(p.x-0.5)*uWide+0.5; vec2 q=vec2(cx*256.0,p.y*192.0); bool side=cx<0.0||cx>1.0;
  if(uHas3D==0){ o=vec4(side?vec3(0):layer(tAbove,q).rgb,1); return; }
  float mxp=q.x<0.0?-q.x:(q.x>256.0?512.0-q.x:q.x); mxp=clamp(mxp,0.0,256.0);
  vec3 col=layer(tBelow,vec2(mxp,q.y)).rgb;
  vec2 suv=vec2(p.x+uScroll/(256.0*uWide),1.0-vP.y);
  if(p.y<0.0){                            // joined upper screen: its last line lies on the first line of this one, 3D objects reach into it
    vec2 g=vec2(q.x+256.0,q.y+192.0)-0.5, b=floor(g), f=clamp((g-b-0.5)*max(uScale,1.0)*0.5+0.5,0,1); col=textureLod(tComp,(b+f+0.5)/vec2(768,192),0).rgb;
    if(uHaveScene==1 && suv.x>=0.0 && suv.x<=1.0){ ivec2 as=textureSize(tAttr,0),c=ivec2(suv*vec2(as)); float n=0.0; for(int i=0;i<9;i++){ uint a=texelFetch(tAttr,clamp(c+ivec2(i%3-1,i/3-1),ivec2(0),as-1),0).r; if((a&5u)==1u) n+=1.0; } col=mix(col,scene(suv).rgb,n/9.0); }
    o=vec4(col,1); return; }
  float sa=0.0; bool sky=true;
  if(uHaveScene==1 && suv.x>=0.0 && suv.x<=1.0){ vec4 s=scene(suv); col=mix(col,s.rgb,s.a); sa=s.a;
    if(uComp==1){ ivec2 as=textureSize(tAttr,0); uint a=texelFetch(tAttr,clamp(ivec2(suv*vec2(as)),ivec2(0),as-1),0).r; sky=(a&5u)!=1u; } }
  if(uComp==1){ vec2 d=(p-uCompRect.xy)/uCompRect.zw; if(all(greaterThanEqual(d,vec2(0)))&&all(lessThanEqual(d,vec2(1)))&&(uCompSky==0||sky)){ vec4 c=texture(tComp,d); col=mix(col,c.rgb,c.a); } }
  if(uHideUi==0){ vec4 a=side?texture(tSide,vec2(0.5,p.y)):layer(tAbove,q); col=clamp(a.rgb+a.a*col,0,1); }
  o=vec4(col,1);
})";
static const char* kSprVS = R"(
layout(location=0) in vec4 aR; layout(location=1) in vec4 aT; layout(location=2) in vec4 aC; uniform float uWide; out vec2 vT; out vec4 vC;
void main(){ vec2 k=vec2(gl_VertexID&1,gl_VertexID>>1); vec2 p=(aR.xy+aR.zw*k)/vec2(256,192); vT=mix(aT.xy,aT.zw,k); vC=aC; p.x=(p.x-0.5)/uWide+0.5; gl_Position=vec4(p*2-1,0,1); })"; // row 0 = top: no flip
static const char* kSprFS = R"(
in vec2 vT; in vec4 vC; out vec4 o; layout(binding=0) uniform sampler2D t; void main(){ o=texture(t,vT)*vC; })";
}
