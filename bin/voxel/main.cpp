#include <memory>

#include "core/application.hpp"
#include "voxel_scene.hpp"

int main() {
  Application app(std::make_unique<VoxelScene>());
  // Frame the voxel block (centred on the origin, ~72 wide, ~32 tall).
  app.camera().camera().position = {70.0f, 60.0f, 70.0f};
  app.camera().look_at({0.0f, 12.0f, 0.0f});
  app.run();
  return 0;
}
