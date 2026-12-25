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
// REF 1 = a pass as it was before it was made cheaper, only for comparing pictures (PostPipeline::reference). Both ways give the same values.
// G-buffer -> lin (R32F view distance) + nrm (RGBA16F xyz normal, w class: 0 unlit, 1 object, 2 terrain, 3 billboard, 4 translucent)
inline const char* kPrep = R"(
layout(binding=0) uniform sampler2D tDepth; layout(binding=1) uniform sampler2D tNormal; layout(binding=2) uniform usampler2D tAttr;
layout(r32f,binding=0) uniform writeonly image2D oLin; layout(rgba16f,binding=1) uniform writeonly image2D oNrm; layout(r8,binding=2) uniform writeonly image2D oMask; // mask: 1 beside an outline
uniform int uHasNormal,uHasAttr;
float zl(float d){ float n=d*2.0-1.0; return -(uInvProj[2][2]*n+uInvProj[3][2])/(uInvProj[2][3]*n+uInvProj[3][3]); }
float iz(float d){ return d>=1.0?0.0:1.0/max(zl(d),1e-4); } float iz(ivec2 p){ return iz(texelFetch(tDepth,clamp(p,ivec2(0),uSize-1),0).r); }
void main(){ ivec2 p=ivec2(gl_GlobalInvocationID.xy); if(any(greaterThanEqual(p,uSize)))return; vec2 uv=(vec2(p)+0.5)*uPx;
  ivec2 g=p;
#if REF
  float d=texelFetch(tDepth,p,0).r;
#else
  vec4 lo=textureGather(tDepth,vec2(p)*uPx),hi=textureGather(tDepth,vec2(p+1)*uPx); float d=lo.y; // lo: (-1,0)(0,0)(0,-1)(-1,-1), hi: (0,1)(1,1)(1,0)(0,0)
#endif
 uint a=uHasAttr!=0?texelFetch(tAttr,p,0).r:(d<1.0?AF_GEOM:AF_SKY); float cls=1.0;
  // Hairline between two tiles where the first sample falls through to something far behind: belongs to the surface around it, else it is lit wrongly as a dotted line.
  if((a&AF_ORTHO)==0u){ const ivec2 H[4]=ivec2[4](ivec2(1,0),ivec2(0,1),ivec2(1,1),ivec2(1,-1)); float zc=d>=1.0||(a&AF_SKY)!=0u?1e9:zl(d); for(int i=0;i<4;i++){ ivec2 q=p+H[i],r=p-H[i]; if(any(lessThan(min(q,r),ivec2(0)))||any(greaterThanEqual(max(q,r),uSize)))continue;
#if REF
      float e=texelFetch(tDepth,q,0).r,f=texelFetch(tDepth,r,0).r; if(e>=1.0||f>=1.0)continue;
#else
      float e=i==0?hi.z:i==1?hi.x:i==2?hi.y:texelFetch(tDepth,q,0).r,f=i==0?lo.x:i==1?lo.z:i==2?lo.w:texelFetch(tDepth,r,0).r; if(e>=1.0||f>=1.0||(zc<1e9&&d<=max(e,f)))continue; // depth grows with distance: nearer than one of them is no gap
#endif

      float ze=zl(e),zf=zl(f); if(zc<1.03*max(ze,zf)||abs(ze-zf)>0.04*ze)continue; if(uHasAttr!=0&&((texelFetch(tAttr,q,0).r&texelFetch(tAttr,r,0).r&AF_GEOM)==0u))continue; g=q; d=0.5*(e+f); a=uHasAttr!=0?texelFetch(tAttr,q,0).r:AF_GEOM; break; } }
  { float c=iz(d); 
#if REF
    vec4 e=vec4(iz(p-ivec2(1,0)),iz(p+ivec2(1,0)),iz(p-ivec2(0,1)),iz(p+ivec2(0,1)));
#else
    vec4 e=vec4(iz(lo.x),iz(hi.z),iz(lo.z),iz(hi.x));
#endif
    // 1/distance is straight across any plane, however steep: a bend is an outline
    imageStore(oMask,p,vec4((a&AF_ORTHO)!=0u?0.0:smoothstep(0.006,0.012,max(abs(e.x+e.y-2.0*c),abs(e.z+e.w-2.0*c))/max(max(c,1e-6),max(max(e.x,e.y),max(e.z,e.w)))))); }
  if(d>=1.0||(a&AF_GEOM)==0u||(a&(AF_ORTHO|AF_SKY|AF_EMIS))!=0u)cls=0.0; else if((a&AF_BILL)!=0u)cls=3.0; else if((a&AF_TRANS)!=0u)cls=4.0; else if((a&AF_TERRAIN)!=0u)cls=2.0;
  vec3 v=viewFromDepth(uv,d); float z=(d>=1.0||(a&(AF_SKY|AF_ORTHO))!=0u)?0.0:max(-v.z,1e-4);
  vec3 n=uHasNormal!=0?texelFetch(tNormal,g,0).xyz:vec3(0);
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
#if REF
const float uFine=4.5;
#else
uniform float uFine; // 4.5; a half size pass steps twice as far in the full distance picture, so 3.5 reads it as finely as a full size pass does
#endif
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
    imageStore(oAO,p,vec4(0,0,0,clamp(1.0-occ/float(K)*0.74,0.0,1.0))); return; }
  const int SL=2,ST=6; float vis=0.0; vec3 gi=vec3(0);
  for(int s=0;s<SL;s++){ float phi=(float(s)+n1)*PI/float(SL); vec2 dir=vec2(cos(phi),sin(phi));
    vec3 D=vec3(dir,0.0),O=D-dot(D,V)*V,A=normalize(cross(D,V)); vec3 pn=N-A*dot(N,A); float pl=length(pn); if(pl<1e-4){vis+=1.0;continue;} float gam=sign(dot(O,pn))*acos(clamp(dot(pn/pl,V),-1.0,1.0)); uint mask=0u;
    for(int side=0;side<2;side++){ float sg=side==0?1.0:-1.0;
      for(int t=0;t<ST;t++){ float e=(float(t)+n2)/float(ST); float r=max(1.3*float(t+1),rpx*e*e); vec2 q=uv+dir*sg*r*uPx; if(any(lessThan(q,vec2(0)))||any(greaterThan(q,vec2(1))))break;
        float lod=clamp(log2(r)-uFine,0.0,4.0); float sz=textureLod(tLin,q,lod).r; if(sz<=0.0)continue; vec3 S=viewFromLin(q,sz),dv=S-P; float L=length(dv); float fall=clamp(1.6-1.6*L/uRadius,0.0,1.0); if(fall<=0.0)continue;
        vec3 fd=dv/max(L,1e-5),bd=normalize(dv-V*uThick); vec2 h=acos(clamp(vec2(dot(fd,V),dot(bd,V)),-1.0,1.0)); h=clamp((sg*h-gam+PI*0.5)/PI,0.0,1.0); h=vec2(min(h.x,h.y),max(h.x,h.y));
        uint a0=uint(h.x*32.0+0.5); uint cnt=uint((h.y-h.x)*32.0*fall+0.5); uint bits=cnt>0u&&a0<32u?((cnt>=32u?0xFFFFFFFFu:((1u<<cnt)-1u))<<a0):0u; uint nb=bits&~mask; mask|=bits;
        if(nb!=0u){ vec4 sn=textureLod(tNrm,q,0.0); gi+=textureLod(tCol,q,0.0).rgb*(float(bitCount(nb))/32.0)*clamp(dot(N,fd)+0.1,0.0,1.0)*(sn.w>0.5?clamp(0.3-dot(sn.xyz,fd),0.0,1.0):0.0); } } }
    vis+=1.0-float(bitCount(mask))/32.0; }
  vis/=float(SL); imageStore(oAO,p,vec4(gi/float(SL)*2.0,clamp(vis*1.06,0.0,1.0))); }
)";
// Distance and normal at the pixels that a half size pass works on, packed together: the blur after it reads many neighbours of every pixel (a quarter of the time).
inline const char* kHalf = R"(
layout(binding=0) uniform sampler2D tLin; layout(binding=1) uniform sampler2D tNrm; layout(r32f,binding=0) uniform writeonly image2D oLin; layout(rgba16f,binding=1) uniform writeonly image2D oNrm;
void main(){ ivec2 p=ivec2(gl_GlobalInvocationID.xy); if(any(greaterThanEqual(p,uSize)))return; vec2 uv=(vec2(p)+0.5)*uPx; imageStore(oLin,p,textureLod(tLin,uv,0.0)); imageStore(oNrm,p,textureLod(tNrm,uv,0.0)); }
)";
// Separable depth/normal aware blur of AO+bleed and of the shadow term (narrower)
inline const char* kBlur = R"(
layout(binding=0) uniform sampler2D tLin; layout(binding=1) uniform sampler2D tNrm; layout(binding=2) uniform sampler2D tAO; layout(binding=3) uniform sampler2D tSh;
layout(rgba16f,binding=0) uniform writeonly image2D oAO; layout(r16f,binding=1) uniform writeonly image2D oSh; uniform ivec2 uDir; uniform int uDoAO,uDoSh;
#if !REF // tLin and tNrm have the size of this pass
void main(){ ivec2 p=ivec2(gl_GlobalInvocationID.xy); if(any(greaterThanEqual(p,uSize)))return; float z=texelFetch(tLin,p,0).r; vec4 n=texelFetch(tNrm,p,0); if(z<=0.0||n.w<0.5){ imageStore(oAO,p,vec4(0,0,0,1)); imageStore(oSh,p,vec4(1)); return; }
  vec4 a=uDoAO!=0?texelFetch(tAO,p,0):vec4(0,0,0,1); float s=texelFetch(tSh,min(p,textureSize(tSh,0)-1),0).r; vec2 uv=(vec2(p)+0.5)*uPx; float wa=1.0,ws=1.0,c0=dot(viewFromLin(uv,z),n.xyz),k=1.0/(z*0.006);
  const float A[3]=float[3](0.9417645,0.7866279,0.5827483),B[3]=float[3](0.8869204,0.6187834,0.3395955); // exp(-0.06 i i), exp(-0.12 i i)
  for(int i=-3;i<=3;i++){ if(i==0)continue; ivec2 q=clamp(p+uDir*i,ivec2(0),uSize-1); float qz=texelFetch(tLin,q,0).r; if(qz<=0.0)continue; float nn=max(dot(n.xyz,texelFetch(tNrm,q,0).xyz),0.0); nn*=nn; nn*=nn; nn*=nn;
    float pd=(dot(viewFromLin(uv+vec2(uDir*i)*uPx,qz),n.xyz)-c0)*k,w=exp(-pd*pd)*nn*A[abs(i)-1]; if(uDoAO!=0){ a+=texelFetch(tAO,q,0)*w; wa+=w; } if(uDoSh!=0){ float v=w*B[abs(i)-1]; s+=texelFetch(tSh,q,0).r*v; ws+=v; } }
  imageStore(oAO,p,a/wa); imageStore(oSh,p,vec4(s/ws)); }
