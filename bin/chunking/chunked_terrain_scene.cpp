#include "chunked_terrain_scene.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

#include "raymath.h"
#include "rlgl.h"
#include "terrain/lighting.hpp"
#include "terrain/noise.hpp"

namespace {

constexpr int kRes = 65;         // vertices per side at LOD0 (64 cells; divisible by 1/2/4)
constexpr float kCell = 2.0f;    // world units between LOD0 samples
constexpr float kFreq = 0.012f;  // noise frequency in world space
constexpr float kAmp = 70.0f;    // height amplitude
constexpr int kStreamRadius = 4;     // load chunks within this many chunks of the camera
constexpr int kMaxNewPerFrame = 3;   // cap generation so streaming never hitches hard

constexpr float kChunkSpan = (kRes - 1) * kCell;  // world width of a chunk (LOD-independent)
constexpr float kHalfSpan = kChunkSpan * 0.5f;
constexpr int kLodStride[3] = {1, 2, 4};

long long chunk_key(int cx, int cz) {
  return (static_cast<long long>(static_cast<unsigned int>(cx)) << 32) | static_cast<unsigned int>(cz);
}

float height_at(float wx, float wz, unsigned int seed) {
  return kAmp * terrain::fbm(wx * kFreq, wz * kFreq, seed, {6, 2.0f, 0.5f});
}

Color lerp_color(Color a, Color b, float t) {
  return Color{static_cast<unsigned char>(a.r + (b.r - a.r) * t), static_cast<unsigned char>(a.g + (b.g - a.g) * t),
               static_cast<unsigned char>(a.b + (b.b - a.b) * t), 255};
}
Color height_color(float h) {
  const float t = (h / kAmp + 1.0f) * 0.5f;
  if (t < 0.5f) return lerp_color(Color{82, 120, 70, 255}, Color{104, 98, 84, 255}, t / 0.5f);
  return lerp_color(Color{104, 98, 84, 255}, Color{238, 240, 244, 255}, (t - 0.5f) / 0.5f);
}

struct MeshData {
  std::vector<float> pos, nrm;
  std::vector<unsigned char> col;
  std::vector<unsigned short> idx;
  unsigned short vertex(Vector3 p, Vector3 n, Color c) {
    pos.insert(pos.end(), {p.x, p.y, p.z});
    nrm.insert(nrm.end(), {n.x, n.y, n.z});
    col.insert(col.end(), {c.r, c.g, c.b, 255});
    return static_cast<unsigned short>(pos.size() / 3 - 1);
  }
  void tri(unsigned short a, unsigned short b, unsigned short c) { idx.insert(idx.end(), {a, b, c}); }
};

// Build one chunk at the given LOD stride, centred on the origin (drawn at the
// chunk's world centre). Heights/normals come from the global world-space
// function (seamless), and a downward skirt wall hides LOD-boundary cracks.
Mesh build_chunk_mesh(float center_x, float center_z, unsigned int seed, int stride, float skirt_depth) {
  const int res = (kRes - 1) / stride + 1;
  const float step = kCell * stride;
  MeshData m;
  std::vector<unsigned short> gid(static_cast<size_t>(res) * res);

  for (int j = 0; j < res; ++j) {
    for (int i = 0; i < res; ++i) {
      const float local_x = i * step - kHalfSpan;
      const float local_z = j * step - kHalfSpan;
      const float wx = center_x + local_x;
      const float wz = center_z + local_z;
      const float h = height_at(wx, wz, seed);
      const float hl = height_at(wx - kCell, wz, seed);
      const float hr = height_at(wx + kCell, wz, seed);
      const float hd = height_at(wx, wz - kCell, seed);
      const float hu = height_at(wx, wz + kCell, seed);
      const Vector3 n = Vector3Normalize({hl - hr, 2.0f * kCell, hd - hu});
      gid[static_cast<size_t>(j) * res + i] = m.vertex({local_x, h, local_z}, n, height_color(h));
    }
  }

  const auto at = [&](int i, int j) { return gid[static_cast<size_t>(j) * res + i]; };
  for (int j = 0; j < res - 1; ++j) {
    for (int i = 0; i < res - 1; ++i) {
      m.tri(at(i, j), at(i, j + 1), at(i + 1, j));
      m.tri(at(i + 1, j), at(i, j + 1), at(i + 1, j + 1));
    }
  }

  const auto skirt_edge = [&](int i0, int j0, int i1, int j1) {
    const unsigned short t0 = at(i0, j0), t1 = at(i1, j1);
    const Vector3 p0 = {m.pos[t0 * 3], m.pos[t0 * 3 + 1], m.pos[t0 * 3 + 2]};
    const Vector3 p1 = {m.pos[t1 * 3], m.pos[t1 * 3 + 1], m.pos[t1 * 3 + 2]};
    const Vector3 n0 = {m.nrm[t0 * 3], m.nrm[t0 * 3 + 1], m.nrm[t0 * 3 + 2]};
    const Vector3 n1 = {m.nrm[t1 * 3], m.nrm[t1 * 3 + 1], m.nrm[t1 * 3 + 2]};
    const Color c0 = {m.col[t0 * 4], m.col[t0 * 4 + 1], m.col[t0 * 4 + 2], 255};
    const Color c1 = {m.col[t1 * 4], m.col[t1 * 4 + 1], m.col[t1 * 4 + 2], 255};
    const unsigned short d0 = m.vertex({p0.x, p0.y - skirt_depth, p0.z}, n0, c0);
    const unsigned short d1 = m.vertex({p1.x, p1.y - skirt_depth, p1.z}, n1, c1);
    m.tri(t0, t1, d1);
    m.tri(t0, d1, d0);
  };
  for (int i = 0; i < res - 1; ++i) {
    skirt_edge(i, 0, i + 1, 0);
    skirt_edge(i, res - 1, i + 1, res - 1);
    skirt_edge(0, i, 0, i + 1);
    skirt_edge(res - 1, i, res - 1, i + 1);
  }

  Mesh mesh = {};
  mesh.vertexCount = static_cast<int>(m.pos.size() / 3);
  mesh.triangleCount = static_cast<int>(m.idx.size() / 3);
  mesh.vertices = static_cast<float*>(MemAlloc(static_cast<unsigned int>(m.pos.size() * sizeof(float))));
  mesh.normals = static_cast<float*>(MemAlloc(static_cast<unsigned int>(m.nrm.size() * sizeof(float))));
  mesh.colors = static_cast<unsigned char*>(MemAlloc(static_cast<unsigned int>(m.col.size())));
  mesh.indices = static_cast<unsigned short*>(MemAlloc(static_cast<unsigned int>(m.idx.size() * sizeof(unsigned short))));
  std::copy(m.pos.begin(), m.pos.end(), mesh.vertices);
  std::copy(m.nrm.begin(), m.nrm.end(), mesh.normals);
  std::copy(m.col.begin(), m.col.end(), mesh.colors);
  std::copy(m.idx.begin(), m.idx.end(), mesh.indices);
  UploadMesh(&mesh, false);
  return mesh;
}

}  // namespace

