// GLSL of PostPipeline. OWNER: fx. Every pass is a compute shader except the shadow map and user shaders.
#pragma once
namespace duo::fxsh {
inline const char* kCommon = R"(#version 430 core
layout(local_size_x=8,local_size_y=8) in;
#define PI 3.14159265
uniform ivec2 uSize; uniform vec2 uPx; uniform mat4 uInvProj; uniform mat4 uProj; uniform int uFrame;
const uint AF_GEOM=1u,AF_ORTHO=2u,AF_SKY=4u,AF_TERRAIN=8u,AF_BILL=16u,AF_TRANS=32u,AF_EMIS=64u;
vec3 viewFromDepth(vec2 uv,float d){ vec4 p=uInvProj*vec4(vec3(uv,d)*2.0-1.0,1.0); return p.xyz/p.w; }
// lin.r = positive view distance along -Z (0 = nothing). Works for any projection of the usual form.
vec3 viewFromLin(vec2 uv,float z){ vec2 n=uv*2.0-1.0; float w=uProj[2][3]*-z+uProj[3][3];
  return vec3((n.x*w+uProj[2][0]*z-uProj[3][0])/uProj[0][0],(n.y*w+uProj[2][1]*z-uProj[3][1])/uProj[1][1],-z); }
vec2 uvFromView(vec3 p){ vec4 c=uProj*vec4(p,1.0); return c.xy/c.w*0.5+0.5; }
float ign(vec2 p){ return fract(52.9829189*fract(dot(p,vec2(0.06711056,0.00583715)))); }
float luma(vec3 c){ return dot(c,vec3(0.299,0.587,0.114)); }
)";
// G-buffer -> lin (R32F view distance) + nrm (RGBA16F xyz normal, w class: 0 unlit, 1 object, 2 terrain, 3 billboard, 4 translucent)
inline const char* kPrep = R"(
layout(binding=0) uniform sampler2D tDepth; layout(binding=1) uniform sampler2D tNormal; layout(binding=2) uniform usampler2D tAttr;
layout(r32f,binding=0) uniform writeonly image2D oLin; layout(rgba16f,binding=1) uniform writeonly image2D oNrm;
uniform int uHasNormal,uHasAttr;
void main(){ ivec2 p=ivec2(gl_GlobalInvocationID.xy); if(any(greaterThanEqual(p,uSize)))return; vec2 uv=(vec2(p)+0.5)*uPx;
  float d=texelFetch(tDepth,p,0).r; uint a=uHasAttr!=0?texelFetch(tAttr,p,0).r:(d<1.0?AF_GEOM:AF_SKY); float cls=1.0;
  if(d>=1.0||(a&AF_GEOM)==0u||(a&(AF_ORTHO|AF_SKY|AF_EMIS))!=0u)cls=0.0; else if((a&AF_BILL)!=0u)cls=3.0; else if((a&AF_TRANS)!=0u)cls=4.0; else if((a&AF_TERRAIN)!=0u)cls=2.0;
  vec3 v=viewFromDepth(uv,d); float z=(d>=1.0||(a&(AF_SKY|AF_ORTHO))!=0u)?0.0:max(-v.z,1e-4);
  vec3 n=uHasNormal!=0?texelFetch(tNormal,p,0).xyz:vec3(0);
  if(dot(n,n)<0.1&&z>0.0){ ivec2 m=uSize-1; vec3 l=viewFromDepth((vec2(p)+vec2(-0.5,0.5))*uPx,texelFetch(tDepth,max(p-ivec2(1,0),ivec2(0)),0).r),r=viewFromDepth((vec2(p)+vec2(1.5,0.5))*uPx,texelFetch(tDepth,min(p+ivec2(1,0),m),0).r),
      b=viewFromDepth((vec2(p)+vec2(0.5,-0.5))*uPx,texelFetch(tDepth,max(p-ivec2(0,1),ivec2(0)),0).r),t=viewFromDepth((vec2(p)+vec2(0.5,1.5))*uPx,texelFetch(tDepth,min(p+ivec2(0,1),m),0).r);
      vec3 dx=abs(r.z-v.z)<abs(v.z-l.z)?r-v:v-l,dy=abs(t.z-v.z)<abs(v.z-b.z)?t-v:v-b; n=cross(dx,dy); }
  n=dot(n,n)>0.0?normalize(n):vec3(0,0,1); if(dot(n,-v)<0.0)n=-n;
  imageStore(oLin,p,vec4(z)); imageStore(oNrm,p,vec4(n,cls)); }
)";
// Next mip of lin: keeps one real sample (alternating) so depth edges stay sharp
inline const char* kMip = R"(
layout(binding=0) uniform sampler2D tLin; layout(r32f,binding=0) uniform writeonly image2D oLin; uniform int uSrc;
void main(){ ivec2 p=ivec2(gl_GlobalInvocationID.xy); if(any(greaterThanEqual(p,uSize)))return; ivec2 m=textureSize(tLin,uSrc)-1;
  imageStore(oLin,p,texelFetch(tLin,min(p*2+ivec2((p.y&1)^1,p.x&1),m),uSrc)); }
)";
// uMode 1: hemisphere SSAO. uMode 2: MXAO style, horizon sectors (32 bit visibility mask) sampled over exponentially
// growing distances, with one bounce of colour from the occluders.
inline const char* kAO = R"(
layout(binding=0) uniform sampler2D tLin; layout(binding=1) uniform sampler2D tNrm; layout(binding=2) uniform sampler2D tCol;
layout(rgba16f,binding=0) uniform writeonly image2D oAO; uniform int uMode; uniform float uRadius; uniform float uThick;
vec3 pos(vec2 uv,float lod){ return viewFromLin(uv,textureLod(tLin,uv,lod).r); }
void main(){ ivec2 p=ivec2(gl_GlobalInvocationID.xy); if(any(greaterThanEqual(p,uSize)))return; vec2 uv=(vec2(p)+0.5)*uPx;
  float z=textureLod(tLin,uv,0.0).r; vec4 nc=textureLod(tNrm,uv,0.0); if(z<=0.0||nc.w<0.5){ imageStore(oAO,p,vec4(0,0,0,1)); return; }
  vec3 P=viewFromLin(uv,z),N=nc.xyz,V=normalize(-P); P+=N*z*0.0015; float w=abs(uProj[2][3])*z+uProj[3][3];
  float rpx=clamp(uRadius*uProj[1][1]*0.5*float(uSize.y)/w,3.0,float(uSize.y)*0.33);
  float n1=ign(vec2(p)+5.588238*float(uFrame&63)), n2=fract(ign(vec2(p.yx)+31.7)+0.61803399*float(uFrame&63));
  if(uMode==1){ float occ=0.0; const int K=14; vec3 T=normalize(abs(N.z)<0.9?cross(N,vec3(0,0,1)):cross(N,vec3(1,0,0))),B=cross(N,T);
    for(int i=0;i<K;i++){ float u=(float(i)+n1)/float(K),a=2.39996323*float(i)+n2*2.0*PI; float r=sqrt(1.0-u*u*0.92); vec3 h=T*cos(a)*r+B*sin(a)*r+N*sqrt(max(0.0,1.0-r*r)); float s=mix(0.08,1.0,fract(float(i)*0.618+n1)); s*=s;
      vec3 S=P+h*uRadius*s; if(S.z>-1e-3)continue; vec2 q=uvFromView(S); if(any(lessThan(q,vec2(0)))||any(greaterThan(q,vec2(1))))continue; float sz=textureLod(tLin,q,clamp(log2(rpx*s)-4.0,0.0,4.0)).r; if(sz<=0.0)continue;
      float dz=-S.z-sz; if(dz>0.002*z)occ+=smoothstep(0.0,1.0,uRadius/max(abs(-P.z-sz),1e-4)); }
    imageStore(oAO,p,vec4(0,0,0,clamp(1.0-occ/float(K)*1.15,0.0,1.0))); return; }
  const int SL=2,ST=6; float vis=0.0; vec3 gi=vec3(0);
  for(int s=0;s<SL;s++){ float phi=(float(s)+n1)*PI/float(SL); vec2 dir=vec2(cos(phi),sin(phi));
    vec3 D=vec3(dir,0.0),O=D-dot(D,V)*V,A=normalize(cross(D,V)); vec3 pn=N-A*dot(N,A); float pl=length(pn); if(pl<1e-4){vis+=1.0;continue;} float gam=sign(dot(O,pn))*acos(clamp(dot(pn/pl,V),-1.0,1.0)); uint mask=0u;
    for(int side=0;side<2;side++){ float sg=side==0?1.0:-1.0;
      for(int t=0;t<ST;t++){ float e=(float(t)+n2)/float(ST); float r=max(1.3*float(t+1),rpx*e*e); vec2 q=uv+dir*sg*r*uPx; if(any(lessThan(q,vec2(0)))||any(greaterThan(q,vec2(1))))break;
        float lod=clamp(log2(r)-4.5,0.0,4.0); float sz=textureLod(tLin,q,lod).r; if(sz<=0.0)continue; vec3 S=viewFromLin(q,sz),dv=S-P; float L=length(dv); float fall=clamp(1.6-1.6*L/uRadius,0.0,1.0); if(fall<=0.0)continue;
        vec3 fd=dv/max(L,1e-5),bd=normalize(dv-V*uThick); vec2 h=acos(clamp(vec2(dot(fd,V),dot(bd,V)),-1.0,1.0)); h=clamp((sg*h-gam+PI*0.5)/PI,0.0,1.0); h=vec2(min(h.x,h.y),max(h.x,h.y));
        uint a0=uint(h.x*32.0+0.5); uint cnt=uint((h.y-h.x)*32.0*fall+0.5); uint bits=cnt>0u&&a0<32u?((cnt>=32u?0xFFFFFFFFu:((1u<<cnt)-1u))<<a0):0u; uint nb=bits&~mask; mask|=bits;
        if(nb!=0u){ vec4 sn=textureLod(tNrm,q,0.0); gi+=textureLod(tCol,q,0.0).rgb*(float(bitCount(nb))/32.0)*clamp(dot(N,fd)+0.1,0.0,1.0)*(sn.w>0.5?clamp(0.3-dot(sn.xyz,fd),0.0,1.0):0.0); } } }
    vis+=1.0-float(bitCount(mask))/32.0; }
  vis/=float(SL); imageStore(oAO,p,vec4(gi/float(SL)*2.0,clamp(vis*1.06,0.0,1.0))); }
)";
// Separable depth/normal aware blur of AO+bleed and of the shadow term (narrower)
inline const char* kBlur = R"(
layout(binding=0) uniform sampler2D tLin; layout(binding=1) uniform sampler2D tNrm; layout(binding=2) uniform sampler2D tAO; layout(binding=3) uniform sampler2D tSh;
layout(rgba16f,binding=0) uniform writeonly image2D oAO; layout(r16f,binding=1) uniform writeonly image2D oSh; uniform ivec2 uDir; uniform int uDoAO,uDoSh;
void main(){ ivec2 p=ivec2(gl_GlobalInvocationID.xy); if(any(greaterThanEqual(p,uSize)))return; vec2 uv=(vec2(p)+0.5)*uPx; float z=textureLod(tLin,uv,0.0).r; vec4 n=textureLod(tNrm,uv,0.0);
  vec4 a=textureLod(tAO,uv,0.0); float s=textureLod(tSh,uv,0.0).r; if(z<=0.0||n.w<0.5){ imageStore(oAO,p,vec4(0,0,0,1)); imageStore(oSh,p,vec4(1)); return; }
  vec3 P=viewFromLin(uv,z); float wa=1.0,ws=1.0;
  for(int i=-3;i<=3;i++){ if(i==0)continue; vec2 q=uv+vec2(uDir*i)*uPx; float qz=textureLod(tLin,q,0.0).r; if(qz<=0.0)continue; vec4 qn=textureLod(tNrm,q,0.0); vec3 Q=viewFromLin(q,qz);
    float pd=abs(dot(Q-P,n.xyz))/(z*0.006); float w=exp(-pd*pd)*pow(max(dot(n.xyz,qn.xyz),0.0),8.0)*exp(-float(i*i)*0.06); if(uDoAO!=0){a+=textureLod(tAO,q,0.0)*w; wa+=w;} float v=w*exp(-float(i*i)*0.12); if(uDoSh!=0){s+=textureLod(tSh,q,0.0).r*v; ws+=v;} }
  imageStore(oAO,p,a/wa); imageStore(oSh,p,vec4(s/ws)); }
)";
// PCSS sun shadow
inline const char* kShadow = R"(
layout(binding=0) uniform sampler2D tLin; layout(binding=1) uniform sampler2D tNrm; layout(binding=2) uniform sampler2D tMap;
layout(r16f,binding=0) uniform writeonly image2D oSh; uniform mat4 uV2S; uniform vec3 uSun; uniform float uTexel; // world size of a texel
uniform float uDepthRange; uniform float uSoft;
void main(){ ivec2 p=ivec2(gl_GlobalInvocationID.xy); if(any(greaterThanEqual(p,uSize)))return; vec2 uv=(vec2(p)+0.5)*uPx; float z=textureLod(tLin,uv,0.0).r; vec4 n=textureLod(tNrm,uv,0.0);
  if(z<=0.0||n.w<0.5){ imageStore(oSh,p,vec4(1)); return; } vec3 P=viewFromLin(uv,z); float nl=dot(n.xyz,uSun); float sl=sqrt(clamp(1.0-nl*nl,0.0,1.0));
  P+=n.xyz*uTexel*(1.0+2.5*sl)*(nl<0.0?-1.0:1.0)*1.2+uSun*uTexel*1.0; vec3 s=(uV2S*vec4(P,1.0)).xyz; if(any(lessThan(s.xy,vec2(0)))||any(greaterThan(s.xy,vec2(1)))||s.z>1.0){ imageStore(oSh,p,vec4(1)); return; }
  float rot=(ign(vec2(p)+3.7*float(uFrame&63)))*2.0*PI; float tx=1.0/float(textureSize(tMap,0).x); float bias=uTexel*1.2/uDepthRange;
  float bd=0.0,bn=0.0; float sr=uSoft*tx*14.0; for(int i=0;i<10;i++){ float r=sqrt((float(i)+0.5)/10.0),a=2.39996*float(i)+rot; float d=textureLod(tMap,s.xy+vec2(cos(a),sin(a))*r*sr,0.0).r; if(d<s.z-bias*(1.0+r*2.0)){bd+=d;bn+=1.0;} }
  float sh=1.0; if(bn>0.0){ float gap=(s.z-bd/bn)*uDepthRange; float pr=clamp(gap*0.045*uSoft/uTexel,1.1,14.0)*tx; sh=0.0;
    for(int i=0;i<16;i++){ float r=sqrt((float(i)+0.5)/16.0),a=2.39996*float(i)+rot; vec2 q=(s.xy+vec2(cos(a),sin(a))*r*pr)/tx-0.5; vec2 f=fract(q); vec4 g=textureGather(tMap,(floor(q)+1.0)*tx); vec4 c=step(vec4(s.z-bias*(1.0+r*pr/tx*0.6)),g); sh+=mix(mix(c.w,c.z,f.x),mix(c.x,c.y,f.x),f.y); } sh/=16.0; }
  float edge=min(min(s.x,s.y),min(1.0-s.x,1.0-s.y)); sh=mix(1.0,sh,smoothstep(0.0,0.04,edge)); float att=n.w>2.5&&n.w<3.5?1.0:smoothstep(-0.05,0.22,nl); imageStore(oSh,p,vec4(min(sh,mix(0.45,1.0,att)))); }
)";
// Top-down height map -> nearest-wall distance field (jump flooding). Seeds are wall edges: texels much higher than a neighbour.
inline const char* kJfaInit = R"(
layout(binding=0) uniform sampler2D tH; layout(rgba16f,binding=0) uniform writeonly image2D o; uniform float uWall;
void main(){ ivec2 p=ivec2(gl_GlobalInvocationID.xy); if(any(greaterThanEqual(p,uSize)))return; float h=texelFetch(tH,p,0).r; vec4 r=vec4(-1); if(h>-1e8){ for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++){ ivec2 q=p+ivec2(i,j); if(any(lessThan(q,ivec2(0)))||any(greaterThanEqual(q,uSize)))continue; float g=texelFetch(tH,q,0).r; if(g>-1e8&&h-g>uWall)r=vec4(vec2(p),h,1.0);} }
  imageStore(o,p,r); }
)";
inline const char* kJfa = R"(
layout(binding=0) uniform sampler2D tH; layout(binding=1) uniform sampler2D tS; layout(rgba16f,binding=0) uniform writeonly image2D o; uniform float uWall; uniform int uStep;
void main(){ ivec2 p=ivec2(gl_GlobalInvocationID.xy); if(any(greaterThanEqual(p,uSize)))return; float h=texelFetch(tH,p,0).r; vec4 b=vec4(-1); float bd=1e9; vec4 keep=vec4(-1); float kd=1e9;
  for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++){ ivec2 q=p+ivec2(i,j)*uStep; if(any(lessThan(q,ivec2(0)))||any(greaterThanEqual(q,uSize)))continue; vec4 s=texelFetch(tS,q,0); if(s.w<0.0)continue; float d=distance(s.xy,vec2(p)); if(d<kd){kd=d;keep=s;} if(s.z>h+uWall*0.7&&d<bd){bd=d;b=s;} }
  imageStore(o,p,b.w>0.0?b:keep); }
)";
inline const char* kDist = R"(
layout(binding=0) uniform sampler2D tH; layout(binding=1) uniform sampler2D tS; layout(rg16f,binding=0) uniform writeonly image2D o; uniform float uWall; uniform float uTexelW;
void main(){ ivec2 p=ivec2(gl_GlobalInvocationID.xy); if(any(greaterThanEqual(p,uSize)))return; float h=texelFetch(tH,p,0).r; vec4 s=texelFetch(tS,p,0); float d=s.w>0.0&&s.z>h+uWall*0.7?distance(s.xy,vec2(p))*uTexelW:1e4; imageStore(o,p,vec4(min(d,1e4),h,0,0)); }
)";
// Lighting composite: AO (coloured multi-bounce), bleed, distance AO, shadow, rim
inline const char* kLight = R"(
layout(binding=0) uniform sampler2D tCol; layout(binding=1) uniform sampler2D tLin; layout(binding=2) uniform sampler2D tNrm; layout(binding=3) uniform sampler2D tAO; layout(binding=4) uniform sampler2D tSh; layout(binding=5) uniform sampler2D tDist; layout(binding=6) uniform usampler2D tAttr;
layout(rgba16f,binding=0) uniform writeonly image2D o; uniform float uAO,uShadow,uRim,uDistS,uDistR,uUnit; uniform vec3 uSun,uUp; uniform mat4 uV2D; uniform int uDebug,uHasAttr,uHalf;
vec3 multiBounce(float ao,vec3 a){ vec3 x=2.0404*a-0.3324,y=-4.7951*a+0.6417,z=2.7552*a+0.6903; return max(vec3(ao),((ao*x+y)*ao+z)*ao); }
float distAO(vec3 P,vec3 N){ vec3 q=(uV2D*vec4(P,1.0)).xyz; if(any(lessThan(q.xy,vec2(0.002)))||any(greaterThan(q.xy,vec2(0.998))))return 0.0; vec2 sz=vec2(textureSize(tDist,0)); float acc=0.0,w=0.0;
  // smooth tent over valid height layers
  vec2 c=q.xy*sz-0.5; ivec2 b=ivec2(floor(c)); vec2 f=c-vec2(b); for(int j=-1;j<=2;j++)for(int i=-1;i<=2;i++){ vec2 e=texelFetch(tDist,clamp(b+ivec2(i,j),ivec2(0),ivec2(sz)-1),0).rg; if(abs(e.y-q.z)>uUnit*0.3)continue; vec2 t=max(vec2(0),1.0-abs(vec2(i,j)-f)*0.5); float k=t.x*t.y; float x=clamp(1.0-e.x/uDistR,0.0,1.0); acc+=x*k; w+=k; }
  if(w<=0.0){ // ground below something: continue the surrounding ground
    for(int r=3;r<=48&&w<=0.0;r*=2)for(int i=0;i<12;i++){ float a=float(i)*0.5236; vec2 e=texelFetch(tDist,clamp(ivec2(c+0.5+vec2(cos(a),sin(a))*float(r)),ivec2(0),ivec2(sz)-1),0).rg; if(abs(e.y-q.z)>uUnit*0.3)continue; acc+=clamp(1.0-e.x/uDistR,0.0,1.0); w+=1.0; } if(w<=0.0)return 0.0; }
  float x=acc/w; x=x*x*(1.6-0.6*x); return x*smoothstep(0.35,0.8,dot(N,uUp)); }
