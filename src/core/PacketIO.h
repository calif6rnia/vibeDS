// Binary FramePacket dumps for tests and offline tools (.pkt).
#pragma once
#include <string>
#include "shared/FramePacket.h"
namespace duo {
bool savePacket(const FramePacket&, const std::string& path);
PacketPtr loadPacket(const std::string& path);
}
