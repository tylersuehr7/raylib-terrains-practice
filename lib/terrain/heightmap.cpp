#include "heightmap.hpp"

#include <algorithm>
#include <cmath>

#include "raymath.h"

namespace terrain {

Heightmap::Heightmap(int width, int depth)
    : width_(std::max(2, width)), depth_(std::max(2, depth)), heights_(static_cast<size_t>(width_) * depth_, 0.0f) {}

int Heightmap::clampi(int v, int lo, int hi) const { return std::min(std::max(v, lo), hi); }

float Heightmap::at(int x, int z) const {
  x = clampi(x, 0, width_ - 1);
  z = clampi(z, 0, depth_ - 1);
  return heights_[index(x, z)];
}

void Heightmap::set(int x, int z, float height) {
  x = clampi(x, 0, width_ - 1);
  z = clampi(z, 0, depth_ - 1);
  heights_[index(x, z)] = height;
}

void Heightmap::recompute_bounds() {
  if (heights_.empty()) {
    min_ = max_ = 0.0f;
    return;
  }
  const auto [lo, hi] = std::minmax_element(heights_.begin(), heights_.end());
  min_ = *lo;
  max_ = *hi;
}

float Heightmap::sample(float x, float z) const {
  // Split into integer cell + fractional offset, then bilinear blend.
  const int x0 = static_cast<int>(std::floor(x));
  const int z0 = static_cast<int>(std::floor(z));
  const float fx = x - static_cast<float>(x0);
  const float fz = z - static_cast<float>(z0);

  const float h00 = at(x0, z0);
  const float h10 = at(x0 + 1, z0);
  const float h01 = at(x0, z0 + 1);
  const float h11 = at(x0 + 1, z0 + 1);

  const float a = h00 + (h10 - h00) * fx;
  const float b = h01 + (h11 - h01) * fx;
  return a + (b - a) * fz;
}

Vector3 Heightmap::normal_at(int x, int z, float cell_size) const {
  // Slope from neighbouring heights. For a height field y = f(x, z), the
  // (unnormalised) surface normal is (-df/dx, 1, -df/dz). Scaling through by
  // 2*cell_size turns the derivatives into plain height differences.
  const float hl = at(x - 1, z);
  const float hr = at(x + 1, z);
  const float hd = at(x, z - 1);
  const float hu = at(x, z + 1);
  const Vector3 n = {hl - hr, 2.0f * cell_size, hd - hu};
  return Vector3Normalize(n);
}

}  // namespace terrain
