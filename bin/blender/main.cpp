#include <memory>

#include "core/application.hpp"
#include "blender_scene.hpp"

int main() {
  Application app(std::make_unique<BlenderScene>());
  app.run();
  return 0;
}
