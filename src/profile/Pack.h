// Pack = everything derived from the user's ROM for one game. Built on the device, cached under <dataDir>/packs. Never shipped.
#pragma once
#include "HiresText.h"
#include "Nitro.h"
#include <QJsonObject>
#include <QString>
#include <atomic>
#include <functional>
namespace duo {
class MeshLibrary;
struct PackTexture { uint64_t hash=0; std::string name, palette, source; uint16_t w=0,h=0; };
struct PackModel { std::string name, source; std::vector<uint64_t> textures; };
struct PackData {
    std::vector<PackTexture> textures; std::vector<PackModel> models;
    std::shared_ptr<MeshLibrary> meshes;
    std::shared_ptr<HiresText> text; int fileCount=0; double buildSeconds=0; std::vector<std::pair<std::string,double>> stageSeconds;
};
using PackPtr = std::shared_ptr<const PackData>;
using PackProgress = std::function<bool(float,const char*)>;   // return false to cancel
constexpr int kPackVersion=14;
QByteArray packStamp(const QJsonObject& profile, const nitro::Rom&);   // changes when pack-relevant sections, the ROM or the builder change
PackPtr buildPack(const nitro::Rom&, const QJsonObject& profile, const PackProgress&, std::string* err);
std::shared_ptr<HiresText> findFonts(const nitro::Rom&,const std::atomic<bool>& stop);   // looks through the whole game for Nintendo font files; null when it has none that can be used
bool savePack(const PackData&, const QString& file, const QByteArray& stamp);
PackPtr loadPack(const QString& file, const QByteArray& stamp);
// Software renderer for icons and contact sheets: orthographic, z-buffered, lit, 2x2 AA. Straight alpha.
struct SoftView { float yaw=25,pitch=20; float cx=0,cy=0,cz=0,extent=1; int w=128,h=128; bool persp=false; };
std::vector<uint32_t> softRender(const ReplacementMesh&, const SoftView&);
MeshPtr meshFromModel(const nitro::Model&, const nitro::TexSet&, const nitro::TexSet* palettes=nullptr, int upscale=4);
MeshPtr makeTree(const nitro::Model*, const nitro::Texture& leaves, const nitro::Texture& trunk, const std::string& style, const QJsonObject& params);
}
