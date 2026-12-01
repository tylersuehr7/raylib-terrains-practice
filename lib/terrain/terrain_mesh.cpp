#include "terrain_mesh.hpp"

#include <algorithm>

#include "raymath.h"
#include "heightmap.hpp"

namespace terrain {
namespace {

Color lerp_color(Color a, Color b, float t) {
  t = std::clamp(t, 0.0f, 1.0f);
  return Color{static_cast<unsigned char>(a.r + (b.r - a.r) * t), static_cast<unsigned char>(a.g + (b.g - a.g) * t),
               static_cast<unsigned char>(a.b + (b.b - a.b) * t), 255};
}

// Lush ramp: beaches up to snow caps. Steep faces trend toward bare rock.
Color natural_color(float height01, float slope_up) {
  const Color sand{194, 178, 128, 255};
  const Color grass{86, 125, 70, 255};
  const Color rock{99, 90, 80, 255};
  const Color snow{236, 238, 242, 255};

  Color c;
  if (height01 < 0.30f) {
    c = lerp_color(sand, grass, height01 / 0.30f);
  } else if (height01 < 0.60f) {
    c = lerp_color(grass, rock, (height01 - 0.30f) / 0.30f);
  } else if (height01 < 0.80f) {
    c = lerp_color(rock, snow, (height01 - 0.60f) / 0.20f);
  } else {
    c = snow;
  }
  if (slope_up < 0.6f) {
    c = lerp_color(rock, c, slope_up / 0.6f);
  }
  return c;
}

// Wild West ramp: sun-baked sedimentary bands. Combined with the canyon's
// terraced heights, each strata layer reads as a distinct rock band. Steep
// faces (cliffs) trend toward bare red rock.
Color desert_color(float height01, float slope_up) {
  const Color floor_bed{110, 82, 60, 255};  // shadowed canyon floor / dry wash
  const Color rust{150, 68, 44, 255};       // red sandstone
  const Color ochre{183, 102, 58, 255};     // orange band
  const Color buff{208, 162, 112, 255};     // pale sandstone
  const Color cap{224, 198, 158, 255};      // sun-bleached rim

  Color c;
  if (height01 < 0.25f) {
    c = lerp_color(floor_bed, rust, height01 / 0.25f);
  } else if (height01 < 0.50f) {
    c = lerp_color(rust, ochre, (height01 - 0.25f) / 0.25f);
  } else if (height01 < 0.75f) {
    c = lerp_color(ochre, buff, (height01 - 0.50f) / 0.25f);
  } else {
    c = lerp_color(buff, cap, (height01 - 0.75f) / 0.25f);
  }
  if (slope_up < 0.55f) {
    c = lerp_color(rust, c, slope_up / 0.55f);
  }
  return c;
}

Color terrain_color(float height01, float slope_up, Palette palette) {
  return palette == Palette::Desert ? desert_color(height01, slope_up) : natural_color(height01, slope_up);
}

Mesh build_smooth(const Heightmap& heightmap, const MeshParams& params) {
  const int w = heightmap.width();
  const int d = heightmap.depth();
  const float cell = params.cell_size;

  const int vertex_count = w * d;
  const int triangle_count = (w - 1) * (d - 1) * 2;

  Mesh mesh = {};
  mesh.vertexCount = vertex_count;
  mesh.triangleCount = triangle_count;
  mesh.vertices = static_cast<float*>(MemAlloc(static_cast<unsigned int>(sizeof(float) * vertex_count * 3)));
  mesh.normals = static_cast<float*>(MemAlloc(static_cast<unsigned int>(sizeof(float) * vertex_count * 3)));
  mesh.texcoords = static_cast<float*>(MemAlloc(static_cast<unsigned int>(sizeof(float) * vertex_count * 2)));
  mesh.colors =
      static_cast<unsigned char*>(MemAlloc(static_cast<unsigned int>(sizeof(unsigned char) * vertex_count * 4)));
  mesh.indices =
      static_cast<unsigned short*>(MemAlloc(static_cast<unsigned int>(sizeof(unsigned short) * triangle_count * 3)));

  const float origin_x = -(w - 1) * cell * 0.5f;
  const float origin_z = -(d - 1) * cell * 0.5f;
  const float min_h = heightmap.min_height();
  const float range = std::max(0.0001f, heightmap.max_height() - min_h);

  for (int z = 0; z < d; ++z) {
    for (int x = 0; x < w; ++x) {
      const int i = z * w + x;
      const float h = heightmap.at(x, z);

      mesh.vertices[i * 3 + 0] = origin_x + x * cell;
      mesh.vertices[i * 3 + 1] = h;
      mesh.vertices[i * 3 + 2] = origin_z + z * cell;

      const Vector3 n = heightmap.normal_at(x, z, cell);
      mesh.normals[i * 3 + 0] = n.x;
      mesh.normals[i * 3 + 1] = n.y;
      mesh.normals[i * 3 + 2] = n.z;

      mesh.texcoords[i * 2 + 0] = static_cast<float>(x) / (w - 1);
      mesh.texcoords[i * 2 + 1] = static_cast<float>(z) / (d - 1);

      const Color c = terrain_color((h - min_h) / range, n.y, params.palette);
      mesh.colors[i * 4 + 0] = c.r;
      mesh.colors[i * 4 + 1] = c.g;
      mesh.colors[i * 4 + 2] = c.b;
      mesh.colors[i * 4 + 3] = c.a;
    }
  }

  int t = 0;
  for (int z = 0; z < d - 1; ++z) {
    for (int x = 0; x < w - 1; ++x) {
      const unsigned short i0 = static_cast<unsigned short>(z * w + x);
      const unsigned short i1 = static_cast<unsigned short>(z * w + (x + 1));
      const unsigned short i2 = static_cast<unsigned short>((z + 1) * w + x);
      const unsigned short i3 = static_cast<unsigned short>((z + 1) * w + (x + 1));
      mesh.indices[t++] = i0;
      mesh.indices[t++] = i2;
      mesh.indices[t++] = i1;
      mesh.indices[t++] = i1;
      mesh.indices[t++] = i2;
      mesh.indices[t++] = i3;
    }
  }

  UploadMesh(&mesh, false);
  return mesh;
}

Mesh build_flat(const Heightmap& heightmap, const MeshParams& params) {
  const int w = heightmap.width();
  const int d = heightmap.depth();
  const float cell = params.cell_size;

  const int triangle_count = (w - 1) * (d - 1) * 2;
  const int vertex_count = triangle_count * 3;  // no sharing -> 3 unique verts/tri

  Mesh mesh = {};
  mesh.vertexCount = vertex_count;
  mesh.triangleCount = triangle_count;
  mesh.vertices = static_cast<float*>(MemAlloc(static_cast<unsigned int>(sizeof(float) * vertex_count * 3)));
  mesh.normals = static_cast<float*>(MemAlloc(static_cast<unsigned int>(sizeof(float) * vertex_count * 3)));
  mesh.texcoords = static_cast<float*>(MemAlloc(static_cast<unsigned int>(sizeof(float) * vertex_count * 2)));
  mesh.colors =
      static_cast<unsigned char*>(MemAlloc(static_cast<unsigned int>(sizeof(unsigned char) * vertex_count * 4)));
  // No indices: a non-indexed mesh draws vertices in order (glDrawArrays).

  const float origin_x = -(w - 1) * cell * 0.5f;
  const float origin_z = -(d - 1) * cell * 0.5f;
  const float min_h = heightmap.min_height();
  const float range = std::max(0.0001f, heightmap.max_height() - min_h);

  const auto pos = [&](int gx, int gz) {
    return Vector3{origin_x + gx * cell, heightmap.at(gx, gz), origin_z + gz * cell};
  };
  const auto uv = [&](int gx, int gz) {
    return Vector2{static_cast<float>(gx) / (w - 1), static_cast<float>(gz) / (d - 1)};
  };

  int v = 0;  // running vertex cursor
  const auto emit_triangle = [&](int ax, int az, int bx, int bz, int cx, int cz) {
    const Vector3 a = pos(ax, az);
    const Vector3 b = pos(bx, bz);
    const Vector3 c = pos(cx, cz);

    // One normal for the whole face — this is what makes the facet look flat.
    const Vector3 n = Vector3Normalize(Vector3CrossProduct(Vector3Subtract(b, a), Vector3Subtract(c, a)));

    // One color for the whole face, from its average height.
    const float avg_h = (a.y + b.y + c.y) / 3.0f;
    const Color col = terrain_color((avg_h - min_h) / range, n.y, params.palette);

    const Vector3 p[3] = {a, b, c};
    const Vector2 t[3] = {uv(ax, az), uv(bx, bz), uv(cx, cz)};
    for (int k = 0; k < 3; ++k) {
      mesh.vertices[v * 3 + 0] = p[k].x;
      mesh.vertices[v * 3 + 1] = p[k].y;
      mesh.vertices[v * 3 + 2] = p[k].z;
      mesh.normals[v * 3 + 0] = n.x;
      mesh.normals[v * 3 + 1] = n.y;
      mesh.normals[v * 3 + 2] = n.z;
      mesh.texcoords[v * 2 + 0] = t[k].x;
      mesh.texcoords[v * 2 + 1] = t[k].y;
      mesh.colors[v * 4 + 0] = col.r;
      mesh.colors[v * 4 + 1] = col.g;
      mesh.colors[v * 4 + 2] = col.b;
      mesh.colors[v * 4 + 3] = col.a;
      ++v;
    }
  };

  // Same winding as the indexed path (faces point +Y).
  for (int z = 0; z < d - 1; ++z) {
    for (int x = 0; x < w - 1; ++x) {
      emit_triangle(x, z, x, z + 1, x + 1, z);
      emit_triangle(x + 1, z, x, z + 1, x + 1, z + 1);
    }
  }

  UploadMesh(&mesh, false);
  return mesh;
}

}  // namespace

Mesh build_mesh(const Heightmap& heightmap, const MeshParams& params) {
  return params.flat_shading ? build_flat(heightmap, params) : build_smooth(heightmap, params);
}

}  // namespace terrain
