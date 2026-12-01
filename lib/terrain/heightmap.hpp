#pragma once

#include <vector>

#include "raylib.h"

namespace terrain {

// A 2D grid of height values — the data model behind every heightmap terrain.
// It knows nothing about rendering; turning it into triangles is the mesh
// builder's job (see terrain_mesh.hpp). Heights are in world units.
class Heightmap {
 public:
  Heightmap(int width, int depth);

  int width() const { return width_; }
  int depth() const { return depth_; }

  // Read/write a single cell. Indices are clamped to the grid, so callers
  // (e.g. normal estimation at the edges) never read out of bounds.
  float at(int x, int z) const;
  void set(int x, int z, float height);

  float min_height() const { return min_; }
  float max_height() const { return max_; }
  // Call after a batch of set()s to refresh min/max (used for color ramps).
  void recompute_bounds();

  // Bilinearly interpolated height at continuous grid coordinates. This is what
  // you'd use to place a character *on* the terrain between vertices.
  float sample(float x, float z) const;

  // Surface normal at a cell via central differences. cell_size is the world
  // distance between adjacent samples; it must match the mesh's spacing or
  // lighting will look too flat or too steep.
  Vector3 normal_at(int x, int z, float cell_size) const;

 private:
  int index(int x, int z) const { return z * width_ + x; }
  int clampi(int v, int lo, int hi) const;

  int width_;
  int depth_;
  float min_ = 0.0f;
  float max_ = 0.0f;
  std::vector<float> heights_;
};

}  // namespace terrain
