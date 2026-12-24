#include "scene/Replacement.h"
#include "scene/SceneMath.h"
namespace duo {
using namespace sm;
static void finish(SolidMesh& m){
    std::vector<V3> n(m.vertices.size());
    for(size_t i=0;i+2<m.indices.size();i+=3){auto P=[&](int k){auto&p=m.vertices[m.indices[i+k]].pos;return V3{p[0],p[1],p[2]};};V3 c=cross(P(1)-P(0),P(2)-P(0));for(int k=0;k<3;k++)n[m.indices[i+k]]+=c;}
    for(size_t i=0;i<n.size();i++){V3 v=norm(n[i]);m.vertices[i].normal[0]=v.x;m.vertices[i].normal[1]=v.y;m.vertices[i].normal[2]=v.z;}
}
SolidMeshPtr buildSolidFromPicture(const CapTexture& T, SolidStyle rule){
    int w=T.w,h=T.h; if(rule==SolidStyle::Never||w<8||h<8||(int)T.rgba.size()<w*h||!T.hasAlpha) return nullptr;
    auto in=[&](int x,int y){return x>=0&&y>=0&&x<w&&y<h&&(T.rgba[y*w+x]>>24)>127;};
    struct Row{int l,r,cnt,spans;}; std::vector<Row> rows(h); int top=h,bot=-1,area=0,minx=w,maxx=-1;
    for(int y=0;y<h;y++){Row r{w,-1,0,0};bool p=false;for(int x=0;x<w;x++){bool i=in(x,y);if(i){r.l=std::min(r.l,x);r.r=x;r.cnt++;if(!p)r.spans++;}p=i;}rows[y]=r;if(r.cnt){top=std::min(top,y);bot=y;area+=r.cnt;minx=std::min(minx,r.l);maxx=std::max(maxx,r.r);}}
    if(bot<0||bot-top<5||maxx-minx<5||area<w*h/12||area>w*h*98/100) return nullptr;
    int bw=maxx-minx+1, bh=bot-top+1; float axis=(minx+maxx+1)*0.5f; double asym=0,holes=0;int empty=0;
    for(int y=top;y<=bot;y++){auto&r=rows[y];if(!r.cnt){empty++;continue;}asym+=std::fabs((r.l+r.r+1)*0.5f-axis);holes+=1.0-double(r.cnt)/(r.r-r.l+1);}
    asym/=bh*double(bw);holes/=bh;
    if(rule==SolidStyle::Auto){ if(empty>bh/10||holes>0.3)return nullptr; rule=(asym<0.035&&holes<0.04)?SolidStyle::Revolve:SolidStyle::Relief; }
    auto m=std::make_shared<SolidMesh>(); float iw=1.f/w, ih=1.f/h;
    if(rule==SolidStyle::Revolve){
        const int R=std::min(18,std::max(6,bh/2)),S=20; auto&V=m->vertices;
        for(int i=0;i<=R;i++){float fy=top+float(bh)*i/R;int y=std::clamp(int(fy),top,bot);if(i==R)y=bot;Row r=rows[y];for(int k=1;!r.cnt&&k<bh;k++){if(y-k>=top&&rows[y-k].cnt)r=rows[y-k];else if(y+k<=bot&&rows[y+k].cnt)r=rows[y+k];}
            float c=(r.l+r.r+1)*0.5f,rad=(r.r-r.l+1)*0.5f;
            for(int s=0;s<S;s++){float a=s*6.2831853f/S;float sx=std::sin(a),cz=std::cos(a);
                V.push_back({{(c+rad*sx)*iw-0.5f,1-fy*ih,rad*cz*iw},{},{(c+(rad-0.6f)*sx)*iw,std::clamp(fy,top+0.5f,bot+0.5f)*ih}});}}
        for(int i=0;i<R;i++)for(int s=0;s<S;s++){uint32_t a=i*S+s,b=i*S+(s+1)%S,c=a+S,d=b+S;for(uint32_t k:{a,c,b,b,c,d})m->indices.push_back(k);}
        for(int e=0;e<2;e++){int i=e?R:0;V3 c{};float cu=0,cv=0;uint32_t base=V.size();
            for(int s=0;s<S;s++){auto v=V[i*S+s];c+=V3{v.pos[0],v.pos[1],v.pos[2]};cu+=v.uv[0];cv+=v.uv[1];}
            for(int s=0;s<S;s++){auto v=V[i*S+s];V.push_back(v);}
            V.push_back({{c.x/S,c.y/S,c.z/S},{},{cu/S,cv/S}});
            for(int s=0;s<S;s++){uint32_t a=base+s,b=base+(s+1)%S;for(uint32_t k:{base+S,e?b:a,e?a:b})m->indices.push_back(k);}}
    }else{
        // distance to the outline (chamfer), then a rounded height field, mirrored for the back
        std::vector<float> D(size_t(w+2)*(h+2),0.f);auto at=[&](int x,int y)->float&{return D[(y+1)*(w+2)+x+1];};
        for(int y=0;y<h;y++)for(int x=0;x<w;x++)if(in(x,y))at(x,y)=1e6f;
        for(int y=0;y<h;y++)for(int x=0;x<w;x++)at(x,y)=std::min({at(x,y),at(x-1,y)+1,at(x,y-1)+1,at(x-1,y-1)+1.414f,at(x+1,y-1)+1.414f});
        float dm=0;for(int y=h-1;y>=0;y--)for(int x=w-1;x>=0;x--){at(x,y)=std::min({at(x,y),at(x+1,y)+1,at(x,y+1)+1,at(x+1,y+1)+1.414f,at(x-1,y+1)+1.414f});dm=std::max(dm,at(x,y));}
        int G=20,gx=std::max(4,std::min(G,bw)),gy=std::max(4,std::min(G,bh));float x0=minx-0.5f,y0=top-0.5f,sx=(bw+1.f)/gx,sy=(bh+1.f)/gy;
        auto H=[&](float x,float y){int X=int(std::floor(x)),Y=int(std::floor(y));if(X<0||Y<0||X>=w||Y>=h)return 0.f;float d=std::min(at(X,Y),dm);return std::sqrt(std::max(0.f,d*(2*dm-d)))*0.85f;};
        std::vector<int> id((gx+1)*(gy+1)*2,-1);
        auto vert=[&](int i,int j,int back){int k=(j*(gx+1)+i)*2+back;float x=x0+i*sx,y=y0+j*sy,z=H(x,y);if(z<=0){k&=~1;}if(id[k]<0){id[k]=m->vertices.size();
            m->vertices.push_back({{x*iw-0.5f,1-y*ih,(back?-z:z)*iw},{},{std::clamp(x,0.5f,w-0.5f)*iw,std::clamp(y,0.5f,h-0.5f)*ih}});}return (uint32_t)id[k];};
        for(int j=0;j<gy;j++)for(int i=0;i<gx;i++){bool any=false;for(int k=0;k<4;k++)any|=H(x0+(i+(k&1))*sx,y0+(j+(k>>1))*sy)>0;if(!any)continue;
            for(int b=0;b<2;b++){uint32_t A=vert(i,j,b),B=vert(i+1,j,b),C=vert(i,j+1,b),E=vert(i+1,j+1,b);if(!b)for(uint32_t k:{A,C,B,B,C,E})m->indices.push_back(k);else for(uint32_t k:{A,B,C,B,E,C})m->indices.push_back(k);}}
    }
    finish(*m); return m->valid()?m:nullptr;
}
SolidMeshPtr buildCrossedCards(){
    static const SolidMeshPtr M=[]{ auto m=std::make_shared<SolidMesh>(); for(int c=0;c<3;c++){ float a=c*1.0471976f,x=std::cos(a)*0.5f,z=std::sin(a)*0.5f; uint32_t b=m->vertices.size();
        // normals lean up so that plants are lit like the ground they stand on
        V3 n=norm({-std::sin(a)*0.5f,0.8f,std::cos(a)*0.5f}); for(int k=0;k<4;k++){float s=(k==1||k==2)?1.f:-1.f,y=k>1?1.f:0.f;m->vertices.push_back({{x*s,y,z*s},{n.x,n.y,n.z},{0.5f+s*0.5f,1-y}});} for(uint32_t i:{0u,1u,2u,0u,2u,3u})m->indices.push_back(b+i); } return m; }();
    return M;
}
}
