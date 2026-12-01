#include "marching_cubes_scene.hpp"

#include <cmath>
#include <cstring>
#include <vector>

#include "mc_tables.hpp"
#include "raymath.h"
#include "terrain/lighting.hpp"
#include "terrain/noise.hpp"

namespace {

// Grid resolution and spacing. World is centred on the origin.
constexpr int kCx = 56, kCy = 44, kCz = 56;  // cells per axis
constexpr float kVox = 1.2f;                  // world units per cell
constexpr float kOffX = -kCx * kVox * 0.5f;
constexpr float kOffY = -kCy * kVox * 0.5f;
constexpr float kOffZ = -kCz * kVox * 0.5f;

// Surface shaping.
constexpr float kSurfAmp = 18.0f;    // vertical extent of the base surface
constexpr float kSurfFreq = 0.03f;   // 2D rolling frequency
constexpr float kOverhang = 8.0f;    // strength of the 3D perturbation (caves/overhangs)
constexpr float kField3Freq = 0.06f;

// --- 3D value noise (the 2D one in terrain/noise.hpp can't make overhangs). ----
float hash3(int x, int y, int z, unsigned int seed) {
  unsigned int h = seed + 0x9E3779B9u;
  h ^= static_cast<unsigned int>(x) * 0x85EBCA6Bu;
  h = (h ^ (h >> 13)) * 0xC2B2AE35u;
  h ^= static_cast<unsigned int>(y) * 0x27D4EB2Fu;
  h = (h ^ (h >> 15)) * 0x165667B1u;
  h ^= static_cast<unsigned int>(z) * 0x9E3779B9u;
  h ^= h >> 13;
  return static_cast<float>(h & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
}
float smoother(float t) { return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f); }
float lerpf(float a, float b, float t) { return a + (b - a) * t; }

float value_noise3(float x, float y, float z, unsigned int seed) {
  const int x0 = static_cast<int>(std::floor(x)), y0 = static_cast<int>(std::floor(y)),
            z0 = static_cast<int>(std::floor(z));
  const float fx = smoother(x - x0), fy = smoother(y - y0), fz = smoother(z - z0);
  const auto c = [&](int i, int j, int k) { return hash3(x0 + i, y0 + j, z0 + k, seed); };
  const float x00 = lerpf(c(0, 0, 0), c(1, 0, 0), fx), x10 = lerpf(c(0, 1, 0), c(1, 1, 0), fx);
  const float x01 = lerpf(c(0, 0, 1), c(1, 0, 1), fx), x11 = lerpf(c(0, 1, 1), c(1, 1, 1), fx);
  return lerpf(lerpf(x00, x10, fy), lerpf(x01, x11, fy), fz);
}
float fbm3(float x, float y, float z, unsigned int seed) {
  float a = 1.0f, f = 1.0f, sum = 0.0f, norm = 0.0f;
  for (int i = 0; i < 3; ++i) {
    sum += value_noise3(x * f, y * f, z * f, seed + i * 1013u) * a;
    norm += a;
    a *= 0.5f;
    f *= 2.0f;
  }
  return sum / norm;
}

// The scalar field: > 0 is solid, the surface is the 0 isolevel.
float density(float wx, float wy, float wz, unsigned int seed) {
  const float surface = kSurfAmp * (terrain::fbm(wx * kSurfFreq, wz * kSurfFreq, seed, {5, 2.0f, 0.5f}) - 0.5f);
  float d = surface - wy;                                                       // heightfield base
  d += kOverhang * (fbm3(wx * kField3Freq, wy * kField3Freq, wz * kField3Freq, seed) - 0.5f);  // 3D detail
  return d;
}

Color lerp_color(Color a, Color b, float t) {
  t = t < 0 ? 0 : (t > 1 ? 1 : t);
  return Color{static_cast<unsigned char>(a.r + (b.r - a.r) * t), static_cast<unsigned char>(a.g + (b.g - a.g) * t),
               static_cast<unsigned char>(a.b + (b.b - a.b) * t), 255};
}
Color height_color(float y) {
  const float t = (y - kOffY) / (kCy * kVox);  // 0 bottom .. 1 top
  if (t < 0.5f) return lerp_color(Color{86, 118, 72, 255}, Color{110, 100, 84, 255}, t / 0.5f);
  return lerp_color(Color{110, 100, 84, 255}, Color{236, 238, 242, 255}, (t - 0.5f) / 0.5f);
}

struct TriMesh {
  std::vector<float> pos, nrm;
  std::vector<unsigned char> col;
  void vertex(Vector3 p, Vector3 n, Color c) {
    pos.insert(pos.end(), {p.x, p.y, p.z});
    nrm.insert(nrm.end(), {n.x, n.y, n.z});
    col.insert(col.end(), {c.r, c.g, c.b, 255});
  }
};

// Outward normal = -gradient(density) (points from solid toward empty).
Vector3 surface_normal(Vector3 p, unsigned int seed) {
  const float e = kVox * 0.5f;
  const float gx = density(p.x + e, p.y, p.z, seed) - density(p.x - e, p.y, p.z, seed);
  const float gy = density(p.x, p.y + e, p.z, seed) - density(p.x, p.y - e, p.z, seed);
  const float gz = density(p.x, p.y, p.z + e, seed) - density(p.x, p.y, p.z - e, seed);
  return Vector3Normalize({-gx, -gy, -gz});
}

}  // namespace

