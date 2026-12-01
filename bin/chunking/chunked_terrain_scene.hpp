#pragma once

#include <unordered_map>

#include "core/scene.hpp"
#include "raylib.h"

class ChunkedTerrainScene : public IScene {
 public:
  void on_enter() override;
  void on_exit() override;
  void on_update() override;
  void on_draw_3d(const Camera3D& camera) override;
  void on_draw_2d() override;

 private:
  static constexpr int kLodCount = 3;  // strides 1, 2, 4 (each coarser by 2x)

  struct Chunk {
    Model lods[kLodCount]{};  // one prebuilt mesh per LOD level
    Vector3 center{};         // world position to draw at
    int cx = 0, cz = 0;       // chunk grid coordinates
  };

  void ensure_chunk(int cx, int cz);          // generate if absent
  void update_streaming(Vector3 camera_pos);  // load near / free far
  void release_all();

  std::unordered_map<long long, Chunk> chunks_;  // keyed by packed (cx, cz)
  Shader shader_{};
  Shader default_shader_{};
  int new_this_frame_ = 0;
  int drawn_ = 0;
  int lod_counts_[kLodCount] = {0, 0, 0};  // how many chunks drawn at each LOD
};
