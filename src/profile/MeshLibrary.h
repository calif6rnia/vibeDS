// Replacement models by source texture. Recipes come from the pack, geometry is generated on demand and kept.
#pragma once
#include "Pack.h"
#include <future>
namespace duo {
struct TreeRecipe { std::string style, id; int model=-1; nitro::Texture leaves, trunk; bool snow=false; double density=1, leafSize=.225; int layers=6; uint64_t leafHash=0, trunkHash=0; };
class MeshLibrary {
public:
    std::vector<TreeRecipe> recipes; std::vector<nitro::Model> models; std::unordered_map<uint64_t,int> byHash;
    ~MeshLibrary();
    const ReplacementMesh* get(uint64_t hash, bool wait=false) const;
    MeshPtr make(int recipe) const;
    void add(TreeRecipe r){ if(byHash.emplace(r.leafHash,(int)recipes.size()).second) recipes.push_back(std::move(r)); }
private:
    mutable std::mutex mx; mutable std::unordered_map<int,MeshPtr> done; mutable std::unordered_map<int,std::shared_future<MeshPtr>> busy;
};
}
