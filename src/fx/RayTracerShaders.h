// GLSL of RayTracer, placed after fxsh::kCommon. OWNER: fx. Every loop has a fixed bound; a pixel traces at most 5 rays of at most 128 steps.
#pragma once
namespace duo::fxsh {
inline const char* kRtTile = R"(
uniform ivec2 uTile;
#define PIXEL ivec2 p=ivec2(gl_GlobalInvocationID.xy)+uTile; if(any(greaterThanEqual(p,uSize)))return; vec2 uv=(vec2(p)+0.5)*uPx
)";
// Same traversal as rt::Bvh::trace on the CPU, plus cut-out textures and the self test.
inline const char* kRtScene = R"(
layout(std430,binding=4) readonly buffer BNode{ ivec4 N[]; }; layout(std430,binding=5) readonly buffer BTri{ ivec4 T[]; }; layout(std430,binding=6) readonly buffer BAtt{ uvec4 A[]; }; layout(std430,binding=7) readonly buffer BMat{ uvec4 M[]; }; layout(std430,binding=8) readonly buffer BTex{ uint X[]; };
uniform mat4 uToScene; uniform int uNodes; uniform vec3 uSun,uUp; uniform float uUnit,uSoft; uniform uint uSeed;
struct Hit{ float t; int tri; vec2 b; };
vec3 toScene(vec3 v){ return (uToScene*vec4(v,1.0)).xyz; } vec3 dirScene(vec3 v){ return mat3(uToScene)*v; }
vec4 rgba8(uint c){ return vec4(c&255u,c>>8&255u,c>>16&255u,c>>24)/255.0; }
int wrapT(int x,int n,bool rep,bool flip){ if(!rep)return clamp(x,0,n-1); if(flip){ int k=x%(2*n); if(k<0)k+=2*n; return k<n?k:2*n-1-k; } int k=x%n; return k<0?k+n:k; }
vec4 texel(int i,vec2 b){ uint w=uint(T[i*3].w); uvec4 m=M[w&0xFFFFu]; if(m.y==0u||(w&(1u<<21))!=0u)return rgba8(m.z); ivec2 s=ivec2(m.y&0xFFFFu,m.y>>16); vec4 a=uintBitsToFloat(A[i*3]); vec2 c=uintBitsToFloat(A[i*3+1].xy); vec2 q=a.xy*(1.0-b.x-b.y)+a.zw*b.x+c*b.y;
  ivec2 k=ivec2(floor(clamp(q,-64.0,64.0)*vec2(s))); k=ivec2(wrapT(k.x,s.x,(w>>16&1u)!=0u,(w>>18&1u)!=0u),wrapT(k.y,s.y,(w>>17&1u)!=0u,(w>>19&1u)!=0u)); return rgba8(X[m.x+uint(k.y*s.x+k.x)]); }
