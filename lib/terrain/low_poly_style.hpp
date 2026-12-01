#pragma once

#include "raylib.h"
#include "render_style.hpp"

namespace terrain {

// Stylized look: flat (faceted) shading + the vertex-color height/slope ramp,
// lit by the simple directional shader. No textures.
class LowPolyStyle : public IRenderStyle {
 public:
  LowPolyStyle();
  ~LowPolyStyle() override;

  const char* name() const override { return "Low-Poly"; }
  Model build_model(const Heightmap& heightmap, Palette palette) override;
  void release_model(Model& model) override;
  void update_uniforms() override {}  // light set once at load; nothing per-frame

 private:
  Shader shader_{};
  Shader default_shader_{};  // raylib's default, restored before UnloadModel
};

}  // namespace terrain
