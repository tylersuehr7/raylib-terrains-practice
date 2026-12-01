#pragma once

#include "raylib.h"
#include "render_style.hpp"

namespace terrain {

// Realistic look: smooth shading + two tiled PBR materials (albedo + normal)
// splatted by terrain slope — sandy gravel on flats, red laterite on cliffs.
// Falls back to generated textures if a file is missing, so it always runs.
class TexturedStyle : public IRenderStyle {
 public:
  TexturedStyle();
  ~TexturedStyle() override;

  const char* name() const override { return "Textured"; }
  Model build_model(const Heightmap& heightmap, Palette palette) override;
  void release_model(Model& model) override;
  void update_uniforms() override;

 private:
  // textures_[i] is bound to material-map slot i (sampler "texture{i}"):
  //   0 = flat albedo, 1 = steep albedo, 2 = flat normal, 3 = steep normal.
  static constexpr int kTextureCount = 4;

  Shader shader_{};
  Texture2D textures_[kTextureCount] = {};
  int uv_scale_loc_ = -1;
  float uv_scale_ = 48.0f;  // texture repeats across the terrain

  // raylib defaults captured per build, restored before UnloadModel so none of
  // the style's owned textures/shader are freed with the model.
  Shader default_shader_{};
  Texture2D default_maps_[kTextureCount] = {};
};

}  // namespace terrain