#else
float p8(float x){ return pow(x,8.0); }
void main(){ ivec2 p=ivec2(gl_GlobalInvocationID.xy); if(any(greaterThanEqual(p,uSize)))return; vec2 uv=(vec2(p)+0.5)*uPx; float z=textureLod(tLin,uv,0.0).r; vec4 n=textureLod(tNrm,uv,0.0);
  vec4 a=textureLod(tAO,uv,0.0); float s=textureLod(tSh,uv,0.0).r; if(z<=0.0||n.w<0.5){ imageStore(oAO,p,vec4(0,0,0,1)); imageStore(oSh,p,vec4(1)); return; }
  vec3 P=viewFromLin(uv,z); float wa=1.0,ws=1.0;
  for(int i=-3;i<=3;i++){ if(i==0)continue; vec2 q=uv+vec2(uDir*i)*uPx; float qz=textureLod(tLin,q,0.0).r; if(qz<=0.0)continue; vec4 qn=textureLod(tNrm,q,0.0); vec3 Q=viewFromLin(q,qz);
    float pd=abs(dot(Q-P,n.xyz))/(z*0.006); float w=exp(-pd*pd)*p8(max(dot(n.xyz,qn.xyz),0.0))*exp(-float(i*i)*0.06); if(uDoAO!=0){a+=textureLod(tAO,q,0.0)*w; wa+=w;} float v=w*exp(-float(i*i)*0.12); if(uDoSh!=0){s+=textureLod(tSh,q,0.0).r*v; ws+=v;} }
  imageStore(oAO,p,a/wa); imageStore(oSh,p,vec4(s/ws)); }
