#pragma once

#include <memory>

#include "fly_camera.hpp"
#include "scene.hpp"

// Owns the window, the shared fly-camera, and the active scene, and runs
// the input/update/render loop. It is generic: each module supplies its own
// initial scene, so Application knows nothing about any specific demo.
class Application {
public:
  explicit Application(std::unique_ptr<IScene> initial_scene);
  ~Application();

  void run();
  void set_scene(std::unique_ptr<IScene> scene);
  FlyCamera& camera() { return camera_; }

private:
  FlyCamera camera_;
  std::unique_ptr<IScene> scene_{nullptr};
};
