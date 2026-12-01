#include "terrain_scene.hpp"

#include <algorithm>

#include "rlgl.h"
#include "terrain/heightmap.hpp"
#include "terrain/low_poly_style.hpp"
#include "terrain/textured_style.hpp"

namespace {
// Palette is a property of the geology, not the render style: canyons are red
// rock, everything else uses the natural ramp.
terrain::Palette palette_for(terrain::TerrainType type) {
  return type == terrain::TerrainType::Canyon ? terrain::Palette::Desert : terrain::Palette::Natural;
}
}  // namespace

void TerrainScene::on_enter() {
  styles_.push_back(std::make_unique<terrain::LowPolyStyle>());
  styles_.push_back(std::make_unique<terrain::TexturedStyle>());
  style_index_ = 0;
  regenerate();
}

void TerrainScene::on_exit() {
  release_model();
  styles_.clear();  // each style's destructor frees its shader/textures
}

void TerrainScene::release_model() {
  if (!model_loaded_) {
    return;
  }
  style().release_model(model_);  // the style that built it must release it
  model_loaded_ = false;
}

void TerrainScene::regenerate() {
  release_model();
  const terrain::Heightmap hm = terrain::generate(type_, params_);
  model_ = style().build_model(hm, palette_for(type_));
  model_loaded_ = true;
}

void TerrainScene::on_update() {
  if (IsKeyPressed(KEY_TAB)) {  // next geometry
    const int next = (static_cast<int>(type_) + 1) % static_cast<int>(terrain::TerrainType::Count);
    type_ = static_cast<terrain::TerrainType>(next);
    regenerate();
  }
  if (IsKeyPressed(KEY_V)) {  // next render style
    release_model();          // release with the *current* style before switching
    style_index_ = (style_index_ + 1) % styles_.size();
    regenerate();
  }
  if (IsKeyPressed(KEY_R)) {
    params_.seed += 1u;
    regenerate();
  }
  if (IsKeyPressed(KEY_F)) {
    wireframe_ = !wireframe_;
  }
  if (IsKeyPressed(KEY_UP)) {
    params_.height_scale += 5.0f;
    regenerate();
  }
  if (IsKeyPressed(KEY_DOWN)) {
    params_.height_scale = std::max(5.0f, params_.height_scale - 5.0f);
    regenerate();
  }
}

void TerrainScene::on_draw_3d(const Camera3D& /*camera*/) {
  DrawGrid(40, 10.0f);
  if (!model_loaded_) {
    return;
  }
  style().update_uniforms();
  if (wireframe_) {
    rlEnableWireMode();
  }
  DrawModel(model_, Vector3{0.0f, 0.0f, 0.0f}, 1.0f, WHITE);
  if (wireframe_) {
    rlDisableWireMode();
  }
}

void TerrainScene::on_draw_2d() {
  DrawFPS(10, 10);
  DrawText(TextFormat("Terrain: %s   Style: %s   seed %u   height %.0f", terrain::terrain_type_name(type_),
                      style().name(), params_.seed, static_cast<double>(params_.height_scale)),
           10, 34, 20, DARKGRAY);
  DrawText("TAB geometry   V style   R reseed   F wireframe   UP/DOWN height", 10, 60, 18, GRAY);
}