vec3 hitColour(Hit h){ uvec4 c1=A[h.tri*3+1],c2=A[h.tri*3+2]; return texel(h.tri,h.b).rgb*(rgba8(c1.z).rgb*(1.0-h.b.x-h.b.y)+rgba8(c1.w).rgb*h.b.x+rgba8(c2.x).rgb*h.b.y); }
vec3 hitNormal(int i,vec3 d){ vec3 n=cross(intBitsToFloat(T[i*3+1].xyz),intBitsToFloat(T[i*3+2].xyz)); n/=max(length(n),1e-20); return dot(n,d)>0.0?-n:n; }
float slab(ivec3 lo,ivec3 hi,vec3 o,vec3 inv,float tm){ vec3 a=(intBitsToFloat(lo)-o)*inv,b=(intBitsToFloat(hi)-o)*inv,x=min(a,b),y=max(a,b); float t0=max(max(x.x,x.y),max(x.z,0.0)),t1=min(min(y.x,y.y),min(y.z,tm)); return t0<=t1?t0:-1.0; }
// anyHit: shadow rays; skips what the game marks as casting none. self/selfT: a surface is not hidden by the rougher version of itself in the tree.
Hit trace(vec3 o,vec3 d,float tmax,bool anyHit,uint self,float selfT){ Hit h=Hit(tmax,-1,vec2(0)); if(uNodes==0)return h; vec3 inv=1.0/mix(d,vec3(1e-9),lessThan(abs(d),vec3(1e-9))); int st[32]; int sp=0,cur=0;
  for(int s=0;s<128;s++){
    if(cur<0){ int r=~cur,f=r>>3,c=min(r&7,4); for(int i=f;i<f+c;i++){ ivec4 a=T[i*3],b=T[i*3+1]; vec3 e1=intBitsToFloat(b.xyz),e2=intBitsToFloat(T[i*3+2].xyz),q=cross(d,e2); float det=dot(e1,q); if(abs(det)<1e-12)continue; float k=1.0/det; vec3 v=o-intBitsToFloat(a.xyz); float x=dot(v,q)*k; if(x<0.0||x>1.0)continue; vec3 w=cross(v,e1); float y=dot(d,w)*k; if(y<0.0||x+y>1.0)continue; float t=dot(e2,w)*k; if(t<=0.0||t>=h.t)continue;
        uint m=uint(a.w); if(uint(b.w)==self&&t<((m&(1u<<21))!=0u?max(selfT,uUnit*0.6):selfT))continue; if(anyHit&&(m&(1u<<22))!=0u)continue; if((m&(1u<<20))!=0u&&texel(i,vec2(x,y)).a<0.5)continue; h.t=t;h.tri=i;h.b=vec2(x,y); if(anyHit)return h; }
      if(sp==0)return h; cur=st[--sp]; continue; }
    ivec4 n0=N[cur*4],n1=N[cur*4+1],n2=N[cur*4+2],n3=N[cur*4+3]; float a=slab(n0.xyz,n1.xyz,o,inv,h.t),b=slab(n2.xyz,n3.xyz,o,inv,h.t);
    if(a>=0.0&&b>=0.0){ bool sw=b<a; if(sp<32)st[sp++]=sw?n0.w:n1.w; cur=sw?n1.w:n0.w; } else if(a>=0.0)cur=n0.w; else if(b>=0.0)cur=n1.w; else { if(sp==0)return h; cur=st[--sp]; } }
  return h; }
