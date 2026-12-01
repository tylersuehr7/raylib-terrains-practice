#pragma once

#include <cstdint>

// Procedural noise primitives. Everything here is *deterministic*: the same
// (coordinate, seed) always yields the same value, with no global state. That
// property is what lets a whole world regenerate identically from one integer
// seed — essential for saves and multiplayer.
namespace terrain {

// Hash an integer lattice point to a float in [0, 1). This is the bedrock the
// rest builds on: it turns grid coordinates into stable pseudo-random values.
float hash_to_unit(int x, int y, uint32_t seed);

// Smooth (quintic-interpolated) value noise sampled at continuous coordinates.
// Returns [0, 1]. On its own it looks like soft blobs — the *fractal* helpers
// below are what make it look like terrain.
float value_noise(float x, float y, uint32_t seed);

// Shared knobs for the fractal helpers.
struct FbmParams {
  int octaves = 5;          // how many layers of detail to sum
  float lacunarity = 2.0f;  // frequency multiplier between octaves (>1)
  float gain = 0.5f;        // amplitude multiplier between octaves (<1)
};

// Fractal Brownian motion: sum several octaves of value noise, each higher
// frequency and lower amplitude than the last. This is the classic "rolling
// hills" look. Returns roughly [0, 1].
float fbm(float x, float y, uint32_t seed, const FbmParams& params);

// Ridged multifractal: like fBm, but each octave is folded (1 - |2n-1|) so the
// peaks become sharp ridges and the valleys flatten. This is the go-to for
// mountain ranges. Returns roughly [0, 1].
float ridged(float x, float y, uint32_t seed, const FbmParams& params);

}  // namespace terrain