void MarchingCubesScene::on_enter() {
  shader_ = terrain::load_directional_light_shader();
  regenerate();
}

void MarchingCubesScene::on_exit() {
  release_model();
  UnloadShader(shader_);
}

void MarchingCubesScene::release_model() {
  if (!model_loaded_) {
    return;
  }
  model_.materials[0].shader = default_shader_;
  UnloadModel(model_);
  model_loaded_ = false;
}

void MarchingCubesScene::regenerate() {
  release_model();

  // Precompute the density at every grid corner so each is evaluated once.
  const int nx = kCx + 1, ny = kCy + 1, nz = kCz + 1;
  std::vector<float> field(static_cast<size_t>(nx) * ny * nz);
  const auto idx = [&](int i, int j, int k) { return (static_cast<size_t>(k) * ny + j) * nx + i; };
  for (int k = 0; k < nz; ++k)
    for (int j = 0; j < ny; ++j)
      for (int i = 0; i < nx; ++i)
        field[idx(i, j, k)] = density(kOffX + i * kVox, kOffY + j * kVox, kOffZ + k * kVox, seed_);

  // Local corner offsets, matching the table's corner numbering (see mc_tables).
  static constexpr int kDi[8] = {0, 1, 1, 0, 0, 1, 1, 0};
  static constexpr int kDj[8] = {0, 0, 0, 0, 1, 1, 1, 1};
  static constexpr int kDk[8] = {0, 0, 1, 1, 0, 0, 1, 1};

  TriMesh tm;
  for (int k = 0; k < kCz; ++k) {
    for (int j = 0; j < kCy; ++j) {
      for (int i = 0; i < kCx; ++i) {
        // Sign of each corner -> cube index.
        float val[8];
        Vector3 pos[8];
        int cube_index = 0;
        for (int c = 0; c < 8; ++c) {
          val[c] = field[idx(i + kDi[c], j + kDj[c], k + kDk[c])];
          pos[c] = {kOffX + (i + kDi[c]) * kVox, kOffY + (j + kDj[c]) * kVox, kOffZ + (k + kDk[c]) * kVox};
          if (val[c] > 0.0f) cube_index |= (1 << c);
        }
        const int edges = mc::kEdgeTable[cube_index];
        if (edges == 0) {
          continue;  // wholly inside or outside
        }

        // Interpolate a vertex on each crossed edge.
        Vector3 vert[12];
        for (int e = 0; e < 12; ++e) {
          if (!(edges & (1 << e))) continue;
          const int a = mc::kEdgeCorners[e][0], b = mc::kEdgeCorners[e][1];
          const float da = val[a], db = val[b];
          const float t = (std::fabs(db - da) > 1e-6f) ? (-da / (db - da)) : 0.5f;
          vert[e] = Vector3Lerp(pos[a], pos[b], t);
        }

        // Emit triangles (edge triples, -1 terminated).
        for (int t = 0; mc::kTriTable[cube_index][t] != -1; t += 3) {
          for (int v = 0; v < 3; ++v) {
            const Vector3 p = vert[mc::kTriTable[cube_index][t + v]];
            tm.vertex(p, surface_normal(p, seed_), height_color(p.y));
          }
        }
      }
    }
  }

  const int vertex_count = static_cast<int>(tm.pos.size() / 3);
  Mesh mesh = {};
  mesh.vertexCount = vertex_count;
  mesh.triangleCount = vertex_count / 3;
  mesh.vertices = static_cast<float*>(MemAlloc(static_cast<unsigned int>(tm.pos.size() * sizeof(float))));
  mesh.normals = static_cast<float*>(MemAlloc(static_cast<unsigned int>(tm.nrm.size() * sizeof(float))));
  mesh.colors = static_cast<unsigned char*>(MemAlloc(static_cast<unsigned int>(tm.col.size())));
  std::memcpy(mesh.vertices, tm.pos.data(), tm.pos.size() * sizeof(float));
  std::memcpy(mesh.normals, tm.nrm.data(), tm.nrm.size() * sizeof(float));
  std::memcpy(mesh.colors, tm.col.data(), tm.col.size());
  UploadMesh(&mesh, false);

  model_ = LoadModelFromMesh(mesh);
  default_shader_ = model_.materials[0].shader;
  model_.materials[0].shader = shader_;
  model_loaded_ = true;
  triangle_count_ = mesh.triangleCount;
  TraceLog(LOG_INFO, "marching cubes: %d triangles", triangle_count_);
}

void MarchingCubesScene::on_update() {
  if (IsKeyPressed(KEY_R)) {
    seed_ += 1u;
    regenerate();
  }
}

void MarchingCubesScene::on_draw_3d(const Camera3D& /*camera*/) {
  if (model_loaded_) {
    DrawModel(model_, Vector3{0.0f, 0.0f, 0.0f}, 1.0f, WHITE);
  }
}

void MarchingCubesScene::on_draw_2d() {
  DrawFPS(10, 10);
  DrawText(TextFormat("Marching Cubes   %dx%dx%d grid   %d triangles", kCx, kCy, kCz,
                      triangle_count_),
           10, 34, 20, DARKGRAY);
  DrawText("Smooth isosurface from a 3D density field (note the overhangs)   R reseed", 10, 60, 18, GRAY);
}
