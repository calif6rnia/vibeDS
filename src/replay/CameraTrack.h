// Smooth camera path through keyframes, in parameter space. Pure functions. OWNER: replay.
#pragma once
#include <vector>
#include "ReplayFile.h"
namespace duo {
class CameraTrack {
public:
    // Monotone cubic (Fritsch-Carlson) per parameter: passes through each key, never overshoots, zero slope at both ends (ease).
    // Zoom is interpolated in log space and angles take the short way round.
    static CameraParams eval(const std::vector<CameraKey>& keys, double frame);
    static int  insert(std::vector<CameraKey>& keys, const CameraKey& k);   // replaces a key on the same frame; returns its index
    static void sort(std::vector<CameraKey>& keys);
};
}
