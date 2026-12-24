#include "scene/Tessellate.h"
#ifdef _WIN32
extern "C" __declspec(dllimport) void* __stdcall GetCurrentThread(void);
extern "C" __declspec(dllimport) int __stdcall SetThreadPriority(void*,int);
#endif
namespace duo {
void raiseThreadPriority(){
#ifdef _WIN32
    SetThreadPriority(GetCurrentThread(),1);   // THREAD_PRIORITY_ABOVE_NORMAL
#endif
}
using namespace sm;
WorkPool::WorkPool(){int n=std::clamp((int)std::thread::hardware_concurrency()/3,1,4);for(int i=0;i<n;i++)th.emplace_back([this]{loop();});}
WorkPool::~WorkPool(){{std::lock_guard l(m);quit=true;}cv.notify_all();for(auto&t:th)t.join();}
void WorkPool::loop(){raiseThreadPriority();std::unique_lock l(m);for(;;){cv.wait(l,[&]{return quit||next<total;});if(quit)return;while(next<total){int i=next++;auto f=fn;l.unlock();(*f)(i);l.lock();if(--left==0)done.notify_all();}}}
void WorkPool::run(int parts,const std::function<void(int)>& f){std::unique_lock l(m);fn=&f;next=0;total=left=parts;cv.notify_all();while(next<total){int i=next++;l.unlock();f(i);l.lock();--left;}done.wait(l,[&]{return left==0;});total=next=0;}

void Tessellator::run(const std::function<const In&(uint32_t)>& get,size_t vc,int level,bool smooth,std::vector<RVertex>& V,std::vector<uint32_t>& I,uint64_t key,const std::vector<V3>* canon){
    size_t nt=tris.size(); firstIndex.assign(nt+1,0); outVerts=outIndices=0; if(!nt)return; tw.resize(nt); const In* in=&get(0);
    if(level==0)smooth=false;
    const bool reuse=reusable(key,vc); auto cp=[&](uint32_t v){return canon?(*canon)[v]:in[v].pos;}; lastKey=key;lastTris=nt;lastVerts=vc;
    auto place=[&]{ for(size_t i=0;i<weldPos.size();i++)weldPos[i]=in[weldRep[i]].pos;
        for(size_t i=0;i<nt;i++){auto&T=tris[i];auto&W=tw[i];V3 a=in[T.v[0]].pos,b=in[T.v[1]].pos,c=in[T.v[2]].pos;W.fn=norm(cross(b-a,c-a));W.sub=false;for(auto&o:W.off)o[0]=o[1]={};for(auto&n:W.n)n=W.fn;} for(auto&E:edges)E.split=false; };
    if(!reuse) {
    // weld by position. Tolerance covers the rounding of the DS matrices.
    constexpr float eps=0.0015f, cell=0.008f; size_t hs=1;while(hs<vc*2+16)hs<<=1; cellHead.assign(hs,-1); weldOf.assign(vc,-1); weldPos.clear(); weldRep.clear(); weldNext.clear();
    auto cellOf=[&](int x,int y,int z){return (uint32_t(x)*73856093u^uint32_t(y)*19349663u^uint32_t(z)*83492791u)&(hs-1);};
    auto weld=[&](uint32_t v){ if(weldOf[v]>=0)return weldOf[v]; V3 p=cp(v); float q[3]={p.x/cell,p.y/cell,p.z/cell}; for(float&f:q)f=std::clamp(f,-1e9f,1e9f); int c[3],lo[3],hi[3]; for(int k=0;k<3;k++){c[k]=(int)std::floor(q[k]);float f=q[k]-c[k];lo[k]=f<eps/cell?-1:0;hi[k]=f>1-eps/cell?1:0;}
        for(int x=lo[0];x<=hi[0];x++)for(int y=lo[1];y<=hi[1];y++)for(int z=lo[2];z<=hi[2];z++)for(int i=cellHead[cellOf(c[0]+x,c[1]+y,c[2]+z)];i>=0;i=weldNext[i]){V3 d=weldPos[i]-p;if(std::fabs(d.x)<eps&&std::fabs(d.y)<eps&&std::fabs(d.z)<eps)return weldOf[v]=i;}
        int id=weldPos.size();weldPos.push_back(p);weldRep.push_back(v);auto&h=cellHead[cellOf(c[0],c[1],c[2])];weldNext.push_back(h);h=id;return weldOf[v]=id; };
    edges.clear(); size_t es=1;while(es<nt*6+16)es<<=1; edgeHash.assign(es,-1); triHash.assign(es,-1);
    for(size_t i=0;i<nt;i++){ auto&T=tris[i];auto&W=tw[i]; V3 a=cp(T.v[0]),b=cp(T.v[1]),c=cp(T.v[2]); W.fn=norm(cross(b-a,c-a)); W.alias=-1; W.sub=false; for(auto&o:W.off)o[0]=o[1]={}; for(int&e:W.e)e=-1; for(auto&n:W.n)n=W.fn; W.degen=dot(W.fn,W.fn)<0.5f;
        if(T.noDisp>1)continue; for(int k=0;k<3;k++)W.w[k]=weld(T.v[k]); if(W.w[0]==W.w[1]||W.w[1]==W.w[2]||W.w[0]==W.w[2])W.degen=true; if(W.degen)continue;
        // the same triangle drawn twice (second texture pass, back side) shares the first one's shape
        int s[3]={W.w[0],W.w[1],W.w[2]};std::sort(s,s+3); size_t h=mix(mix(s[0],s[1]),s[2])&(es-1); for(;triHash[h]>=0;h=(h+1)&(es-1)){auto&O=tw[triHash[h]];int m=0;for(int k=0;k<3;k++)for(int j=0;j<3;j++)m+=O.w[k]==W.w[j];if(m==3){W.alias=triHash[h];W.aliasSign=dot(O.fn,W.fn)<0?-1.f:1.f;break;}} if(W.alias<0)triHash[h]=i;
        for(int k=0;k<3;k++){ int x=W.w[k],y=W.w[(k+1)%3];bool fw=x<y;if(!fw)std::swap(x,y); size_t q=mix(x,y)&(es-1); while(edgeHash[q]>=0&&(edges[edgeHash[q]].a!=x||edges[edgeHash[q]].b!=y))q=(q+1)&(es-1);
            if(edgeHash[q]<0){edgeHash[q]=edges.size();edges.push_back({x,y,0,-1,-1,0,0,false,false,false,false,false,1e9f});} int e=W.e[k]=edgeHash[q]; auto&E=edges[e]; E.amount=std::min(E.amount,T.noDisp?0.f:T.amount); E.noDisp|=T.noDisp!=0; E.open=std::min(E.open,T.open);
            if(W.alias>=0)continue; if(E.n==0){E.t0=i;E.c0=k;E.dirSame=fw;}else if(E.n==1){E.t1=i;E.c1=k;E.dirSame=E.dirSame==fw;} E.n++; } }
    }
    if(reuse)place();
    // smooth edges join the corner normals on both sides
    constexpr float creaseCos=0.42f; if(!reuse){uf.resize(nt*3); for(size_t i=0;i<uf.size();i++)uf[i]=i;} auto root=[&](int i){while(uf[i]!=i)i=uf[i]=uf[uf[i]];return i;};
    size_t nw=weldPos.size(); hardCnt.assign(nw,0);tanA.assign(nw,{});tanB.assign(nw,{});
    if(!reuse){ for(auto&E:edges)E.smooth=E.n==2&&!E.dirSame&&dot(tw[E.t0].fn,tw[E.t1].fn)>(E.open>1?0.1f:creaseCos); /* characters have no hard edges up to 84 degrees: shoes, hands */ place(); }
    for(auto&E:edges){ if(reuse&&E.smooth)continue; if(!reuse&&E.smooth&&E.n==2){ int a0=E.t0*3+E.c0,b0=E.t0*3+(E.c0+1)%3,b1=E.t1*3+E.c1,a1=E.t1*3+(E.c1+1)%3; uf[root(a0)]=root(a1);uf[root(b0)]=root(b1);}
        else { E.crease=(E.n==2&&!E.dirSame)||(E.n==1&&E.open); V3 d=norm(weldPos[E.b]-weldPos[E.a]); for(int k=0;k<2;k++){int w=k?E.b:E.a;V3 o=k?d*-1:d;auto&n=hardCnt[w];if(n==0)tanA[w]=o;else if(n==1)tanB[w]=o;if(n<9)n++;} } }
    acc.assign(nt*3,{});
    for(size_t i=0;i<nt;i++){auto&W=tw[i];if(tris[i].noDisp>1||W.degen||W.alias>=0)continue;V3 s[3];for(int k=0;k<3;k++)s[k]=norm(weldPos[W.w[(k+1)%3]]-weldPos[W.w[k]]); for(int k=0;k<3;k++)acc[root(i*3+k)]+=W.fn*std::acos(std::clamp(-dot(s[k],s[(k+2)%3]),-1.f,1.f));}
    int n=1<<level; size_t subs=0;
    for(int pass=0;pass<2;pass++)for(size_t i=0;i<nt;i++){auto&W=tw[i];if(tris[i].noDisp>1||W.degen||(W.alias>=0)!=(pass==1))continue; if(pass==0)for(int k=0;k<3;k++){V3 q=norm(acc[root(i*3+k)]);if(dot(q,q)>0.5f)W.n[k]=q;}
        else{auto&O=tw[W.alias];for(int k=0;k<3;k++)for(int j=0;j<3;j++)if(O.w[j]==W.w[k])W.n[k]=O.n[j]*W.aliasSign;} }
    auto creaseTan=[&](int w,V3 d,V3& t,float straight){if(hardCnt[w]!=2)return false;V3 x=tanA[w]-tanB[w];if(dot(tanA[w],tanB[w])>straight)return false;t=norm(x);if(dot(t,d)<0)t=t*-1;return true;};
    if(level>0)for(size_t i=0;i<nt;i++){auto&W=tw[i];if(tris[i].noDisp>1)continue;if(!smooth){W.sub=true;}else if(!W.degen)for(int k=0;k<3;k++){auto&E=edges[W.e[k]];if(E.amount<=0||E.noDisp)continue;
            for(int s=0;s<2;s++){int ca=(k+s)%3,cb=(k+1-s)%3;V3 d=weldPos[W.w[cb]]-weldPos[W.w[ca]];V3 o{};float L=len(d); if(E.smooth)o=W.n[ca]*(-dot(d,W.n[ca])/3);else if(E.crease){V3 t;if(creaseTan(W.w[ca],d,t,E.open>1?-0.1f:-0.7f))o=(t*dot(d,t)-d)*(1/3.f);} o=o*E.amount;float l=len(o);if(l>0.2f*L)o=o*(0.2f*L/l);if(l>0.004f*L)W.sub=true;W.off[k][s]=o;}}
        if(W.sub){subs++;if(!W.degen)for(int e:W.e)edges[e].split=true;}}
    if(subs*n*n>220000&&n==4)n=2;
    firstVert.resize(nt+1); size_t nv=0,ni=0;
    for(size_t i=0;i<nt;i++){auto&W=tw[i];firstVert[i]=nv;firstIndex[i]=ni;if(W.sub){nv+=(n+1)*(n+2)/2;ni+=3*n*n;}else{int per=0;if(!W.degen&&tris[i].noDisp<2)for(int e:W.e)per+=edges[e].split?n:1;if(per>3){nv+=per+1;ni+=per*3;}else{nv+=3;ni+=3;}}}
    firstVert[nt]=nv;firstIndex[nt]=ni;outVerts=nv;outIndices=ni; if(V.size()<nv)V.resize(nv); if(I.size()<ni)I.resize(ni); // never shrunk here: growing again would clear all of it every frame
    auto fill=[&](size_t i0,size_t i1){for(size_t i=i0;i<i1;i++){auto&T=tris[i];auto&W=tw[i];const In&A=in[T.v[0]],&B=in[T.v[1]],&C=in[T.v[2]];RVertex*o=&V[firstVert[i]];uint32_t*x=&I[firstIndex[i]];uint32_t base=firstVert[i];
        V3 da=A.prev-A.pos,db=B.prev-B.pos,dc=C.prev-C.pos; V3 mid{}; if(W.sub){for(auto&e:W.off)mid+=e[0]+e[1];mid=mid*0.25f;} float sg=T.flip?-1.f:1.f;
        auto put=[&](float a,float b,float c){ V3 p=A.pos*a+B.pos*b+C.pos*c; if(W.sub)p+=(W.off[0][0]*(a*a*b)+W.off[0][1]*(a*b*b)+W.off[1][0]*(b*b*c)+W.off[1][1]*(b*c*c)+W.off[2][0]*(c*c*a)+W.off[2][1]*(c*a*a))*3.f+mid*(6*a*b*c);
            V3 d=da*a+db*b+dc*c,m=norm(W.n[0]*a+W.n[1]*b+W.n[2]*c)*sg; if(W.degen&&dot(m,m)<0.5f)m={0,0,1}; o->pos[0]=p.x;o->pos[1]=p.y;o->pos[2]=p.z;o->prev[0]=p.x+d.x;o->prev[1]=p.y+d.y;o->prev[2]=p.z+d.z;o->normal[0]=m.x;o->normal[1]=m.y;o->normal[2]=m.z;
            for(int k=0;k<2;k++)o->uv[k]=A.uv[k]*a+B.uv[k]*b+C.uv[k]*c;for(int k=0;k<4;k++)o->color[k]=A.col[k]*a+B.col[k]*b+C.col[k]*c;o++;};
        size_t cnt=firstVert[i+1]-firstVert[i];
        if(W.sub){float r=1.f/n;for(int j=0;j<=n;j++)for(int k=0;k<=n-j;k++)put((n-j-k)*r,k*r,j*r);uint32_t row=base;for(int j=0;j<n;j++){int w=n-j+1;for(int k=0;k<n-j;k++){*x++=row+k;*x++=row+k+1;*x++=row+w+k;if(k<n-j-1){*x++=row+k+1;*x++=row+w+k+1;*x++=row+w+k;}}row+=w;}}
        else if(cnt==3){put(1,0,0);put(0,1,0);put(0,0,1);x[0]=base;x[1]=base+1;x[2]=base+2;}
        else{put(1/3.f,1/3.f,1/3.f);uint32_t per=cnt-1;for(int e=0;e<3;e++){int s=edges[W.e[e]].split?n:1;for(int k=0;k<s;k++){float w[3]={0,0,0};w[e]=float(s-k)/s;w[(e+1)%3]=float(k)/s;put(w[0],w[1],w[2]);}}for(uint32_t k=0;k<per;k++){*x++=base;*x++=base+1+k;*x++=base+1+(k+1)%per;}}
    }};
    if(ni>30000){if(!pool)pool=std::make_unique<WorkPool>();const size_t parts=8;pool->run((int)parts,[&](int p){fill(nt*size_t(p)/parts,nt*size_t(p+1)/parts);});}else fill(0,nt);
}
}
