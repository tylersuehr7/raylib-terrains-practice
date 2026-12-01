#include "application.hpp"

#include <memory>

#include "raylib.h"

namespace {
  constexpr int kWindowWidth = 1280;
  constexpr int kWindowHeight = 720;
  constexpr int kFpsCap = 60;
}

Application::Application(std::unique_ptr<IScene> initial_scene) {
  InitWindow(kWindowWidth, kWindowHeight, "Terrain Practice");
  SetTargetFPS(kFpsCap);
  SetExitKey(KEY_NULL);  // ESC is free for scenes (e.g. back-to-menu), not quit.

  // Default starting pose; a module can reframe via camera() after construction.
  camera_.camera().position = {180.0f, 140.0f, 180.0f};
  camera_.look_at({0.0f, 20.0f, 0.0f});

  set_scene(std::move(initial_scene));
}

Application::~Application() {
  CloseWindow();
}

void Application::run() {
  while (!WindowShouldClose()) {
    const float dt = GetFrameTime();

    camera_.update(dt);
    if (scene_) {
      scene_->on_update();
    }

    BeginDrawing();
    ClearBackground(SKYBLUE);

    BeginMode3D(camera_.camera());
    if (scene_) {
      scene_->on_draw_3d(camera_.camera());
    }
    EndMode3D();

    if (scene_) {
      scene_->on_draw_2d();
    }
    EndDrawing();
  }

  // Release the active scene's GPU resources while the GL context is still
  // alive — CloseWindow() runs in the destructor, after run() returns.
  if (scene_) {
    scene_->on_exit();
    scene_.reset();
  }
}

void Application::set_scene(std::unique_ptr<IScene> scene) {
  if (!scene) { return; }

  // Exit the currently shown scene first.
  if (scene_) {
    scene_->on_exit();
  }

  scene_ = std::move(scene);
  scene_->on_enter();
}
