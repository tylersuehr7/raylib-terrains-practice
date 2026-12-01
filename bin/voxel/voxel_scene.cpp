#include "voxel_scene.hpp"

#include <cstring>
#include <vector>

#include "rlgl.h"
#include "terrain/lighting.hpp"
#include "terrain/noise.hpp"

namespace {

constexpr int kSizeX = 72;
constexpr int kSizeY = 40;
constexpr int kSizeZ = 72;
constexpr float kBaseHeight = 8.0f;
constexpr float kAmplitude = 22.0f;

int column_height(int x, int z, unsigned int seed) {
  const float n = terrain::fbm(x * 0.045f, z * 0.045f, seed, {5, 2.0f, 0.5f});
  const int h = static_cast<int>(kBaseHeight + n * kAmplitude);
  return h < 1 ? 1 : (h > kSizeY - 1 ? kSizeY - 1 : h);
}

// Three materials, keyed by depth below the column top.
int color_id(int y, int column_top) {
  if (y == column_top - 1) return 0;  // grass cap
  if (y >= column_top - 4) return 1;  // dirt
  return 2;                           // stone
}
Color color_from_id(int id) {
  switch (id) {
    case 0: return Color{96, 140, 74, 255};
    case 1: return Color{120, 92, 64, 255};
    default: return Color{116, 116, 122, 255};
  }
}

// Accumulates triangles. We assign each face its outward normal, so winding is
// irrelevant — the mesh draws with backface culling off (see on_draw_3d).
struct FaceMesh {
  std::vector<float> vertices;
  std::vector<float> normals;
  std::vector<unsigned char> colors;

  void quad(Vector3 a, Vector3 b, Vector3 c, Vector3 d, Vector3 n, Color col) {
    const Vector3 ring[4] = {a, b, c, d};
    const int tris[6] = {0, 1, 2, 0, 2, 3};
    for (int i : tris) {
      vertices.insert(vertices.end(), {ring[i].x, ring[i].y, ring[i].z});
      normals.insert(normals.end(), {n.x, n.y, n.z});
      colors.insert(colors.end(), {col.r, col.g, col.b, 255});
    }
  }
  int triangle_count() const { return static_cast<int>(vertices.size() / 9); }
};

// A voxel is solid if it sits below its column's surface; out-of-bounds is empty.
bool solid_at(const std::vector<int>& heights, int x, int y, int z) {
  if (x < 0 || x >= kSizeX || z < 0 || z >= kSizeZ || y < 0 || y >= kSizeY) return false;
  return y < heights[static_cast<size_t>(z) * kSizeX + x];
}

// --- Naive: one quad per exposed face. -----------------------------------------
void build_naive(const std::vector<int>& heights, FaceMesh& fm) {
  const float ox = -kSizeX * 0.5f;
  const float oz = -kSizeZ * 0.5f;
  for (int z = 0; z < kSizeZ; ++z) {
    for (int x = 0; x < kSizeX; ++x) {
      const int top = heights[static_cast<size_t>(z) * kSizeX + x];
      for (int y = 0; y < top; ++y) {
        const Color col = color_from_id(color_id(y, top));
        const float px = ox + x, py = static_cast<float>(y), pz = oz + z;
        const Vector3 c000 = {px, py, pz}, c100 = {px + 1, py, pz};
        const Vector3 c010 = {px, py + 1, pz}, c110 = {px + 1, py + 1, pz};
        const Vector3 c001 = {px, py, pz + 1}, c101 = {px + 1, py, pz + 1};
        const Vector3 c011 = {px, py + 1, pz + 1}, c111 = {px + 1, py + 1, pz + 1};
        if (!solid_at(heights, x + 1, y, z)) fm.quad(c100, c110, c111, c101, {1, 0, 0}, col);
        if (!solid_at(heights, x - 1, y, z)) fm.quad(c000, c001, c011, c010, {-1, 0, 0}, col);
        if (!solid_at(heights, x, y + 1, z)) fm.quad(c010, c011, c111, c110, {0, 1, 0}, col);
        if (!solid_at(heights, x, y, z + 1)) fm.quad(c001, c101, c111, c011, {0, 0, 1}, col);
        if (!solid_at(heights, x, y, z - 1)) fm.quad(c000, c010, c110, c100, {0, 0, -1}, col);
      }
    }
  }
}

// --- Greedy: merge coplanar same-material faces into rectangles. ---------------
// Classic sweep: for each of the 3 axes, slice the volume, build a 2D "mask" of
// exposed faces in that slice (signed by orientation + material), then peel off
// maximal rectangles from the mask.
void build_greedy(const std::vector<int>& heights, FaceMesh& fm) {
  const int dims[3] = {kSizeX, kSizeY, kSizeZ};
  const float off[3] = {-kSizeX * 0.5f, 0.0f, -kSizeZ * 0.5f};
  const auto cid = [&](int x, int y, int z) { return color_id(y, heights[static_cast<size_t>(z) * kSizeX + x]); };

  for (int d = 0; d < 3; ++d) {
    const int u = (d + 1) % 3;
    const int v = (d + 2) % 3;
    int x[3] = {0, 0, 0};
    int q[3] = {0, 0, 0};
    q[d] = 1;
    std::vector<int> mask(static_cast<size_t>(dims[u]) * dims[v]);

    for (x[d] = -1; x[d] < dims[d];) {
      // Build the mask comparing voxel x with its +d neighbour. The sign marks
      // which side is solid (so the face points outward); the magnitude is the
      // material id + 1, so only same-material faces merge.
      int n = 0;
      for (x[v] = 0; x[v] < dims[v]; ++x[v]) {
        for (x[u] = 0; x[u] < dims[u]; ++x[u]) {
          const bool a = (x[d] >= 0) && solid_at(heights, x[0], x[1], x[2]);
          const bool b = (x[d] < dims[d] - 1) && solid_at(heights, x[0] + q[0], x[1] + q[1], x[2] + q[2]);
          if (a == b) {
            mask[n] = 0;
          } else if (a) {
            mask[n] = cid(x[0], x[1], x[2]) + 1;
          } else {
            mask[n] = -(cid(x[0] + q[0], x[1] + q[1], x[2] + q[2]) + 1);
          }
          ++n;
        }
      }

      ++x[d];

      // Peel maximal rectangles out of the mask.
      n = 0;
      for (int j = 0; j < dims[v]; ++j) {
        for (int i = 0; i < dims[u];) {
          const int c = mask[n];
          if (c == 0) {
            ++i;
            ++n;
            continue;
          }
          int w = 1;
          while (i + w < dims[u] && mask[n + w] == c) ++w;
          int h = 1;
          bool done = false;
          while (j + h < dims[v]) {
            for (int k = 0; k < w; ++k) {
              if (mask[n + k + h * dims[u]] != c) {
                done = true;
                break;
              }
            }
            if (done) break;
            ++h;
          }

          // Build the merged quad spanning w along u and h along v at plane x[d].
          int base[3];
          base[d] = x[d];
          base[u] = i;
          base[v] = j;
          int du[3] = {0, 0, 0};
          du[u] = w;
          int dv[3] = {0, 0, 0};
          dv[v] = h;
          const auto corner = [&](int a0, int a1) {
            const int g0 = base[0] + a0 * du[0] + a1 * dv[0];
            const int g1 = base[1] + a0 * du[1] + a1 * dv[1];
            const int g2 = base[2] + a0 * du[2] + a1 * dv[2];
            return Vector3{g0 + off[0], g1 + off[1], g2 + off[2]};
          };
          Vector3 nrm = {0, 0, 0};
          const float s = (c > 0) ? 1.0f : -1.0f;
          if (d == 0) nrm.x = s; else if (d == 1) nrm.y = s; else nrm.z = s;
          const Color col = color_from_id((c > 0 ? c : -c) - 1);
          fm.quad(corner(0, 0), corner(1, 0), corner(1, 1), corner(0, 1), nrm, col);

          for (int l = 0; l < h; ++l) {
            for (int k = 0; k < w; ++k) {
              mask[n + k + l * dims[u]] = 0;
            }
          }
          i += w;
          n += w;
        }
      }
    }
  }
}

}  // namespace

