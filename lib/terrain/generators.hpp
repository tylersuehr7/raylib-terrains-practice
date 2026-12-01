#pragma once

#include <cstdint>

#include "heightmap.hpp"

namespace terrain {

// The distinct terrain *styles* this sandbox can produce. Each one is a
// different recipe over the same noise primitives — comparing their
// implementations in generators.cpp is the whole point of this module.
enum class TerrainType {
  Plains,        // nearly flat, gentle undulation
  RollingHills,  // textbook fBm
  Mountains,     // ridged multifractal, sharp peaks
  Mesa,          // terraced plateaus (quantized height)
  Island,        // fBm shaped by a radial falloff
  Dunes,         // directional sine ridges warped by noise
  Canyon,        // Wild West: terraced desert plateau carved by winding canyons
  Count          // sentinel for cycling — keep last
};

const char* terrain_type_name(TerrainType type);

struct GenParams {
  // Grid resolution. Capped because raylib mesh indices are 16-bit: a grid
  // bigger than ~254x254 overflows unsigned short (see terrain_mesh.hpp).
  int width = 200;
  int depth = 200;
  uint32_t seed = 1337;
  float frequency = 1.0f / 96.0f;  // base noise frequency, in cycles per cell
  float height_scale = 45.0f;      // peak vertical extent in world units
};

// Fill and return a heightmap for the requested style. Bounds are recomputed
// before returning, so min_height()/max_height() are ready for color ramps.
Heightmap generate(TerrainType type, const GenParams& params);

}  // namespace terrain