#endif
)";
// Sun shadow with contact hardening. Every sample follows the plane of the receiver, so a low sun gives no acne without a large bias.
inline const char* kShadow = R"(
layout(binding=0) uniform sampler2D tLin; layout(binding=1) uniform sampler2D tNrm; layout(binding=2) uniform sampler2D tMap;
layout(r16f,binding=0) uniform writeonly image2D oSh; uniform mat4 uV2S; uniform vec3 uSun,uLX,uLY; uniform vec2 uW2T; uniform float uTexel; // light axes, uv per world unit, world size of a texel
uniform float uDepthRange,uUnit;
void main(){ ivec2 p=ivec2(gl_GlobalInvocationID.xy); if(any(greaterThanEqual(p,uSize)))return; vec2 uv=(vec2(p)+0.5)*uPx; float z=textureLod(tLin,uv,0.0).r; vec4 n=textureLod(tNrm,uv,0.0);
  if(z<=0.0||n.w<0.5){ imageStore(oSh,p,vec4(1)); return; } vec3 P=viewFromLin(uv,z); float nl=dot(n.xyz,uSun); bool flat3=n.w>2.5&&n.w<3.5;
  float att=flat3?1.0:smoothstep(-0.02,0.20,nl); if(att<=0.0){ imageStore(oSh,p,vec4(0)); return; }
  P+=n.xyz*(uTexel*1.5+uUnit*0.012)+uSun*uTexel; vec3 s=(uV2S*vec4(P,1.0)).xyz; if(any(lessThan(s.xy,vec2(0)))||any(greaterThan(s.xy,vec2(1)))||s.z>1.0){ imageStore(oSh,p,vec4(att)); return; }
  float iz=1.0/max(nl,0.12); vec2 sl=flat3?vec2(0):clamp(vec2(dot(n.xyz,uLX),dot(n.xyz,uLY))*iz,-5.0,5.0)/uDepthRange; // depth change of the receiver per world unit
  float rot=ign(vec2(p)+3.7*float(uFrame&63))*2.0*PI; vec2 ts=vec2(textureSize(tMap,0)); float bias=(uTexel*1.0+uUnit*0.006)/uDepthRange;
  float bd=0.0,bn=0.0,sr=max(uUnit*0.30,uTexel*3.0); for(int i=0;i<12;i++){ float r=sqrt((float(i)+0.5)/12.0)*sr,a=2.39996*float(i)+rot; vec2 o=vec2(cos(a),sin(a))*r; float d=textureLod(tMap,s.xy+o*uW2T,0.0).r; if(d<s.z+dot(sl,o)-bias*2.0){bd+=d-dot(sl,o);bn+=1.0;} }
  float sh=1.0; if(bn>0.0){ float gap=(s.z-bd/bn)*uDepthRange; float px=(abs(uProj[2][3])*z+uProj[3][3])/(uProj[1][1]*540.0); // world size of one pixel of a 1080 line picture
    float body=n.w<1.5?smoothstep(uUnit*0.9,uUnit*2.0,gap):0.0; int K=body>0.0?24:16; // figures under a tree: one soft shade, no hard slivers of light on the face
    float pr=max(uTexel*1.1,min(gap*0.022,px*mix(1.6,5.0,smoothstep(uUnit*2.0,uUnit*9.0,gap)))); pr=mix(pr,max(pr,px*15.0),body); sh=0.0; bool umbra=bn>11.5&&pr<sr*0.8;
    for(int i=0;i<K&&!umbra;i++){ float r=sqrt((float(i)+0.5)/float(K))*pr,a=2.39996*float(i)+rot; vec2 o=vec2(cos(a),sin(a))*r; vec2 q=(s.xy+o*uW2T)*ts-0.5; vec2 f=fract(q); vec4 g=textureGather(tMap,(floor(q)+1.0)/ts); vec4 c=step(vec4(s.z+dot(sl,o)-bias),g); sh+=mix(mix(c.w,c.z,f.x),mix(c.x,c.y,f.x),f.y); } sh/=float(K); sh=mix(sh,smoothstep(0.28,0.92,sh),body); }
  float edge=min(min(s.x,s.y),min(1.0-s.x,1.0-s.y)); sh=mix(1.0,sh,smoothstep(0.0,0.03,edge)); imageStore(oSh,p,vec4(min(sh,att))); }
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
layout(rgba16f,binding=0) uniform writeonly image2D o; uniform float uAO,uShadow,uShade,uRim,uDistS,uDistR,uUnit; uniform vec3 uSun,uUp; uniform mat4 uV2D; uniform int uDebug,uHasAttr,uHalf; uniform vec3 uAmb,uGain,uWarm; uniform float uFloor,uDeep,uFar;
// Bare stone: distance in the picture from here up to the top edge, as a share of `h` (1 = far below it). Exact edge by bisection, so no steps.
bool behind(vec2 q,vec3 P,vec3 N,float z,float t,float flt){ float d=textureLod(tLin,q,0.0).r; if(d<=0.0)return true; float zp=z; if(flt>0.5){ float a=dot(viewFromLin(q,z),N),b=dot(P,N); zp=a*b>0.0?z*min(b/a,20.0):1e9; } return d>zp+uUnit*0.45*(1.0+t)+0.6*max(zp-z,0.0); } // a level top is followed along its own plane
float topEdge(vec2 uv,vec3 P,vec3 N,float z,float h,float flt){ vec2 e=uvFromView(P+uUp*h)-uv; float a=0.0,b=2.0; for(int i=1;i<=8;i++){ float t=float(i)*0.125; if(behind(uv+e*t,P,N,z,t,flt)){ b=t; break; } a=t; } if(b>1.0)return 1.0; for(int i=0;i<5;i++){ float t=(a+b)*0.5; if(behind(uv+e*t,P,N,z,t,flt))b=t; else a=t; } return b; }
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
  // Sun and sky light. Flat lit ground stays at exactly 1, so the game's own colours are kept; sides that face the sun go above, the others down to the cool sky light.
  const float W=0.45; float obj=n.w<1.5?1.0:n.w>3.5?0.35:n.w<2.5?0.75:0.0; float up=dot(n.xyz,uUp),nl=dot(n.xyz,uSun),g=(max(uUp.x*uSun.x+uUp.y*uSun.y+uUp.z*uSun.z,0.05)+W)/(1.0+W);
  // Water is ground with a strong blue: its surface is level whatever the bed below looks like, so it gets shadows but no slope shading or rim (no hard light edges on a river).
  float wat=0.0; if(n.w>1.5&&n.w<2.5&&c.b>max(c.r,c.g)){ vec3 m=c.rgb; for(int i=0;i<8;i++){ float a=2.39996*float(i); m+=texelFetch(tCol,clamp(p+ivec2(vec2(cos(a),sin(a))*(4.0+float(i)*1.7)*float(uSize.y)/1080.0),ivec2(0),uSize-1),0).rgb; } float hi=max(m.r,max(m.g,m.b)); wat=m.b>=hi?smoothstep(0.50,0.62,(hi-min(m.r,min(m.g,m.b)))/max(hi,0.05)):0.0; obj*=1.0-wat; }
  float mxc=max(c.r,max(c.g,c.b)),flt=smoothstep(0.88,0.97,up),stone=n.w>1.5&&n.w<2.5?(1.0-smoothstep(mix(0.26,0.20,flt),mix(0.42,0.32,flt),(mxc-min(c.r,min(c.g,c.b)))/max(mxc,0.05)))*smoothstep(0.12,0.3,mxc)*uShade*(1.0-wat):0.0,te=1.0,st0=0.0;
  if(stone>0.0){ te=topEdge(uv,P,n.xyz,z,uUnit*mix(0.8,1.2,flt),flt); st0=smoothstep(0.02,0.2,stone); stone*=1.0-flt*max(smoothstep(0.7,1.0,te),smoothstep(uUnit*7.0,uUnit*8.3,z)); } // the level top of a stone, but not level ground
  float up1=up; if(stone>0.0){ ivec2 m=uSize-1; vec4 e=vec4(texelFetch(tLin,max(p-ivec2(1,0),ivec2(0)),0).r,texelFetch(tLin,min(p+ivec2(1,0),m),0).r,texelFetch(tLin,max(p-ivec2(0,1),ivec2(0)),0).r,texelFetch(tLin,min(p+ivec2(0,1),m),0).r); // real planes of the stone, crisp borders between them
    vec3 dx=abs(e.y-z)<abs(e.x-z)?viewFromLin(uv+vec2(uPx.x,0),e.y)-P:P-viewFromLin(uv-vec2(uPx.x,0),e.x),dy=abs(e.w-z)<abs(e.z-z)?viewFromLin(uv+vec2(0,uPx.y),e.w)-P:P-viewFromLin(uv-vec2(0,uPx.y),e.z),f=cross(dx,dy); f=dot(f,f)>0.0?normalize(f):n.xyz; if(dot(f,P)>0.0)f=-f;
    if(dot(f,n.xyz)>0.3){ f=normalize(mix(n.xyz,f,0.85*stone*(1.0-flt))); nl=dot(f,uSun); up1=dot(f,uUp); } }
  float x=mix(1.0,clamp((nl+W)/(1.0+W),0.0,1.0)/g*(1.25-0.25*smoothstep(0.55,0.92,up1)),uShade*obj); x*=mix(1.0,clamp(0.35+0.62*x,0.0,1.0),stone); float vs=mix(1.0,sh,uShadow); vec3 A=uAmb; float hemi=mix(1.0,0.76+0.24*clamp(up*0.5+0.5,0.0,1.0),uShade*obj);
  vec3 S=A*hemi+(1.0-A)*x*vs; vec3 r=c.rgb*mix(sqrt(L),L,0.55)+c.rgb*bleed; r=r*min(S,vec3(1))+r*max(S-1.0,vec3(0))*vec3(1.16,1.04,0.86)*(1.0-0.30*clamp(r,0.0,1.0)); float rim=0.0;
  if(uShade>0.0){ float l=luma(r); r*=mix(1.0,pow(clamp(l/0.34,0.02,1.0),uDeep),uShade); } // deeper dark tones, lit colours unchanged
  if(stone>0.0){ float l=luma(r),t=max(1.0-smoothstep(0.0,0.8,te),0.9*smoothstep(0.35,0.75,up))*(0.4+0.6*uFar); r=mix(r,mix(r*vec3(0.84,0.84,0.90),vec3(0.93,0.93,1.85)*mix(0.10,l*0.62,0.8),t*0.85),stone); l=luma(r); r*=1.0+stone*(0.03-0.075*smoothstep(0.42,0.53,l)+0.095*smoothstep(0.54,0.62,l)); r*=1.0-0.30*uFar*stone*smoothstep(uUnit*8.0,uUnit*17.0,z); }
  if(st0>0.0&&te<1.0){ vec2 e=(uvFromView(P+uUp*uUnit*mix(0.8,1.2,flt))-uv)*vec2(uSize); float w=te*length(e)*1080.0/float(uSize.y); if(w<3.4&&textureLod(tLin,uv+(e*te+normalize(e)*4.0)*uPx,0.0).r>0.0)r=mix(r,max(r,mix(r*1.25,vec3(0.59,0.61,0.80),uFar)),0.8*st0*(1.0-smoothstep(1.6,3.4,w))); } // thin light edge along the top
  { float l0=luma(c.rgb)+0.004,q=(luma(r)+0.004)/l0,f=uFloor*mix(1.0,0.75,stone); r*=0.5*(q+f+sqrt((q-f)*(q-f)+0.003))/max(q,0.02); } // shadow, occlusion and the dark side never add up to mud
  if(n.w>1.5&&n.w<2.5&&abs(up)>0.2){ float k=uFar*uShade*(1.0-stone)*smoothstep(uUnit*8.5,uUnit*12.0,z); r+=vec3(0.176,0.149,0.188)*k*clamp(1.0-luma(r)/0.155,0.0,1.0); } // far ground at night does not sink into a black strip
  { vec3 g1=mix(vec3(1),uGain,uShade); r=g1*r/(1.0+(g1-1.0)*min(r*r,1.0)); } // daylight: lifts the middle tones, white stays white
  { float w=uShade*clamp(sh,0.0,1.0)*(n.w>1.5&&n.w<2.5?(1.0-stone)*(1.0-wat):mix(0.35,1.0,smoothstep(0.40,0.70,up)))*(1.0-smoothstep(0.80,1.0,max(r.r,max(r.g,r.b)))); vec3 t=r*uWarm; float gr=(uWarm.r-1.0)*max(r.g-max(r.r,r.b),0.0); t.r+=2.6*gr; t.b-=1.2*gr; r=mix(r,t,w); } // daylight is warm: sand and grass in the sun go to yellow, shadows stay cool
  if((texelFetch(tAttr,p,0).r&128u)!=0u&&uHasAttr!=0){ float g=mix(0.52,1.0,smoothstep(-0.45,0.80,dot(n.xyz,uSun))); r*=mix(vec3(1),vec3(0.86,0.90,0.98)*0.84*g,uFar*uShade); } // snow caps on trees belong to the night as well
  if(uRim>0.0&&n.w<2.5&&(n.w<1.5||up<0.72)&&wat<1.0){ // stones and walls count as terrain, only the ground itself gets none
     // Soft cool falloff on the side away from the light only; made of the smoothed normals, so there is no band and no hard outer edge.
     vec3 V=normalize(-P),bl=normalize(uUp*dot(uSun,uUp)-uSun+uUp*1e-3); float fr=clamp(1.0-dot(n.xyz,V),0.0,0.92),side=smoothstep(0.0,0.6,dot(n.xyz,bl)); rim=side*(1.0-smoothstep(0.75,0.95,up))*((1.2*pow(fr,3.5))*(0.32+0.7*luma(c.rgb))+0.22*(0.10+luma(c.rgb))); r+=(1.0-wat)*uRim*rim*vec3(0.66,0.64,0.92)*(1.0-smoothstep(0.7,0.93,up)*smoothstep(uUnit*7.0,uUnit*13.0,z)); }
  if(uFar*uShade>0.0){ float l=luma(r),k=l>0.725?0.725+0.118*(1.0-exp((0.725-l)/0.118)):l; vec3 q=r*(k/max(l,1e-3)); float m=max(q.r,max(q.g,q.b)); if(m>0.90){ float e=0.90+0.06*(1.0-exp((0.90-m)/0.06)); q=k+(q-k)*clamp((e-k)/max(m-k,1e-3),0.0,1.0); } r=mix(r,q,uFar*uShade); } // night: lit skin and white cloth roll off softly (from 185, never above 215) and no channel burns out
  if(uDebug==1)r=vec3(vis); else if(uDebug==2)r=vec3(sh); else if(uDebug==3)r=vec3(rim); else if(uDebug==4)r=vec3(1.0-da); else if(uDebug==5)r=n.xyz*0.5+0.5;
  imageStore(o,p,vec4(r,c.a)); }
)";
// Outlines: tCol and tLit hold one surface of the pixel, pure and lit. The rest of the pixel (tFar, share in its alpha) takes the light of the nearest pixel
// that shows the same surface (found by distance), and both are mixed by their real share of the samples, after the light, so no pixel gets the light of the other side.
inline const char* kEdge = R"(
layout(binding=0) uniform sampler2D tCol; layout(binding=1) uniform sampler2D tLit; layout(binding=2) uniform sampler2D tLin; layout(binding=3) uniform sampler2D tNrm; layout(binding=4) uniform sampler2D tFar; layout(binding=5) uniform sampler2D tFarZ; layout(rgba16f,binding=0) uniform writeonly image2D o; uniform int uHasFar;
void main(){ ivec2 p=ivec2(gl_GlobalInvocationID.xy); if(any(greaterThanEqual(p,uSize)))return; vec4 L=texelFetch(tLit,p,0); float z=texelFetch(tLin,p,0).r; ivec2 m=uSize-1; float bd=0.0; const ivec2 D[4]=ivec2[4](ivec2(1,0),ivec2(-1,0),ivec2(0,1),ivec2(0,-1));
  for(int i=0;i<4;i++){ float q=texelFetch(tLin,clamp(p+D[i],ivec2(0),m),0).r; float e=(q>0.0)!=(z>0.0)?1e3:z<=0.0?0.0:abs(q-z)/min(q,z); bd=max(bd,e); }
  if(L.a<0.999&&z>0.0)for(int i=0;i<4;i+=2){ ivec2 q=clamp(p+D[i],ivec2(0),m),r=clamp(p-D[i],ivec2(0),m); vec2 e=vec2(texelFetch(tLin,q,0).r,texelFetch(tLin,r,0).r); if(min(e.x,e.y)>0.0&&abs(e.x-e.y)<0.04*z&&abs(e.x-z)<0.04*z&&min(texelFetch(tLit,q,0).a,texelFetch(tLit,r,0).a)>0.999)L.a=1.0; } // no sky through a hairline between ground tiles
  if(bd<0.015&&z>0.0){ vec4 n=texelFetch(tNrm,p,0); float w=1.0; vec3 t=vec3(0); 
#if REF
    for(int i=0;i<4;i++){ ivec2 k=clamp(p+D[i],ivec2(0),m); vec4 q=texelFetch(tNrm,k,0); w=min(w,dot(q.xyz,n.xyz)); t+=texelFetch(tLit,k,0).rgb; }
#else
    if(n.w>0.5){ for(int i=0;i<4;i++)w=min(w,dot(texelFetch(tNrm,clamp(p+D[i],ivec2(0),m),0).xyz,n.xyz)); if(w<0.94)for(int i=0;i<4;i++)t+=texelFetch(tLit,clamp(p+D[i],ivec2(0),m),0).rgb; }
#endif
    if(n.w>0.5&&w<0.94)L.rgb=mix(L.rgb,t*0.25,0.7*smoothstep(0.94,0.85,w)); } // creases
  vec4 f=uHasFar!=0?texelFetch(tFar,p,0):vec4(0); if(f.a<0.003){ imageStore(o,p,L); return; }
  float zb=texelFetch(tFarZ,p,0).r; vec3 g=vec3(1); if(zb>0.0){ float best=1e9; bool sky=false; ivec2 b=p; for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++){ ivec2 q=clamp(p+ivec2(i,j),ivec2(0),m); float k=texelFetch(tLin,q,0).r; if(k<=0.0){sky=true;continue;} float e=abs(k-zb)/zb+0.001*float(i*i+j*j); if(e<best){best=e;b=q;} }
    if(best<0.05||!sky)g=clamp((texelFetch(tLit,b,0).rgb+0.012)/(texelFetch(tCol,b,0).rgb+0.012),0.0,4.0); }
  imageStore(o,p,vec4(mix(L.rgb,f.rgb*g,f.a),L.a)); }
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
  float z=texelFetch(tLin,p,0).r; ivec2 bp=p; float bz=z>0.0?z:1e9;