void VoxelScene::on_enter() {
  shader_ = terrain::load_directional_light_shader();
  regenerate();
}

void VoxelScene::on_exit() {
  release_model();
  UnloadShader(shader_);
}

void VoxelScene::release_model() {
  if (!model_loaded_) {
    return;
  }
  model_.materials[0].shader = default_shader_;
  UnloadModel(model_);
  model_loaded_ = false;
}

void VoxelScene::regenerate() {
  release_model();

  std::vector<int> heights(static_cast<size_t>(kSizeX) * kSizeZ);
  for (int z = 0; z < kSizeZ; ++z) {
    for (int x = 0; x < kSizeX; ++x) {
      heights[static_cast<size_t>(z) * kSizeX + x] = column_height(x, z, seed_);
    }
  }

  FaceMesh fm;
  if (greedy_) {
    build_greedy(heights, fm);
  } else {
    build_naive(heights, fm);
  }

  const int vertex_count = static_cast<int>(fm.vertices.size() / 3);
  Mesh mesh = {};
  mesh.vertexCount = vertex_count;
  mesh.triangleCount = vertex_count / 3;
  mesh.vertices = static_cast<float*>(MemAlloc(static_cast<unsigned int>(fm.vertices.size() * sizeof(float))));
  mesh.normals = static_cast<float*>(MemAlloc(static_cast<unsigned int>(fm.normals.size() * sizeof(float))));
  mesh.colors = static_cast<unsigned char*>(MemAlloc(static_cast<unsigned int>(fm.colors.size())));
  std::memcpy(mesh.vertices, fm.vertices.data(), fm.vertices.size() * sizeof(float));
  std::memcpy(mesh.normals, fm.normals.data(), fm.normals.size() * sizeof(float));
  std::memcpy(mesh.colors, fm.colors.data(), fm.colors.size());
  UploadMesh(&mesh, false);

  model_ = LoadModelFromMesh(mesh);
  default_shader_ = model_.materials[0].shader;
  model_.materials[0].shader = shader_;
  model_loaded_ = true;
  triangle_count_ = mesh.triangleCount;
  TraceLog(LOG_INFO, "voxels: %s mesher -> %d triangles", greedy_ ? "greedy" : "naive", triangle_count_);
}

void VoxelScene::on_update() {
  if (IsKeyPressed(KEY_G)) {
    greedy_ = !greedy_;
    regenerate();
  }
  if (IsKeyPressed(KEY_R)) {
    seed_ += 1u;
    regenerate();
  }
}

void VoxelScene::on_draw_3d(const Camera3D& /*camera*/) {
  if (!model_loaded_) {
    return;
  }
  rlDisableBackfaceCulling();
  DrawModel(model_, Vector3{0.0f, 0.0f, 0.0f}, 1.0f, WHITE);
  rlEnableBackfaceCulling();
}

void VoxelScene::on_draw_2d() {
  DrawFPS(10, 10);
  DrawText(TextFormat("Voxels   %dx%dx%d   mesher: %s   %d triangles", kSizeX, kSizeY, kSizeZ,
                      greedy_ ? "GREEDY" : "naive", triangle_count_),
           10, 34, 20, DARKGRAY);
  DrawText("G toggle naive/greedy mesher   R reseed", 10, 60, 18, GRAY);
}
