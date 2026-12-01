#pragma once

#include <algorithm>

inline constexpr float clamp(float value, float min, float max) {
  return std::max(min, std::min(max, value));
}