void main(){ ivec2 p=ivec2(gl_GlobalInvocationID.xy); if(any(greaterThanEqual(p,uSize)))return; vec4 c=texelFetch(tCol,p,0); vec4 n=texelFetch(tNrm,p,0); float z=texelFetch(tLin,p,0).r;
  if(z<=0.0||n.w<0.5){ imageStore(o,p,uDebug==0?c:vec4(vec3(uDebug==5?0.5:1.0),1)); return; } vec2 uv=(vec2(p)+0.5)*uPx; vec3 P=viewFromLin(uv,z); vec4 ao; float sh;
  if(uHalf==0){ ao=texelFetch(tAO,p,0); sh=texelFetch(tSh,p,0).r; } else { vec2 hs=vec2(textureSize(tAO,0)),h=uv*hs-0.5; ivec2 b=ivec2(floor(h)); vec2 f=h-vec2(b); ao=vec4(0);sh=0.0; float w=0.0; for(int i=0;i<4;i++){ ivec2 k=ivec2(i&1,i>>1),q=clamp(b+k,ivec2(0),ivec2(hs)-1); float qz=textureLod(tLin,(vec2(q)+0.5)/hs,0.0).r; vec2 g=mix(1.0-f,f,vec2(k)); float v=(g.x*g.y+0.001)*(qz>0.0?exp(-abs(qz-z)/(z*0.01)):0.0)+1e-6; ao+=texelFetch(tAO,q,0)*v; sh+=texelFetch(tSh,q,0).r*v; w+=v; } ao/=w; sh/=w; }
  vec3 a=clamp(c.rgb,0.0,1.0); a*=a; float vis=pow(clamp(ao.a,0.0,1.0),1.0+uAO*0.9); float k=n.w>2.5&&n.w<3.5?uAO*0.6:min(uAO,1.0); vec3 L=mix(vec3(1),multiBounce(vis,a*0.8),k); vec3 bleed=ao.rgb*ao.rgb*k*0.55;
  float da=uDistS>0.0?distAO(P,n.xyz)*uDistS:0.0; L*=mix(vec3(1),vec3(0.30,0.33,0.40)+a*0.25,clamp(da,0.0,1.0));
  float sk=uShadow*(1.0-sh); L*=mix(vec3(1),vec3(0.12,0.16,0.30),sk*0.92);
  vec3 r=c.rgb*sqrt(L)*mix(1.0,1.0,0.0); r=c.rgb*mix(sqrt(L),L,0.55)+c.rgb*bleed; float rim=0.0;
  if(uRim>0.0&&(n.w<1.5)){ vec3 V=normalize(-P); float fr=pow(clamp(1.0-dot(n.xyz,V),0.0,1.0),2.2); vec2 d=n.xy; float dl=length(d); if(dl>0.05){ d/=dl; float px=max(2.0,float(uSize.y)/360.0); float hit=0.0; uint id=uHasAttr!=0?texelFetch(tAttr,p,0).r>>8:0u; for(int i=1;i<=3;i++){ ivec2 q=clamp(p+ivec2(round(d*px*float(i))),ivec2(0),uSize-1); float qz=texelFetch(tLin,q,0).r; float dz=qz<=0.0?1e3:(qz-z); hit=max(hit,smoothstep(0.12*uUnit,0.5*uUnit,dz)*(1.0-float(i-1)*0.25)); }
      float side=0.35+0.65*smoothstep(-0.2,0.7,dot(n.xyz,uSun)); rim=hit*smoothstep(0.08,0.55,fr)*side*mix(0.45,1.0,sh); } r+=uRim*rim*(vec3(1.0,0.96,0.86)*0.55+c.rgb*0.9); }
  if(uDebug==1)r=vec3(vis); else if(uDebug==2)r=vec3(sh); else if(uDebug==3)r=vec3(rim); else if(uDebug==4)r=vec3(1.0-da); else if(uDebug==5)r=n.xyz*0.5+0.5;
  imageStore(o,p,vec4(r,c.a)); }
)";
// Temporal resolve in YCoCg with variance clipping, object id + depth disocclusion test, bicubic history
inline const char* kTemporal = R"(
layout(binding=0) uniform sampler2D tCur; layout(binding=1) uniform sampler2D tHist; layout(binding=2) uniform sampler2D tMotion; layout(binding=3) uniform sampler2D tLin; layout(binding=4) uniform sampler2D tHLin; layout(binding=5) uniform usampler2D tAttr; layout(binding=6) uniform usampler2D tHId;
layout(rgba16f,binding=0) uniform writeonly image2D o; layout(r32ui,binding=1) uniform writeonly uimage2D oId; uniform int uHasMotion,uHasAttr,uReset; uniform float uBlend;
vec3 Y(vec3 c){ return vec3(dot(c,vec3(.25,.5,.25)),dot(c,vec3(.5,0,-.5)),dot(c,vec3(-.25,.5,-.25))); } vec3 iY(vec3 c){ float t=c.x-c.z; return vec3(t+c.y,c.x+c.z,t-c.y); }
vec4 hist(vec2 uv){ vec2 s=vec2(uSize),q=uv*s,t=floor(q-0.5)+0.5,f=q-t; vec2 w0=f*(-.5+f*(1.-.5*f)),w1=1.+f*f*(-2.5+1.5*f),w2=f*(.5+f*(2.-1.5*f)),w3=f*f*(-.5+.5*f),w12=w1+w2; vec2 a=(t-1.0)/s,b=(t+w2/w12)/s,c=(t+2.0)/s;
  vec4 r=textureLod(tHist,vec2(b.x,a.y),0.)*w12.x*w0.y+textureLod(tHist,vec2(a.x,b.y),0.)*w0.x*w12.y+textureLod(tHist,b,0.)*w12.x*w12.y+textureLod(tHist,vec2(c.x,b.y),0.)*w3.x*w12.y+textureLod(tHist,vec2(b.x,c.y),0.)*w12.x*w3.y; float w=w12.x*w0.y+w0.x*w12.y+w12.x*w12.y+w3.x*w12.y+w12.x*w3.y; return r/w; }
