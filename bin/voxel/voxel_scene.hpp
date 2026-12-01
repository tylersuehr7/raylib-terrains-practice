#pragma once

#include "core/scene.hpp"
#include "raylib.h"

class VoxelScene : public IScene {
 public:
  void on_enter() override;
  void on_exit() override;
  void on_update() override;
  void on_draw_3d(const Camera3D& camera) override;
  void on_draw_2d() override;

 private:
  void regenerate();
  void release_model();

  Model model_{};
  Shader shader_{};
  Shader default_shader_{};
  bool model_loaded_ = false;
  bool greedy_ = true;  // start on the optimized mesher; press G to compare
  unsigned int seed_ = 1337;
  int triangle_count_ = 0;
};
