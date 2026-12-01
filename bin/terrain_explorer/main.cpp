#include <memory>

#include "core/application.hpp"
#include "terrain_scene.hpp"

int main() {
  Application app(std::make_unique<TerrainScene>());
  app.run();
  return 0;
}
