#pragma once

#include <cstddef>
#include <memory>
#include <vector>

#include "raylib.h"
#include "core/scene.hpp"
#include "terrain/generators.hpp"
#include "terrain/render_style.hpp"

class TerrainScene : public IScene {
 public:
  void on_enter() override;
  void on_exit() override;
  void on_update() override;
  void on_draw_3d(const Camera3D& camera) override;
  void on_draw_2d() override;

 private:
  void regenerate();
  void release_model();
  terrain::IRenderStyle& style() { return *styles_[style_index_]; }

  terrain::TerrainType type_ = terrain::TerrainType::Canyon;
  terrain::GenParams params_{};

  std::vector<std::unique_ptr<terrain::IRenderStyle>> styles_;
  std::size_t style_index_ = 0;

  Model model_{};
  bool model_loaded_ = false;
  bool wireframe_ = false;
};
