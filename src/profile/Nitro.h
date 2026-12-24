// Reader for Nitro file formats, working on the user's own cartridge image (read-only).
#pragma once
#include "../shared/FramePacket.h"
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>
namespace duo::nitro {
using Bytes = std::vector<uint8_t>;
struct Rom {
    Bytes data; std::map<std::string,int> files; std::string gameCode, title; int revision=0;
    bool open(const std::string& utf8Path, std::string* err);
    static bool readHeader(const std::string& utf8Path, std::string& code, std::string& title, int& rev, uint32_t& headerCrc);
    Bytes read(const std::string& name) const;               // decompressed ("LZ77" prefix, LZ10, LZ11)
    std::vector<std::string> glob(const std::string& pattern) const;
};
bool globMatch(std::string_view pattern, std::string_view s);  // * ? [abc] ; ** and * both cross '/'
Bytes decompress(const uint8_t* p, size_t n);                // returns a copy when not compressed
struct Texture { std::string name, palName; int w=0,h=0,format=0; uint32_t param=0; std::vector<uint32_t> rgba; TexPtr publish() const; };
struct RawTex { std::string name; uint32_t param=0; int w=0,h=0,format=0; const uint8_t* data=nullptr; size_t size=0; const uint8_t* idx=nullptr; size_t idxSize=0; };
struct RawPal { std::string name; const uint8_t* data=nullptr; size_t size=0; };
struct TexSet { std::vector<RawTex> tex; std::vector<RawPal> pal; };   // points into the source buffer
TexSet parseTex(const Bytes& file);
bool decode(const RawTex&, const RawPal*, Texture& out);
struct ModelVertex { float pos[3], normal[3], uv[2]; uint8_t color[3]; };
struct ModelPart { int material=0; std::string texture, palette; uint32_t texParam=0; std::vector<ModelVertex> v; /* triangle list */ };
struct Model { std::string name; std::vector<ModelPart> parts; std::vector<std::pair<std::string,std::string>> texPal; float min[3], max[3]; };
std::vector<Model> parseModels(const Bytes& file, bool geometry);
std::vector<std::pair<std::string,Bytes>> narc(const Bytes& file); // empty when not a NARC
// same 5->6->8 bit expansion as the emulated 3D engine, so hashes agree
inline uint32_t rgb15(uint16_t c){ auto e=[](uint32_t v){ v=v?v*2+1:0; return (v<<2)|(v>>4); }; return e(c&31)|(e((c>>5)&31)<<8)|(e((c>>10)&31)<<16)|0xFF000000u; }
}