void main(){ ivec2 p=ivec2(gl_GlobalInvocationID.xy); if(any(greaterThanEqual(p,uSize)))return; vec4 c=texelFetch(tCur,p,0); uint at=uHasAttr!=0?texelFetch(tAttr,p,0).r:AF_GEOM; imageStore(oId,p,uvec4(at));
  if(uReset!=0||(at&(AF_ORTHO|AF_SKY))!=0u){ imageStore(o,p,c); return; }
  float z=texelFetch(tLin,p,0).r; ivec2 bp=p; float bz=z>0.0?z:1e9; for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++){ if(i==0&&j==0)continue; ivec2 q=clamp(p+ivec2(i,j),ivec2(0),uSize-1); float k=texelFetch(tLin,q,0).r; if(k>0.0&&k<bz*0.98){bz=k;bp=q;} }
  vec2 mv=uHasMotion!=0?texelFetch(tMotion,bp,0).xy:vec2(0); vec2 uv=(vec2(p)+0.5)*uPx,h=uv-mv; if(any(lessThan(h,vec2(0)))||any(greaterThan(h,vec2(1)))){ imageStore(o,p,c); return; }
  uint aid=uHasAttr!=0?texelFetch(tAttr,bp,0).r:0u; bool ok=false; ivec2 hp=ivec2(h*vec2(uSize)); for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++){ ivec2 q=clamp(hp+ivec2(i,j),ivec2(0),uSize-1); uint hi=texelFetch(tHId,q,0).r; float hz=texelFetch(tHLin,q,0).r; if((hi&AF_ORTHO)==0u&&(uHasAttr==0||(hi>>8)==(aid>>8))&&(bz>1e8||abs(hz-bz)<bz*0.12))ok=true; }
  if(!ok){ imageStore(o,p,c); return; }
  vec3 m1=vec3(0),m2=vec3(0); for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++){ vec3 q=Y(texelFetch(tCur,clamp(p+ivec2(i,j),ivec2(0),uSize-1),0).rgb); m1+=q;m2+=q*q; } m1/=9.0; vec3 sd=sqrt(max(m2/9.0-m1*m1,0.0)); 
  vec4 H=hist(h); vec3 y=Y(H.rgb),d=y-m1,e=sd*1.1+0.004; vec3 q=abs(d/e); float mx=max(q.x,max(q.y,q.z)); if(mx>1.0)y=m1+d/mx; float sp=length(mv*vec2(uSize)); float b=mix(uBlend,0.35,clamp(sp/24.0,0.0,1.0)); b=mix(b,0.6,clamp((mx-2.0)*0.25,0.0,1.0));
  vec3 cy=Y(c.rgb); float wc=b/(1.0+cy.x),wh=(1.0-b)/(1.0+y.x); imageStore(o,p,vec4(max(iY((cy*wc+y*wh)/(wc+wh)),0.0),c.a)); }
)";
// Inspection views (Settings::gfx_view). 1 motion: hue = direction on screen (right 0, up 90, left 180, down 270 degrees), chroma = L/(L+1) with L = DS
// pixels moved since the previous drawn instant, over a faint grey picture; colour wheel in the corner. 2 depth: near = bright. 3 view-space normals.
inline const char* kView = R"(
layout(binding=0) uniform sampler2D tCol; layout(binding=1) uniform sampler2D tMotion; layout(binding=2) uniform sampler2D tLin; layout(binding=3) uniform sampler2D tNrm;
layout(rgba16f,binding=0) uniform writeonly image2D o; uniform int uMode,uHasMotion;
vec3 wheel(vec2 v){ float h=atan(v.y,v.x)/(2.0*PI)*6.0; return clamp(abs(mod(h+vec3(0,4,2),6.0)-3.0)-1.0,0.0,1.0); }
void main(){ ivec2 p=ivec2(gl_GlobalInvocationID.xy); if(any(greaterThanEqual(p,uSize)))return; float z=texelFetch(tLin,p,0).r; vec3 r=vec3(0);
  if(uMode==1){ vec2 m=uHasMotion!=0?texelFetch(tMotion,p,0).xy*vec2(uSize)*192.0/float(uSize.y):vec2(0); float l=length(m); if(l<0.004)l=0.0; float k=l/(l+1.0); float g=luma(clamp(texelFetch(tCol,p,0).rgb,0.0,1.0))*0.22; r=vec3(g*(1.0-k)); if(l>0.0)r+=wheel(m)*k;
    float R=float(uSize.y)*0.06; vec2 q=vec2(p)+0.5-vec2(R*1.4); float d=length(q); if(d<R+2.0)r=d<R?mix(vec3(0.05),wheel(q),d/R):vec3(0.75); }
  else if(uMode==2){ float a=0.0,w=0.0; for(int j=0;j<6;j++)for(int i=0;i<8;i++){ float s=texelFetch(tLin,ivec2((vec2(i,j)+0.5)/vec2(8,6)*vec2(uSize)),0).r; if(s>0.0){a+=s;w+=1.0;} } r=vec3(z>0.0?exp2(-pow(z*max(w,1.0)/max(a,1e-6),1.6)):0.0); }
  else { vec4 n=texelFetch(tNrm,p,0); r=z>0.0?n.xyz*0.5+0.5:vec3(0); }
  imageStore(o,p,vec4(r,1)); }
)";
inline const char* kBloomDown = R"(
layout(binding=0) uniform sampler2D tS; layout(binding=1) uniform sampler2D tNrm; layout(rgba16f,binding=0) uniform writeonly image2D o; uniform int uFirst,uHasAttr; layout(binding=2) uniform usampler2D tAttr; uniform float uLod; uniform vec2 uSrcPx;
vec3 S(vec2 uv){ vec4 C=textureLod(tS,uv,uLod); vec3 c=C.rgb; if(uFirst!=0){ if(uHasAttr!=0){ ivec2 z=textureSize(tAttr,0); if((texelFetch(tAttr,clamp(ivec2(uv*vec2(z)),ivec2(0),z-1),0).r&AF_ORTHO)!=0u)return vec3(0); c*=clamp(C.a,0.0,1.0); } float l=max(c.r,max(c.g,c.b)); float k=max(0.0,l-0.72); c*=min(1.0,k*k*7.0)/max(1.0,l*0.6); } return c; }
void main(){ ivec2 p=ivec2(gl_GlobalInvocationID.xy); if(any(greaterThanEqual(p,uSize)))return; vec2 uv=(vec2(p)+0.5)*uPx,h=uSrcPx; vec3 c=S(uv)*4.0+S(uv+vec2(-h.x,-h.y))+S(uv+vec2(h.x,-h.y))+S(uv+vec2(-h.x,h.y))+S(uv+h); imageStore(o,p,vec4(c/8.0,1)); }
)";
inline const char* kBloomUp = R"(
layout(binding=0) uniform sampler2D tS; layout(binding=1) uniform sampler2D tBase; layout(rgba16f,binding=0) uniform writeonly image2D o; uniform vec2 uSrcPx; uniform float uLodS,uLodB;
void main(){ ivec2 p=ivec2(gl_GlobalInvocationID.xy); if(any(greaterThanEqual(p,uSize)))return; vec2 uv=(vec2(p)+0.5)*uPx,h=uSrcPx; vec3 c=vec3(0); const vec2 k[8]=vec2[8](vec2(-2,0),vec2(2,0),vec2(0,-2),vec2(0,2),vec2(-1,-1),vec2(1,-1),vec2(-1,1),vec2(1,1)); for(int i=0;i<8;i++)c+=textureLod(tS,uv+k[i]*h*0.5,uLodS).rgb*(i<4?1.0:2.0); imageStore(o,p,vec4(c/12.0*0.85+textureLod(tBase,uv,uLodB).rgb,1)); }
)";
inline const char* kGrade = R"(
layout(binding=0) uniform sampler2D tS; layout(binding=1) uniform sampler2D tBloom; layout(rgba16f,binding=0) uniform writeonly image2D o; uniform float uExposure,uContrast,uSat,uBloom,uVig,uSharp; layout(binding=2) uniform usampler2D tAttr; uniform int uHasAttr;
vec3 F(ivec2 p){ return texelFetch(tS,clamp(p,ivec2(0),uSize-1),0).rgb; }
void main(){ ivec2 p=ivec2(gl_GlobalInvocationID.xy); if(any(greaterThanEqual(p,uSize)))return; vec4 C=texelFetch(tS,p,0); vec3 c=C.rgb; vec2 uv=(vec2(p)+0.5)*uPx;
  if(uSharp>0.0){ vec3 a=F(p+ivec2(0,1)),b=F(p-ivec2(0,1)),d=F(p+ivec2(1,0)),e=F(p-ivec2(1,0)); vec3 mn=min(c,min(min(a,b),min(d,e))),mx=max(c,max(max(a,b),max(d,e))); vec3 amp=sqrt(clamp(min(mn,1.0-min(mx,1.0))/max(mx,1e-3),0.0,1.0)); vec3 w=-amp*mix(0.08,0.2,min(uSharp,1.0))*min(uSharp*4.0,1.0); c=clamp((c+(a+b+d+e)*w)/(1.0+4.0*w),0.0,2.0); }
  if(uBloom>0.0&&(uHasAttr==0||(texelFetch(tAttr,p,0).r&AF_ORTHO)==0u)){ vec3 b=textureLod(tBloom,uv,0.0).rgb*uBloom*0.55; c=c+b*(1.0-clamp(c,0.0,1.0)*0.6); }
  if(uExposure!=1.0)c*=uExposure; if(uContrast!=1.0)c=max((c-0.5)*uContrast+0.5,0.0); if(uSat!=1.0)c=max(mix(vec3(luma(c)),c,uSat),0.0);
  if(uVig>0.0){ vec2 v=(uv-0.5)*vec2(1.0,0.85); float r=dot(v,v)*2.2; c*=1.0-uVig*smoothstep(0.12,1.0,r)*0.95; }
  imageStore(o,p,vec4(c,C.a)); }
)";
inline const char* kFullVS = R"(#version 430 core
out vec2 vUV; void main(){ vec2 p=vec2(gl_VertexID==1?3:-1,gl_VertexID==2?3:-1); vUV=p*0.5+0.5; gl_Position=vec4(p,0,1); }
)";
inline const char* kUserHead = R"(#version 430 core
in vec2 vUV; layout(location=0) out vec4 duoOut; uniform sampler2D uScene; uniform vec2 uResolution; uniform float uTime,uFlip; uniform int uFrame;
vec4 scene(vec2 uv){ uv=clamp(uv,0.0,1.0); uv.y=mix(uv.y,1.0-uv.y,uFlip); return textureLod(uScene,uv,0.0); }
float luma(vec3 c){ return dot(c,vec3(0.299,0.587,0.114)); }
float hash(vec2 p){ vec3 q=fract(vec3(p.xyx)*0.1031); q+=dot(q,q.yzx+33.33); return fract((q.x+q.y)*q.z); }
#line 1
)";
inline const char* kUserTail = "\nvoid main(){ vec4 c=effect(vec2(vUV.x,mix(vUV.y,1.0-vUV.y,uFlip))); duoOut=vec4(max(c.rgb,0.0),textureLod(uScene,vUV,0.0).a); }\n";
inline const char* kMapVS = R"(#version 430 core
layout(location=0) in vec3 aPos; layout(location=1) in vec2 aUV; uniform mat4 uM; out vec2 vUV; out float vH; void main(){ gl_Position=uM*vec4(aPos,1.0); vH=gl_Position.z; vUV=aUV; }
)";
inline const char* kMapFS = R"(#version 430 core
in vec2 vUV; in float vH; uniform int uCut; uniform sampler2D uTex; layout(location=0) out float oH; uniform float uHScale; void main(){ if(uCut!=0&&texture(uTex,vUV).a<0.5)discard; oH=-vH*uHScale; }
)";
}
