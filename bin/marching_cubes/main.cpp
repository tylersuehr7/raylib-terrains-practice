#include <memory>

#include "core/application.hpp"
#include "marching_cubes_scene.hpp"

int main() {
  Application app(std::make_unique<MarchingCubesScene>());
  app.camera().camera().position = {60.0f, 50.0f, 60.0f};
  app.camera().look_at({0.0f, 0.0f, 0.0f});
  app.run();
  return 0;
}
