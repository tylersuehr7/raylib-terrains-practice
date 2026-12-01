#pragma once

#include "core/scene.hpp"
#include "raylib.h"

// Blender → game (model loading pipeline).
//
// Demonstrates loading an *authored* mesh from disk with LoadModel and lighting
// it. Because the repo ships no Blender file, on first run we generate a terrain
// mesh and ExportMesh it to assets/blender/ (standing in for a DCC export), then
// load that file back. Drop a real Blender `.glb` next to it and point
// kModelPath at it to use your own.
class BlenderScene : public IScene {
 public:
  void on_enter() override;
  void on_exit() override;
  void on_update() override;
  void on_draw_3d(const Camera3D& camera) override;
  void on_draw_2d() override;

 private:
  Model model_{};
  Shader shader_{};
  Shader default_shader_{};
  bool loaded_ = false;
  int triangle_count_ = 0;
};
