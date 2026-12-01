#include "noise.hpp"

#include <cmath>

namespace terrain {
namespace {

// Quintic smoothstep (Perlin's "smootherstep"): zero 1st AND 2nd derivative at
// the ends, so interpolated noise has no visible grid creases.
float smootherstep(float t) { return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f); }

float lerpf(float a, float b, float t) { return a + (b - a) * t; }

}  // namespace

float hash_to_unit(int x, int y, uint32_t seed) {
  // A small integer avalanche hash. The odd constants are arbitrary large
  // primes; the shifts/xors mix the bits so neighbouring inputs land far apart.
  uint32_t h = seed + 0x9E3779B9u;
  h ^= static_cast<uint32_t>(x) * 0x85EBCA6Bu;
  h = (h ^ (h >> 13)) * 0xC2B2AE35u;
  h ^= static_cast<uint32_t>(y) * 0x27D4EB2Fu;
  h = (h ^ (h >> 15)) * 0x165667B1u;
  h ^= h >> 13;
  // Keep 24 bits so the float division is exact.
  return static_cast<float>(h & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
}

float value_noise(float x, float y, uint32_t seed) {
  const int x0 = static_cast<int>(std::floor(x));
  const int y0 = static_cast<int>(std::floor(y));
  const float fx = x - static_cast<float>(x0);
  const float fy = y - static_cast<float>(y0);

  // Random values at the four surrounding lattice corners.
  const float v00 = hash_to_unit(x0, y0, seed);
  const float v10 = hash_to_unit(x0 + 1, y0, seed);
  const float v01 = hash_to_unit(x0, y0 + 1, seed);
  const float v11 = hash_to_unit(x0 + 1, y0 + 1, seed);

  // Bilinear blend, but with the smooth curve applied to the fractions.
  const float ux = smootherstep(fx);
  const float uy = smootherstep(fy);
  return lerpf(lerpf(v00, v10, ux), lerpf(v01, v11, ux), uy);
}

float fbm(float x, float y, uint32_t seed, const FbmParams& params) {
  float amplitude = 1.0f;
  float frequency = 1.0f;
  float sum = 0.0f;
  float total_amplitude = 0.0f;

  for (int i = 0; i < params.octaves; ++i) {
    // Offset the seed per octave so layers don't line up into obvious patterns.
    sum += value_noise(x * frequency, y * frequency, seed + static_cast<uint32_t>(i) * 1013u) * amplitude;
    total_amplitude += amplitude;
    amplitude *= params.gain;
    frequency *= params.lacunarity;
  }
  return sum / total_amplitude;  // normalise back to ~[0, 1]
}

float ridged(float x, float y, uint32_t seed, const FbmParams& params) {
  float amplitude = 1.0f;
  float frequency = 1.0f;
  float sum = 0.0f;
  float total_amplitude = 0.0f;

  for (int i = 0; i < params.octaves; ++i) {
    const float n = value_noise(x * frequency, y * frequency, seed + static_cast<uint32_t>(i) * 1013u);
    // Fold the [0,1] noise into a ridge: 1 at the centre, 0 at the extremes.
    float ridge = 1.0f - std::fabs(2.0f * n - 1.0f);
    ridge *= ridge;  // square to sharpen the crests
    sum += ridge * amplitude;
    total_amplitude += amplitude;
    amplitude *= params.gain;
    frequency *= params.lacunarity;
  }
  return sum / total_amplitude;
}

}  // namespace terrain