#if REF
  for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++){ if(i==0&&j==0)continue; ivec2 q=clamp(p+ivec2(i,j),ivec2(0),uSize-1); float k=texelFetch(tLin,q,0).r; if(k>0.0&&k<bz*0.98){bz=k;bp=q;} }
#else
  vec4 lo=textureGather(tLin,vec2(p)*uPx),hi=textureGather(tLin,vec2(p+1)*uPx); float K[8]=float[8](lo.w,lo.z,texelFetch(tLin,clamp(p+ivec2(1,-1),ivec2(0),uSize-1),0).r,lo.x,hi.z,texelFetch(tLin,clamp(p+ivec2(-1,1),ivec2(0),uSize-1),0).r,hi.x,hi.y);
  for(int s=0;s<8;s++){ float k=K[s]; if(k>0.0&&k<bz*0.98){ int e=s<4?s:s+1; bz=k; bp=clamp(p+ivec2(e%3-1,e/3-1),ivec2(0),uSize-1); } }
#endif
 
  vec2 mv=uHasMotion!=0?texelFetch(tMotion,bp,0).xy:vec2(0); vec2 uv=(vec2(p)+0.5)*uPx,h=uv-mv; if(any(lessThan(h,vec2(0)))||any(greaterThan(h,vec2(1)))){ imageStore(o,p,c); return; }
  uint aid=uHasAttr!=0?texelFetch(tAttr,bp,0).r:0u; bool ok=false; ivec2 hp=ivec2(h*vec2(uSize));