vec2 noise2(ivec2 p,uint k){ return fract(vec2(ign(vec2(p)+float(k)*17.13),ign(vec2(p.yx)+31.7+float(k)*11.31))+vec2(0.61803399,0.75487767)*float(uSeed&1023u)); }
void axes(vec3 n,out vec3 x,out vec3 y){ x=normalize(abs(n.z)<0.9?cross(n,vec3(0,0,1)):cross(n,vec3(1,0,0))); y=cross(n,x); }
vec3 cone(vec3 d,float r,vec2 u){ vec3 x,y; axes(d,x,y); float a=u.y*2.0*PI,k=sqrt(u.x)*r; return normalize(d+x*cos(a)*k+y*sin(a)*k); }
)";
// One sun ray; from level 2 one bounce ray (cosine weighted) and a sun ray from the place it meets
inline const char* kRtLight = R"(
layout(binding=0) uniform sampler2D tLin; layout(binding=1) uniform sampler2D tNrm; layout(binding=2) uniform usampler2D tAttr; layout(rgba16f,binding=0) uniform writeonly image2D oA; layout(rgba16f,binding=1) uniform writeonly image2D oS; uniform int uLevel; uniform float uRadius;
void main(){ PIXEL; float z=textureLod(tLin,uv,0.0).r; vec4 n=textureLod(tNrm,uv,0.0); if(z<=0.0||n.w<0.5){ imageStore(oA,p,vec4(0,0,0,1)); imageStore(oS,p,vec4(1,0,0,0)); return; }
  bool bill=n.w>2.5&&n.w<3.5; uint self=textureLod(tAttr,uv,0.0).r>>8; float selfT=bill?uUnit:n.w<1.5?uUnit*0.18:0.0; vec3 sun=dirScene(uSun); vec3 P=viewFromLin(uv,z)+n.xyz*(uUnit*0.02+z*0.002),O=toScene(P); float nl=dot(n.xyz,uSun),att=bill?1.0:smoothstep(-0.02,0.20,nl);
  float far=smoothstep(24.0,29.0,z/uUnit); /* as far as the shadow map reaches: a painted distance (the view out of the taxi) catches no shadow */ if(att>0.0&&far<1.0&&trace(O,cone(sun,uSoft,noise2(p,0u)),uUnit*30.0,true,self,selfT).tri>=0)att=far; vec4 a=vec4(0,0,0,1);
  if(uLevel>1){ vec2 u=noise2(p,1u); vec3 x,y; axes(n.xyz,x,y); float r=sqrt(u.x),f=u.y*2.0*PI; vec3 d=normalize(x*cos(f)*r+y*sin(f)*r+n.xyz*sqrt(max(1.0-u.x,0.001))); vec3 D=dirScene(d); Hit h=trace(O,D,uRadius,false,self,selfT);
    if(h.tri>=0){ float o=1.0-h.t/uRadius; vec3 hn=hitNormal(h.tri,D),c=hitColour(h); c*=c; float l=max(dot(hn,sun),0.0); if(l>0.0&&trace(O+D*h.t+hn*uUnit*0.03,sun,uUnit*40.0,true,0xFFFFFFFFu,0.0).tri>=0)l=0.0; a=vec4(c*(0.45+1.3*l)*o,1.0-o); }
    // the leaves of a crown are missing in its simplified version: the first bit of the way is also looked up in the picture
    if(!bill&&(h.tri<0||h.t>uUnit*0.6))for(int i=1;i<=6;i++){ float k=float(i)/6.0; vec3 Q=P+d*(uUnit*0.6*k*k); if(Q.z>-1e-3)break; vec2 q=uvFromView(Q); if(any(lessThan(q,vec2(0.0)))||any(greaterThan(q,vec2(1.0))))break; float y=textureLod(tLin,q,0.0).r,b=-Q.z-y; if(y>0.0&&b>uUnit*0.02&&b<uUnit*0.5){ a=vec4(a.rgb*0.15,min(a.a,0.05+0.5*k)); break; } } }
  imageStore(oA,p,a); imageStore(oS,p,vec4(att,0,0,0)); }
)";
// History: s = shadow, distance, number of frames in it
inline const char* kRtAcc = R"(
layout(binding=0) uniform sampler2D tLin; layout(binding=1) uniform sampler2D tMotion; layout(binding=2) uniform sampler2D tA; layout(binding=3) uniform sampler2D tS; layout(binding=4) uniform sampler2D tHA; layout(binding=5) uniform sampler2D tHS;
layout(rgba16f,binding=0) uniform writeonly image2D oA; layout(rgba16f,binding=1) uniform writeonly image2D oS; uniform int uReset,uStill,uHasMotion; uniform float uMax;
void main(){ PIXEL; float z=textureLod(tLin,uv,0.0).r; vec4 a=texelFetch(tA,p,0); float s=texelFetch(tS,p,0).r,n=1.0; if(z>0.0&&uReset==0){ vec2 h=(uv-(uHasMotion!=0&&uStill==0?textureLod(tMotion,uv,0.0).xy:vec2(0)))*vec2(uSize)-0.5; ivec2 b=ivec2(floor(h)); vec2 f=h-vec2(b); if(uStill!=0){b=p;f=vec2(0);} vec4 ha=vec4(0); vec3 hs=vec3(0); float w=0.0;
    for(int i=0;i<4;i++){ ivec2 k=ivec2(i&1,i>>1),q=b+k; if(any(lessThan(q,ivec2(0)))||any(greaterThanEqual(q,uSize)))continue; vec3 e=texelFetch(tHS,q,0).rgb; vec2 g=mix(1.0-f,f,vec2(k)); float v=g.x*g.y; if(v<=0.0||e.z<0.5||abs(e.y-z)>z*0.05)continue; ha+=texelFetch(tHA,q,0)*v; hs+=e*v; w+=v; }
    if(w>0.05){ ha/=w; hs/=w; n=min(hs.z+1.0,uMax);
      if(uStill==0){ vec4 m=vec4(0),m2=vec4(0); float t=0.0,t2=0.0,c=0.0; for(int j=-2;j<=2;j++)for(int i=-2;i<=2;i++){ ivec2 q=clamp(p+ivec2(i,j),ivec2(0),uSize-1); vec4 x=texelFetch(tA,q,0); float y=texelFetch(tS,q,0).r; m+=x;m2+=x*x;t+=y;t2+=y*y;c+=1.0; } m/=c;t/=c; vec4 e=sqrt(max(m2/c-m*m,0.0))*1.2+0.06; float e2=sqrt(max(t2/c-t*t,0.0))*1.1+0.06; ha=mix(ha,clamp(ha,m-e,m+e),0.5); hs.x=mix(hs.x,clamp(hs.x,t-e2,t+e2),0.6); }
      a=mix(ha,a,1.0/n); s=mix(hs.x,s,1.0/n); } }
  imageStore(oA,p,a); imageStore(oS,p,vec4(s,z,z>0.0?n:0.0,0)); }
)";
// Edge-aware blur with growing steps
inline const char* kRtBlur = R"(
layout(binding=0) uniform sampler2D tLin; layout(binding=1) uniform sampler2D tNrm; layout(binding=2) uniform sampler2D tA; layout(binding=3) uniform sampler2D tS; layout(rgba16f,binding=0) uniform writeonly image2D oA; layout(rgba16f,binding=1) uniform writeonly image2D oS; uniform int uStep,uKeepS;
void main(){ PIXEL; float z=textureLod(tLin,uv,0.0).r; vec4 n=textureLod(tNrm,uv,0.0),a=texelFetch(tA,p,0),s=texelFetch(tS,p,0); if(z<=0.0||n.w<0.5){ imageStore(oA,p,a); imageStore(oS,p,s); return; } vec3 P=viewFromLin(uv,z); float wa=1.0,ws=1.0,sh=s.r,k=uKeepS!=0?0.0:mix(1.0,0.3,clamp(s.z/16.0,0.0,1.0));
  for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++){ if(i==0&&j==0)continue; ivec2 q=p+ivec2(i,j)*uStep; if(any(lessThan(q,ivec2(0)))||any(greaterThanEqual(q,uSize)))continue; vec2 g=(vec2(q)+0.5)*uPx; float y=textureLod(tLin,g,0.0).r; if(y<=0.0)continue; vec4 m=textureLod(tNrm,g,0.0); float d=abs(dot(viewFromLin(g,y)-P,n.xyz))/(z*0.008),w=exp(-d*d)*pow(max(dot(n.xyz,m.xyz),0.0),8.0)*(i==0||j==0?0.75:0.55); a+=texelFetch(tA,q,0)*w; wa+=w; sh+=texelFetch(tS,q,0).r*w*k; ws+=w*k; }
  imageStore(oA,p,a/wa); imageStore(oS,p,vec4(sh/ws,s.yzw)); }
)";
// To the size the lighting pass reads
inline const char* kRtUp = R"(
layout(binding=0) uniform sampler2D tLin; layout(binding=1) uniform sampler2D tNrm; layout(binding=2) uniform sampler2D tA; layout(binding=3) uniform sampler2D tS; layout(rgba16f,binding=0) uniform writeonly image2D oA; layout(r16f,binding=1) uniform writeonly image2D oS; uniform int uDoA; uniform float uBounce;
void main(){ PIXEL; float z=textureLod(tLin,uv,0.0).r; if(z<=0.0){ imageStore(oA,p,vec4(0,0,0,1)); imageStore(oS,p,vec4(1)); return; } vec3 n=textureLod(tNrm,uv,0.0).xyz,P=viewFromLin(uv,z); vec2 r=vec2(textureSize(tS,0)),h=uv*r-0.5; ivec2 b=ivec2(floor(h)); vec2 f=h-vec2(b); vec4 a=vec4(0); float s=0.0,w=0.0;
  for(int j=0;j<=1;j++)for(int i=0;i<=1;i++){ ivec2 q=clamp(b+ivec2(i,j),ivec2(0),ivec2(r)-1); vec2 g=(vec2(q)+0.5)/r; float y=textureLod(tLin,g,0.0).r; if(y<=0.0)continue; vec2 t=1.0-abs(vec2(i,j)-f)+0.02; float d=abs(dot(viewFromLin(g,y)-P,n))/(z*0.008),v=t.x*t.y*exp(-d*d)*pow(max(dot(n,textureLod(tNrm,g,0.0).xyz),0.0),4.0)+1e-6*t.x*t.y; a+=texelFetch(tA,q,0)*v; s+=texelFetch(tS,q,0).r*v; w+=v; }
  if(w>0.0){a/=w;s/=w;} else {a=vec4(0,0,0,1);s=1.0;} imageStore(oA,p,uDoA!=0?vec4(sqrt(max(a.rgb*uBounce,0.0)),a.a):vec4(0,0,0,1)); imageStore(oS,p,vec4(s)); }
)";
// How strongly a pixel mirrors: water (level ground with a strong blue; bluish paving at night has up to 0.61 and must stay dry, water about 0.8) and the level floor of a room
inline const char* kRtMirror = R"(
uniform float uInside;
float mirror(sampler2D tCol,vec2 uv,vec3 P,vec4 n,out float wat){ wat=0.0; if(n.w<1.5||n.w>2.5)return 0.0; float up=dot(n.xyz,uUp); vec3 c=textureLod(tCol,uv,0.0).rgb,m=c; vec2 s=vec2(float(textureSize(tCol,0).y)/1080.0)/vec2(textureSize(tCol,0));
  if(c.b>max(c.r,c.g)&&up>0.6){ for(int i=0;i<8;i++){ float a=2.39996*float(i); vec3 e=textureLod(tCol,uv+vec2(cos(a),sin(a))*(4.0+float(i)*1.7)*s,0.0).rgb; if(e.b>max(e.r,e.g))m+=e; } float hi=max(m.r,max(m.g,m.b)); wat=m.b>=hi?smoothstep(0.62,0.72,(hi-min(m.r,min(m.g,m.b)))/max(hi,0.05)):0.0; }
  float k=1.0-clamp(dot(normalize(-P),uUp),0.0,1.0); k=k*k*k; return max(wat*(0.15+0.80*k),uInside*smoothstep(0.93,0.98,up)*(0.07+0.45*k)); }
)";
inline const char* kRtReflect = R"(
layout(binding=0) uniform sampler2D tLin; layout(binding=1) uniform sampler2D tNrm; layout(binding=2) uniform sampler2D tCol; layout(binding=3) uniform sampler2D tLit; layout(binding=4) uniform usampler2D tAttr; layout(rgba16f,binding=0) uniform writeonly image2D oA; layout(rgba16f,binding=1) uniform writeonly image2D oS; uniform vec3 uSky,uGain;
void main(){ PIXEL; float z=textureLod(tLin,uv,0.0).r; vec4 n=textureLod(tNrm,uv,0.0); imageStore(oS,p,vec4(1,0,0,0)); vec4 r=vec4(0); if(z>0.0){ vec3 P=viewFromLin(uv,z); float wat,f=mirror(tCol,uv,P,n,wat); if(f>0.01){ vec3 d=cone(reflect(normalize(P),uUp),wat>0.5?0.03:0.05,noise2(p,2u)),D=dirScene(d),O=toScene(P+uUp*uUnit*0.03); Hit h=trace(O,D,uUnit*60.0,false,textureLod(tAttr,uv,0.0).r>>8,uUnit*0.1); r=vec4(mix(textureLod(tLit,uv,0.0).rgb,uSky,0.6),1.0);
      if(h.tri<0)r*=0.2; /* open sky only tints the water, it must stay blue */ if(h.tri>=0){ vec3 Q=P+uUp*uUnit*0.03+d*h.t; bool seen=false; if(Q.z<-1e-3){ vec2 q=uvFromView(Q); if(all(greaterThan(q,vec2(0.002)))&&all(lessThan(q,vec2(0.998)))){ float y=textureLod(tLin,q,0.0).r; if(y>0.0&&abs(y+Q.z)<uUnit*0.25){ r.rgb=textureLod(tLit,q,0.0).rgb; seen=true; } } }
        if(!seen){ vec3 hn=hitNormal(h.tri,D),sun=dirScene(uSun); float l=max(dot(hn,sun),0.0); if(l>0.0&&trace(O+D*h.t+hn*uUnit*0.03,sun,uUnit*40.0,true,0xFFFFFFFFu,0.0).tri>=0)l=0.0; r.rgb=min(hitColour(h)*uGain*(0.62+0.45*l),vec3(1)); } } } } imageStore(oA,p,r); }
)";
inline const char* kRtMix = R"(
layout(binding=0) uniform sampler2D tLin; layout(binding=1) uniform sampler2D tNrm; layout(binding=2) uniform sampler2D tCol; layout(binding=3) uniform sampler2D tLit; layout(binding=4) uniform sampler2D tA; layout(rgba16f,binding=0) uniform writeonly image2D o;
void main(){ PIXEL; vec4 c=texelFetch(tLit,p,0); float z=texelFetch(tLin,p,0).r; vec4 n=texelFetch(tNrm,p,0); if(z>0.0){ float wat,f=mirror(tCol,uv,viewFromLin(uv,z),n,wat); if(f>0.01){ vec2 r=vec2(textureSize(tA,0)),h=uv*r-0.5; ivec2 b=ivec2(floor(h)); vec2 k=h-vec2(b); vec4 a=vec4(0); float w=0.0; for(int j=-1;j<=2;j++)for(int i=-1;i<=2;i++){ ivec2 q=clamp(b+ivec2(i,j),ivec2(0),ivec2(r)-1); vec4 e=texelFetch(tA,q,0); vec2 t=max(vec2(0),1.0-abs(vec2(i,j)-k)*0.67); float v=t.x*t.y; a+=e*v; w+=v; } if(a.a>0.01)c.rgb=mix(c.rgb,a.rgb/a.a,f*min(a.a/w*2.0,1.0)); } }
  imageStore(o,p,c); }
)";
}