void ChunkedTerrainScene::on_enter() {
  shader_ = terrain::load_directional_light_shader();
  // No prebuild: chunks stream in around the camera on the first frames.
}

void ChunkedTerrainScene::on_exit() {
  release_all();
  UnloadShader(shader_);
}

void ChunkedTerrainScene::ensure_chunk(int cx, int cz) {
  const long long key = chunk_key(cx, cz);
  if (chunks_.find(key) != chunks_.end()) {
    return;
  }
  const unsigned int seed = 4242u;
  Chunk chunk;
  chunk.cx = cx;
  chunk.cz = cz;
  chunk.center = {cx * kChunkSpan, 0.0f, cz * kChunkSpan};
  for (int lod = 0; lod < kLodCount; ++lod) {
    const float skirt = 6.0f * kLodStride[lod];
    chunk.lods[lod] = LoadModelFromMesh(build_chunk_mesh(chunk.center.x, chunk.center.z, seed, kLodStride[lod], skirt));
    default_shader_ = chunk.lods[lod].materials[0].shader;
    chunk.lods[lod].materials[0].shader = shader_;
  }
  chunks_.emplace(key, chunk);  // map takes ownership of the Models
}

void ChunkedTerrainScene::update_streaming(Vector3 camera_pos) {
  new_this_frame_ = 0;
  const int ccx = static_cast<int>(lroundf(camera_pos.x / kChunkSpan));
  const int ccz = static_cast<int>(lroundf(camera_pos.z / kChunkSpan));

  // Load missing chunks within the radius, nearest first, capped per frame.
  std::vector<std::pair<int, std::pair<int, int>>> wanted;  // (dist2, (cx, cz))
  for (int dz = -kStreamRadius; dz <= kStreamRadius; ++dz) {
    for (int dx = -kStreamRadius; dx <= kStreamRadius; ++dx) {
      const int dist2 = dx * dx + dz * dz;
      if (dist2 > kStreamRadius * kStreamRadius) continue;
      if (chunks_.find(chunk_key(ccx + dx, ccz + dz)) == chunks_.end()) {
        wanted.push_back({dist2, {ccx + dx, ccz + dz}});
      }
    }
  }
  std::sort(wanted.begin(), wanted.end());
  for (const auto& w : wanted) {
    if (new_this_frame_ >= kMaxNewPerFrame) break;
    ensure_chunk(w.second.first, w.second.second);
    ++new_this_frame_;
  }

  // Free chunks beyond the radius (+1 hysteresis so we don't thrash at the edge).
  const int free_dist = (kStreamRadius + 1) * (kStreamRadius + 1);
  std::vector<long long> dead;
  for (auto& [key, chunk] : chunks_) {
    const int ddx = chunk.cx - ccx, ddz = chunk.cz - ccz;
    if (ddx * ddx + ddz * ddz > free_dist) dead.push_back(key);
  }
  for (long long key : dead) {
    Chunk& chunk = chunks_[key];
    for (int lod = 0; lod < kLodCount; ++lod) {
      chunk.lods[lod].materials[0].shader = default_shader_;
      UnloadModel(chunk.lods[lod]);
    }
    chunks_.erase(key);
  }
}

