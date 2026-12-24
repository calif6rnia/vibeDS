// Normal reconstruction, crease handling and curved-triangle subdivision for a whole frame of triangles. OWNER: scene.
// Surface: cubic PN patch expressed as offsets from the flat triangle, so amount=0 leaves the surface unchanged. An edge gets the same
// offsets from both sides or stays straight, so no cracks open; triangles that stay flat next to a subdivided one are stitched to its points.
#pragma once
#include "scene/SceneMath.h"
#include "shared/RenderScene.h"
#include <condition_variable>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>
namespace duo {
void raiseThreadPriority();   // calling thread draws the picture: goes one step before ordinary background work of the PC
class WorkPool { public: WorkPool(); ~WorkPool(); void run(int parts,const std::function<void(int)>& f); // f(0..parts-1), returns when done
private: void loop(); std::vector<std::thread> th; std::mutex m; std::condition_variable cv,done; const std::function<void(int)>* fn=nullptr; int next=0,total=0,left=0; bool quit=false; };
class Tessellator {
public:
    struct In { sm::V3 pos,prev; float uv[2],col[4]; };
    struct Tri { uint32_t v[3]{}; uint8_t noDisp=0; /*1: straight, normals only; 2: leave alone*/ bool flip=false; float amount=1; uint8_t open=0; /*edges with nothing on the other side follow a curve too. 1: gentle bends, 2: also short polygons (ears, feet)*/ };
    size_t outVerts=0,outIndices=0; // what the last run() wrote; V and I can be longer
    std::vector<Tri> tris; std::vector<uint32_t> firstIndex; // firstIndex[i]..firstIndex[i+1] = output of triangle i
    void begin(size_t n){tris.clear();tris.reserve(n);}
    // V and I are overwritten; their old contents only save re-initialising the memory.
    void run(const std::function<const In&(uint32_t)>& get,size_t vertexCount,int level,bool smooth,std::vector<RVertex>& V,std::vector<uint32_t>& I,uint64_t topoKey=0,const std::vector<sm::V3>* canon=nullptr); // same non-zero topoKey as the last call = same connectivity, only positions moved.
    // canon: positions that decide what is welded and which edges are sharp, so that this does not depend on the phase first shown.
    bool reusable(uint64_t key,size_t vc) const { return key&&key==lastKey&&tris.size()==lastTris&&vc==lastVerts; }
private:
    struct Edge{int a,b;int n;int t0,t1;uint8_t c0,c1;bool noDisp,smooth,crease,split,dirSame;float amount;uint8_t open=2;};
    struct TW{int w[3];int e[3];sm::V3 fn;sm::V3 n[3];sm::V3 off[3][2];bool sub,degen;int alias;float aliasSign;};
    std::vector<TW> tw; std::vector<Edge> edges; uint64_t lastKey=0; size_t lastTris=0,lastVerts=0; std::vector<int> weldRep; std::vector<int> weldOf,weldNext,cellHead,edgeHash,triHash,uf; std::vector<sm::V3> weldPos,acc; std::vector<sm::V3> tanA,tanB; std::vector<uint8_t> hardCnt; std::vector<uint32_t> firstVert; std::unique_ptr<WorkPool> pool;
};
}
