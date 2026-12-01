#pragma once

#include "raylib.h"
#include "terrain_mesh.hpp"

namespace terrain {

class Heightmap;

// Strategy interface for *how terrain looks* — independent of *what it is*
// (the geometry, chosen by TerrainType). A style owns its shader and any
// textures and decides how to mesh + shade a heightmap. Swapping styles
// is just swapping which IRenderStyle the scene points at.
class IRenderStyle {
 public:
  virtual ~IRenderStyle() = default;

  virtual const char* name() const = 0;
  virtual Model build_model(const Heightmap& heightmap, Palette palette) = 0;
  virtual void release_model(Model& model) = 0;
  virtual void update_uniforms() = 0;
};

}  // namespace terrain