void ChunkedTerrainScene::release_all() {
  for (auto& [key, chunk] : chunks_) {
    for (int lod = 0; lod < kLodCount; ++lod) {
      chunk.lods[lod].materials[0].shader = default_shader_;
      UnloadModel(chunk.lods[lod]);
    }
  }
  chunks_.clear();
}

void ChunkedTerrainScene::on_update() {}

void ChunkedTerrainScene::on_draw_3d(const Camera3D& camera) {
  update_streaming(camera.position);  // stream around the camera before drawing

  drawn_ = 0;
  lod_counts_[0] = lod_counts_[1] = lod_counts_[2] = 0;
  rlDisableBackfaceCulling();  // skirt walls cover cracks from any angle
  for (auto& [key, chunk] : chunks_) {
    const float dx = chunk.center.x - camera.position.x;
    const float dz = chunk.center.z - camera.position.z;
    const float dist = sqrtf(dx * dx + dz * dz);
    const int lod = dist < kChunkSpan * 1.6f ? 0 : (dist < kChunkSpan * 3.2f ? 1 : 2);
    DrawModel(chunk.lods[lod], chunk.center, 1.0f, WHITE);
    ++drawn_;
    ++lod_counts_[lod];
  }
  rlEnableBackfaceCulling();
}

void ChunkedTerrainScene::on_draw_2d() {
  DrawFPS(10, 10);
  DrawText(TextFormat("Chunking + LOD + streaming   loaded %d   drawn %d   LOD %d/%d/%d   +%d this frame",
                      static_cast<int>(chunks_.size()), drawn_, lod_counts_[0], lod_counts_[1], lod_counts_[2],
                      new_this_frame_),
           10, 34, 20, DARKGRAY);
  DrawText("Fly forever (WASD + right-drag): chunks load ahead and free behind", 10, 60, 18, GRAY);
}
