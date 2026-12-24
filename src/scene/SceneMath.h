// Small float math for scene/. Matrices use the CapMatrix memory layout (row-vector DS == column-major GL).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
namespace duo::sm {
struct V3 { float x=0,y=0,z=0; };
inline V3 operator+(V3 a,V3 b){return {a.x+b.x,a.y+b.y,a.z+b.z};} inline V3 operator-(V3 a,V3 b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline V3 operator*(V3 a,float s){return {a.x*s,a.y*s,a.z*s};} inline V3& operator+=(V3& a,V3 b){a=a+b;return a;}
inline float dot(V3 a,V3 b){return a.x*b.x+a.y*b.y+a.z*b.z;} inline V3 cross(V3 a,V3 b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline float len(V3 a){return std::sqrt(dot(a,a));} inline V3 norm(V3 a){float l=len(a);return l>1e-20f?a*(1/l):V3{0,0,0};}
inline V3 lerp(V3 a,V3 b,float t){return a+(b-a)*t;}
struct M4 { double m[16]={1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1}; }; // v'[c] = sum v[r]*m[r*4+c]
inline M4 fromFixed(const int32_t* f){M4 r;for(int i=0;i<16;i++)r.m[i]=f[i]/4096.0;return r;}
inline M4 mul(const M4&a,const M4&b){M4 r;for(int i=0;i<4;i++)for(int j=0;j<4;j++){double s=0;for(int k=0;k<4;k++)s+=a.m[i*4+k]*b.m[k*4+j];r.m[i*4+j]=s;}return r;} // apply a, then b
inline V3 xf(const M4&a,V3 v){return {float(v.x*a.m[0]+v.y*a.m[4]+v.z*a.m[8]+a.m[12]),float(v.x*a.m[1]+v.y*a.m[5]+v.z*a.m[9]+a.m[13]),float(v.x*a.m[2]+v.y*a.m[6]+v.z*a.m[10]+a.m[14])};}
inline double det3(const M4&a){auto m=a.m;return m[0]*(m[5]*m[10]-m[6]*m[9])-m[1]*(m[4]*m[10]-m[6]*m[8])+m[2]*(m[4]*m[9]-m[5]*m[8]);}
inline bool affInv(const M4&a,M4&r){double d=det3(a);auto m=a.m;double s=1;for(int i=0;i<3;i++)s*=std::sqrt(m[i*4]*m[i*4]+m[i*4+1]*m[i*4+1]+m[i*4+2]*m[i*4+2]);
  if(!(std::fabs(d)>1e-4*s)||std::fabs(d)<1e-12)return false; d=1/d; auto o=r.m;
  o[0]=(m[5]*m[10]-m[6]*m[9])*d;o[1]=(m[2]*m[9]-m[1]*m[10])*d;o[2]=(m[1]*m[6]-m[2]*m[5])*d;
  o[4]=(m[6]*m[8]-m[4]*m[10])*d;o[5]=(m[0]*m[10]-m[2]*m[8])*d;o[6]=(m[2]*m[4]-m[0]*m[6])*d;
  o[8]=(m[4]*m[9]-m[5]*m[8])*d;o[9]=(m[1]*m[8]-m[0]*m[9])*d;o[10]=(m[0]*m[5]-m[1]*m[4])*d;o[3]=o[7]=o[11]=0;o[15]=1;
  for(int c=0;c<3;c++)o[12+c]=-(m[12]*o[c]+m[13]*o[4+c]+m[14]*o[8+c]);return true;}
struct Q { double w=1,x=0,y=0,z=0; };
inline Q quat(const double r[9]){ // rows are the images of the axes
  Q q;double t=r[0]+r[4]+r[8];
  if(t>0){double s=std::sqrt(t+1)*2;q={s/4,(r[5]-r[7])/s,(r[6]-r[2])/s,(r[1]-r[3])/s};}
  else if(r[0]>r[4]&&r[0]>r[8]){double s=std::sqrt(std::max(1e-12,1+r[0]-r[4]-r[8]))*2;q={(r[5]-r[7])/s,s/4,(r[1]+r[3])/s,(r[2]+r[6])/s};}
  else if(r[4]>r[8]){double s=std::sqrt(std::max(1e-12,1+r[4]-r[0]-r[8]))*2;q={(r[6]-r[2])/s,(r[1]+r[3])/s,s/4,(r[5]+r[7])/s};}
  else{double s=std::sqrt(std::max(1e-12,1+r[8]-r[0]-r[4]))*2;q={(r[1]-r[3])/s,(r[2]+r[6])/s,(r[5]+r[7])/s,s/4};}
  return q;}
inline void rot(const Q&q,double r[9]){double w=q.w,x=q.x,y=q.y,z=q.z;
  r[0]=1-2*(y*y+z*z);r[1]=2*(x*y+w*z);r[2]=2*(x*z-w*y);r[3]=2*(x*y-w*z);r[4]=1-2*(x*x+z*z);r[5]=2*(y*z+w*x);r[6]=2*(x*z+w*y);r[7]=2*(y*z-w*x);r[8]=1-2*(x*x+y*y);}
inline Q slerp(Q a,Q b,double t){double d=a.w*b.w+a.x*b.x+a.y*b.y+a.z*b.z;if(d<0){d=-d;b={-b.w,-b.x,-b.y,-b.z};}
  double s0=1-t,s1=t;if(d<0.99999){double th=std::acos(d),s=std::sin(th);s0=std::sin((1-t)*th)/s;s1=std::sin(t*th)/s;}
  Q q{a.w*s0+b.w*s1,a.x*s0+b.x*s1,a.y*s0+b.y*s1,a.z*s0+b.z*s1};double n=1/std::sqrt(q.w*q.w+q.x*q.x+q.y*q.y+q.z*q.z);return {q.w*n,q.x*n,q.y*n,q.z*n};}
inline double angle(Q a,Q b){double d=std::fabs(a.w*b.w+a.x*b.x+a.y*b.y+a.z*b.z);return 2*std::acos(std::min(1.0,d));}
// Orthonormal frame of the 3x3 part. false when degenerate.
inline bool frame(const M4&a,double r[9]){
  double m0=std::sqrt(a.m[0]*a.m[0]+a.m[1]*a.m[1]+a.m[2]*a.m[2]);if(m0<1e-6)return false;double X[3]={a.m[0]/m0,a.m[1]/m0,a.m[2]/m0};
  double d=X[0]*a.m[4]+X[1]*a.m[5]+X[2]*a.m[6];double Y[3]={a.m[4]-d*X[0],a.m[5]-d*X[1],a.m[6]-d*X[2]};double m1=std::sqrt(Y[0]*Y[0]+Y[1]*Y[1]+Y[2]*Y[2]);if(m1<1e-6)return false;
  for(double&v:Y)v/=m1;r[0]=X[0];r[1]=X[1];r[2]=X[2];r[3]=Y[0];r[4]=Y[1];r[5]=Y[2];r[6]=X[1]*Y[2]-X[2]*Y[1];r[7]=X[2]*Y[0]-X[0]*Y[2];r[8]=X[0]*Y[1]-X[1]*Y[0];return true;}
// Interpolates affine transforms: rotation on the shortest arc, stretch linearly, the image of pivot on a line. Exact at t=0 and t=1.
inline M4 interp(const M4&a,const M4&b,double t,V3 pivot,bool* snapped=nullptr){
  double ra[9],rb[9],r[9],m3[9];M4 o;bool ok=frame(a,ra)&&frame(b,rb);
  if(ok){Q qa=quat(ra),qb=quat(rb);if(angle(qa,qb)>2.2||det3(a)*det3(b)<0){if(snapped)*snapped=true;return t<0.5?a:b;}
    rot(slerp(qa,qb,t),r);double u[9];
    for(int i=0;i<3;i++)for(int j=0;j<3;j++){double A=0,B=0;for(int k=0;k<3;k++){A+=a.m[i*4+k]*ra[j*3+k];B+=b.m[i*4+k]*rb[j*3+k];}u[i*3+j]=A+(B-A)*t;}
    for(int i=0;i<3;i++)for(int j=0;j<3;j++){double s=0;for(int k=0;k<3;k++)s+=u[i*3+k]*r[k*3+j];m3[i*3+j]=s;}
  }else for(int i=0;i<3;i++)for(int j=0;j<3;j++)m3[i*3+j]=a.m[i*4+j]+(b.m[i*4+j]-a.m[i*4+j])*t;
  double pv[3]={pivot.x,pivot.y,pivot.z};
  for(int j=0;j<3;j++){double pa=a.m[12+j],pb=b.m[12+j],pm=0;for(int i=0;i<3;i++){pa+=pv[i]*a.m[i*4+j];pb+=pv[i]*b.m[i*4+j];pm+=pv[i]*m3[i*3+j];o.m[i*4+j]=m3[i*3+j];}
    o.m[12+j]=pa+(pb-pa)*t-pm;}
  return o;}
inline uint64_t mix(uint64_t h,uint64_t v){h^=v+0x9e3779b97f4a7c15ull+(h<<6)+(h>>2);h*=0xff51afd7ed558ccdull;return h^(h>>32);}
inline uint64_t hashBytes(const void*p,size_t n,uint64_t h=0x1234567){auto c=(const uint8_t*)p;while(n>=8){uint64_t v;std::memcpy(&v,c,8);h=mix(h,v);c+=8;n-=8;}uint64_t v=0;if(n){std::memcpy(&v,c,n);h=mix(h,v);}return h;}
}