#if !REF
  { uint hi=texelFetch(tHId,hp=clamp(hp,ivec2(0),uSize-1),0).r; float hz=texelFetch(tHLin,hp,0).r; ok=(hi&AF_ORTHO)==0u&&(uHasAttr==0||(hi>>8)==(aid>>8))&&(bz>1e8||abs(hz-bz)<bz*0.12); }
#endif
  for(int j=-1;j<=1&&!ok;j++)for(int i=-1;i<=1;i++){ ivec2 q=clamp(hp+ivec2(i,j),ivec2(0),uSize-1); uint hi=texelFetch(tHId,q,0).r; float hz=texelFetch(tHLin,q,0).r; if((hi&AF_ORTHO)==0u&&(uHasAttr==0||(hi>>8)==(aid>>8))&&(bz>1e8||abs(hz-bz)<bz*0.12))ok=true; }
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
// Depth blur. 1: what the picture is focused on (distance of its middle) and how deep it reaches, both follow slowly. 2: half size, colour + signed blur (+ behind). 3: gather. 4: joined with the sharp picture.
inline const char* kFocus = R"(
layout(binding=0) uniform sampler2D tLin; layout(rgba32f,binding=0) uniform image2D o; uniform int uReset; uniform float uFigure; // distance of the player's figure, 0 = not known
void sortTo(inout float v[63],int n){ for(int i=1;i<n;i++){ float x=v[i]; int j=i-1; while(j>=0&&v[j]>x){ v[j+1]=v[j]; j--; } v[j+1]=x; } }
void main(){ if(gl_GlobalInvocationID.xy!=uvec2(0))return; float v[63]; int n=0; vec4 old=imageLoad(o,ivec2(0));
  for(int j=0;j<7;j++)for(int i=0;i<9;i++){ float z=texelFetch(tLin,ivec2((vec2(0.40,0.30)+vec2(i,j)/vec2(8,6)*vec2(0.20,0.17))*vec2(uSize)),0).r; if(z>0.0)v[n++]=z; } if(n<8){ if(uReset!=0||old.w!=1.0)imageStore(o,ivec2(0),vec4(0)); return; } sortTo(v,n); float f=uFigure>0.0?uFigure:v[n/2];
  n=0; for(int j=0;j<7;j++)for(int i=0;i<9;i++){ float z=texelFetch(tLin,ivec2((vec2(i,j)+0.5)/vec2(9,7)*vec2(uSize)),0).r; if(z>0.0)v[n++]=z; } if(n==0)return; sortTo(v,n); float a=clamp(f-v[n/20],0.2*f,0.5*f),b=clamp(v[n-1-n/20]-f,0.14*f,0.8*f);
  vec4 t=vec4(f,a,b,1); bool fresh=uReset!=0||old.w!=1.0||abs(old.x-f)>0.6*f; imageStore(o,ivec2(0),fresh?t:mix(old,t,0.07)); }
)";
#define DUO_COC "layout(binding=2) uniform usampler2D tAttr; layout(binding=3) uniform sampler2D tFocus; uniform int uHasAttr; uniform float uRange; float coc(ivec2 p,float z){ if(uHasAttr!=0&&(texelFetch(tAttr,p,0).r&AF_ORTHO)!=0u)return 0.0; vec4 f=texelFetch(tFocus,ivec2(0),0); if(f.w!=1.0)return 0.0; if(z<=0.0)return 1.0; float d=z-f.x; float k=abs(d)/(d<0.0?f.y:f.z); k=clamp((k-uRange)/max(1.0-uRange,0.05),0.0,1.0); return d<0.0?-k:k; }\n"
inline const char* kDofPre = DUO_COC R"(
layout(binding=0) uniform sampler2D tS; layout(binding=1) uniform sampler2D tLin; layout(rgba16f,binding=0) uniform writeonly image2D o;
void main(){ ivec2 p=ivec2(gl_GlobalInvocationID.xy); if(any(greaterThanEqual(p,uSize)))return; ivec2 z=textureSize(tS,0)-1; vec3 c=vec3(0); float w=0.0,m=0.0; for(int k=0;k<4;k++){ ivec2 q=min(p*2+ivec2(k&1,k>>1),z); float s=coc(q,texelFetch(tLin,q,0).r); vec4 C=texelFetch(tS,q,0); float g=(abs(s)+0.002)*(C.a>0.0?1.0:0.02); c+=min(C.rgb,vec3(3.0))*g; w+=g; if(abs(s)>abs(m))m=s; } imageStore(o,p,vec4(c/w,m)); }
)";
inline const char* kDofBlur = R"(
layout(binding=0) uniform sampler2D tS; layout(rgba16f,binding=0) uniform writeonly image2D o; uniform float uRadius; const int N=56;
void main(){ ivec2 p=ivec2(gl_GlobalInvocationID.xy); if(any(greaterThanEqual(p,uSize)))return; vec2 uv=(vec2(p)+0.5)*uPx; vec4 C=texelFetch(tS,p,0); float me=abs(C.a)*uRadius; vec3 sum=C.rgb*(0.01+min(me,1.0)); float w=0.01+min(me,1.0),near=C.a<0.0?min(me,1.0):0.0;
  for(int i=0;i<N;i++){ float r=uRadius*sqrt((float(i)+0.5)/float(N)),a=float(i)*2.39996323; vec4 s=textureLod(tS,uv+vec2(cos(a),sin(a))*r*uPx,0.0); float z=abs(s.a)*uRadius; if(s.a>C.a)z=min(z,me*1.6+(me<0.5?0.0:1.0)); // what lies behind never runs over what is sharp in front
    float k=smoothstep(r-1.0,r+1.0,z); if(C.a==0.0||me<0.5)k=max(k,abs(s.a)*0.004); float h=1.0+2.5*max(0.0,luma(s.rgb)-0.75); sum+=s.rgb*k*h; w+=k*h; if(s.a<0.0)near+=k*min(uRadius*uRadius/max(z*z,1.0),float(N))/float(N); }
  imageStore(o,p,vec4(sum/w,clamp(near,0.0,1.0))); }
)";
inline const char* kDofJoin = DUO_COC R"(
layout(binding=0) uniform sampler2D tS; layout(binding=1) uniform sampler2D tLin; layout(binding=4) uniform sampler2D tB; layout(rgba16f,binding=0) uniform writeonly image2D o; uniform float uRadius;
void main(){ ivec2 p=ivec2(gl_GlobalInvocationID.xy); if(any(greaterThanEqual(p,uSize)))return; vec4 C=texelFetch(tS,p,0); vec4 b=textureLod(tB,(vec2(p)+0.5)*uPx,0.0); float s=abs(coc(p,texelFetch(tLin,p,0).r))*uRadius; bool flat2=uHasAttr!=0&&(texelFetch(tAttr,p,0).r&AF_ORTHO)!=0u; float a=flat2?0.0:max(smoothstep(0.25,1.5,s),b.a); imageStore(o,p,vec4(mix(C.rgb,b.rgb,a),C.a)); }
)";
inline const char* kGrade = R"(
layout(binding=0) uniform sampler2D tS; layout(binding=1) uniform sampler2D tBloom; layout(rgba16f,binding=0) uniform writeonly image2D o; uniform float uExposure,uContrast,uSat,uBloom,uVig,uSharp,uWarm; layout(binding=2) uniform usampler2D tAttr; uniform int uHasAttr;
vec3 F(ivec2 p){ return texelFetch(tS,clamp(p,ivec2(0),uSize-1),0).rgb; }
void main(){ ivec2 p=ivec2(gl_GlobalInvocationID.xy); if(any(greaterThanEqual(p,uSize)))return; vec4 C=texelFetch(tS,p,0); vec3 c=C.rgb; vec2 uv=(vec2(p)+0.5)*uPx;
  if(uSharp>0.0){ vec3 a=F(p+ivec2(0,1)),b=F(p-ivec2(0,1)),d=F(p+ivec2(1,0)),e=F(p-ivec2(1,0)); vec3 mn=min(c,min(min(a,b),min(d,e))),mx=max(c,max(max(a,b),max(d,e))); vec3 amp=sqrt(clamp(min(mn,1.0-min(mx,1.0))/max(mx,1e-3),0.0,1.0)); vec3 w=-amp*mix(0.08,0.2,min(uSharp,1.0))*min(uSharp*4.0,1.0); c=clamp((c+(a+b+d+e)*w)/(1.0+4.0*w),0.0,2.0); }
  if(uBloom>0.0&&(uHasAttr==0||(texelFetch(tAttr,p,0).r&AF_ORTHO)==0u)){ vec3 b=textureLod(tBloom,uv,0.0).rgb*uBloom*0.55; c=c+b*(1.0-clamp(c,0.0,1.0)*0.6); }
  if(uExposure!=1.0)c*=uExposure; if(uContrast!=1.0)c=max((c-0.5)*uContrast+0.5,0.0); if(uSat!=1.0)c=max(mix(vec3(luma(c)),c,uSat),0.0);
  if(uWarm!=0.0){ float l=clamp(luma(c),0.0,1.0); vec3 hi=uWarm>0.0?vec3(1.13,1.0,0.78):vec3(0.70,0.92,1.24),lo=uWarm>0.0?vec3(0.93,0.97,1.10):vec3(0.72,0.90,1.26); c*=mix(vec3(1),mix(lo,hi,smoothstep(0.05,0.65,l)),abs(uWarm)); }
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
