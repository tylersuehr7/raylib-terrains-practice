#include <memory>

#include "core/application.hpp"
#include "chunked_terrain_scene.hpp"

int main() {
  Application app(std::make_unique<ChunkedTerrainScene>());
  // Start low and inside the world so you can fly and watch chunks cull.
  app.camera().camera().position = {0.0f, 120.0f, 260.0f};
  app.camera().look_at({0.0f, 0.0f, 0.0f});
  app.run();
  return 0;
}
