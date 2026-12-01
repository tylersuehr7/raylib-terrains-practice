#include "blender_scene.hpp"

#include <filesystem>

#include "raymath.h"
#include "terrain/generators.hpp"
#include "terrain/heightmap.hpp"
#include "terrain/terrain_mesh.hpp"

namespace {

constexpr const char* kModelPath = PROJECT_ASSET_DIR "/blender/terrain_export.obj";

// A minimal lit shader for *imported* meshes. Unlike the terrain shader, it
// shades from a uniform albedo (not vertex colors), because .obj/.glb files
// carry positions/UVs/normals but typically no per-vertex color.
constexpr const char* kVertexShader = R"(
#version 330
in vec3 vertexPosition;
in vec3 vertexNormal;
uniform mat4 mvp;
uniform mat4 matNormal;
out vec3 fragNormal;
void main() {
    fragNormal = normalize(vec3(matNormal * vec4(vertexNormal, 0.0)));
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)";

constexpr const char* kFragmentShader = R"(
#version 330
in vec3 fragNormal;
uniform vec3 lightDir;
uniform vec3 albedo;
uniform vec3 ambient;
out vec4 finalColor;
void main() {
    float d = max(dot(normalize(fragNormal), normalize(lightDir)), 0.0);
    finalColor = vec4(albedo * (ambient + vec3(d)), 1.0);
}
)";

// Stand-in for a Blender export: bake a procedural terrain mesh to .obj once.
void ensure_exported_model() {
  if (FileExists(kModelPath)) {
    return;
  }
  std::filesystem::create_directories(PROJECT_ASSET_DIR "/blender");

  terrain::GenParams params;
  params.seed = 7;
  const terrain::Heightmap hm = terrain::generate(terrain::TerrainType::RollingHills, params);
  Mesh mesh = terrain::build_mesh(hm, {/*cell_size*/ 1.5f});
  ExportMesh(mesh, kModelPath);  // writes positions, UVs, normals (.obj has no vertex colors)
  UnloadMesh(mesh);
}

}  // namespace

void BlenderScene::on_enter() {
  ensure_exported_model();

  shader_ = LoadShaderFromMemory(kVertexShader, kFragmentShader);
  const Vector3 light_dir = Vector3Normalize({0.45f, 0.8f, 0.35f});
  SetShaderValue(shader_, GetShaderLocation(shader_, "lightDir"), &light_dir, SHADER_UNIFORM_VEC3);
  const Vector3 albedo = {0.62f, 0.55f, 0.42f};  // dry-grass tan
  SetShaderValue(shader_, GetShaderLocation(shader_, "albedo"), &albedo, SHADER_UNIFORM_VEC3);
  const Vector3 ambient = {0.30f, 0.31f, 0.34f};
  SetShaderValue(shader_, GetShaderLocation(shader_, "ambient"), &ambient, SHADER_UNIFORM_VEC3);

  // The real lesson: load an authored mesh from disk.
  // NOTE: Blender is Z-up, raylib is Y-up. Exporting glTF from Blender with
  // "+Y up" handles it; otherwise rotate the model -90° about X on load.
  model_ = LoadModel(kModelPath);
  if (model_.meshCount > 0) {
    default_shader_ = model_.materials[0].shader;
    model_.materials[0].shader = shader_;
    loaded_ = true;
    triangle_count_ = model_.meshes[0].triangleCount;
  }
}

void BlenderScene::on_exit() {
  if (loaded_) {
    model_.materials[0].shader = default_shader_;  // detach before unload
    UnloadModel(model_);
    loaded_ = false;
  }
  UnloadShader(shader_);
}

void BlenderScene::on_update() {}

void BlenderScene::on_draw_3d(const Camera3D& /*camera*/) {
  DrawGrid(40, 10.0f);
  if (loaded_) {
    DrawModel(model_, Vector3{0.0f, 0.0f, 0.0f}, 1.0f, WHITE);
  }
}

void BlenderScene::on_draw_2d() {
  DrawFPS(10, 10);
  if (loaded_) {
    DrawText(TextFormat("Blender import   loaded %s   %d triangles", GetFileName(kModelPath),
                        triangle_count_),
             10, 34, 20, DARKGRAY);
  } else {
    DrawText("Blender import   FAILED to load model", 10, 34, 20, MAROON);
  }
  DrawText("Drop a Blender .glb in assets/blender/ and point kModelPath at it", 10, 60, 18, GRAY);
}
