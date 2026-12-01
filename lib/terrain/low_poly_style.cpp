#include "low_poly_style.hpp"

#include "heightmap.hpp"
#include "lighting.hpp"
#include "terrain_mesh.hpp"

namespace terrain {
namespace {
constexpr float kCellSize = 1.5f;
}

LowPolyStyle::LowPolyStyle() { shader_ = load_directional_light_shader(); }

LowPolyStyle::~LowPolyStyle() { UnloadShader(shader_); }

Model LowPolyStyle::build_model(const Heightmap& heightmap, Palette palette) {
  MeshParams params;
  params.cell_size = kCellSize;
  params.flat_shading = true;  // the faceted look
  params.palette = palette;

  Model model = LoadModelFromMesh(build_mesh(heightmap, params));
  default_shader_ = model.materials[0].shader;  // remember raylib's default
  model.materials[0].shader = shader_;          // draw with our lighting shader
  return model;
}

void LowPolyStyle::release_model(Model& model) {
  model.materials[0].shader = default_shader_;  // detach ours so it isn't freed
  UnloadModel(model);
}

}  // namespace terrain
