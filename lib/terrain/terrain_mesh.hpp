#pragma once

#include "raylib.h"

namespace terrain {

class Heightmap;

// Albedo color schemes baked into the vertex colors.
enum class Palette {
  Natural,  // sand -> grass -> rock -> snow
  Desert    // canyon floor -> red rock -> ochre -> pale sandstone (Wild West)
};

struct MeshParams {
  float cell_size = 1.5f;  // world units between adjacent grid samples

  // Flat (faceted) shading vs. smooth. Flat builds a NON-indexed mesh where each
  // triangle gets its own three vertices carrying the face normal — that's the
  // "low-poly" facet look. It costs ~6x the vertices but, being non-indexed,
  // has no 16-bit index limit. Smooth shares vertices and averages normals.
  bool flat_shading = false;

  Palette palette = Palette::Natural;
};

// Build a renderable, lit-ready raylib Mesh from a heightmap. The mesh is
// centred on the origin and carries normals, UVs, and a height+slope color ramp.
//
// Ownership: the returned Mesh owns GPU + CPU buffers. Hand it to
// LoadModelFromMesh and free it via UnloadModel (or UnloadMesh directly).
//
// LIMIT (smooth/indexed only): raylib mesh indices are unsigned short (16-bit),
// so vertex count width*depth must be <= 65535. generate() caps the grid at
// 254x254. Flat shading is non-indexed and not subject to this.
Mesh build_mesh(const Heightmap& heightmap, const MeshParams& params);

}  // namespace terrain
