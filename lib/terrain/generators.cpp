#include "generators.hpp"

#include <algorithm>
#include <cmath>

#include "noise.hpp"

namespace terrain {
namespace {

constexpr float kTwoPi = 6.28318530718f;

// Hermite smoothstep: 0 below edge0, 1 above edge1, smooth in between.
float smoothstep(float edge0, float edge1, float x) {
  const float t = std::clamp((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

// Radial falloff for islands: 1.0 at the grid centre, fading to 0.0 at the
// edges. Multiplying a heightmap by this sinks the borders into "sea level".
float island_falloff(int x, int z, int width, int depth) {
  const float nx = (static_cast<float>(x) / (width - 1)) * 2.0f - 1.0f;   // [-1, 1]
  const float nz = (static_cast<float>(z) / (depth - 1)) * 2.0f - 1.0f;   // [-1, 1]
  const float dist = std::sqrt(nx * nx + nz * nz);                        // 0 centre .. ~1.41 corner
  // Smooth shoulder so the coastline isn't a hard ring.
  const float f = 1.0f - dist * 1.15f;
  return std::clamp(f, 0.0f, 1.0f);
}

// Each style is just a function from a cell to a normalized height in ~[0, 1].
// The caller multiplies by height_scale, so the *relative* prominence baked in
// here (e.g. plains stay low) is what makes the styles read differently even at
// the same height_scale.
float height01(TerrainType type, const GenParams& p, int x, int z) {
  const float fx = x * p.frequency;
  const float fz = z * p.frequency;

  switch (type) {
    case TerrainType::Plains: {
      // Low-amplitude fBm: a faint roll across an otherwise flat field.
      return 0.12f * fbm(fx, fz, p.seed, {/*octaves*/ 3, 2.0f, 0.5f});
    }
    case TerrainType::RollingHills: {
      // The canonical look: medium fBm filling the full height range.
      return fbm(fx, fz, p.seed, {/*octaves*/ 5, 2.0f, 0.5f});
    }
    case TerrainType::Mountains: {
      // Ridged noise gives sharp crests; the power curve deepens the valleys.
      const float r = ridged(fx, fz, p.seed, {/*octaves*/ 6, 2.1f, 0.5f});
      return std::pow(r, 1.3f);
    }
    case TerrainType::Mesa: {
      // Quantize fBm into discrete terraces, then add a little fine noise so
      // the flats aren't perfectly mirror-smooth.
      const float base = fbm(fx, fz, p.seed, {/*octaves*/ 5, 2.0f, 0.5f});
      const int steps = 6;
      const float terraced = std::floor(base * steps) / steps;
      const float detail = 0.03f * fbm(fx * 4.0f, fz * 4.0f, p.seed + 99u, {3, 2.0f, 0.5f});
      return 0.75f * terraced + detail;
    }
    case TerrainType::Island: {
      // fBm shaped by the radial mask so the terrain becomes an island.
      const float base = fbm(fx, fz, p.seed, {/*octaves*/ 5, 2.0f, 0.5f});
      return base * island_falloff(x, z, p.width, p.depth);
    }
    case TerrainType::Dunes: {
      // Parallel sine ridges, with their crest line bent by low-frequency noise
      // (domain warping) so the dunes meander instead of being straight bars.
      const float warp = fbm(fx * 0.5f, fz * 0.5f, p.seed, {3, 2.0f, 0.5f});
      float ridge = 0.5f + 0.5f * std::sin((fz * 8.0f + warp * 4.0f) * kTwoPi);
      ridge = std::pow(ridge, 2.0f);  // sharpen the crests, widen the troughs
      const float roll = 0.15f * fbm(fx, fz, p.seed + 7u, {3, 2.0f, 0.5f});
      return 0.35f * ridge + roll;
    }
    case TerrainType::Canyon: {
      // Wild West canyons, built in three moves:
      //
      // 1) Domain warp — offset the lookup so the canyon network meanders
      //    instead of running in straight lines.
      const float warp_x = fbm(fx * 0.4f, fz * 0.4f, p.seed + 31u, {4, 2.0f, 0.5f}) - 0.5f;
      const float warp_z = fbm(fx * 0.4f + 3.7f, fz * 0.4f + 1.1f, p.seed + 47u, {4, 2.0f, 0.5f}) - 0.5f;

      // 2) Carve channels — fBm near 0.5 traces winding lines through the map.
      //    |meander - 0.5| is ~0 along those lines (canyon floor) and grows
      //    toward the plateau. smoothstep turns that into a 0..1 "on plateau"
      //    factor with steep canyon walls.
      const float meander = fbm((fx + warp_x * 1.5f) * 0.8f, (fz + warp_z * 1.5f) * 0.8f, p.seed, {4, 2.0f, 0.5f});
      const float channel = std::fabs(meander - 0.5f) * 2.0f;
      const float plateau = smoothstep(0.0f, 0.35f, channel);

      // Gentle relief so the mesa tops aren't dead flat.
      const float relief = 0.12f * fbm(fx, fz, p.seed + 5u, {4, 2.0f, 0.5f});
      float h = 0.22f + 0.6f * plateau + relief;

      // 3) Strata — quantize into sedimentary layers. This is what gives the
      //    stepped cliff bands; flat shading then makes each step a crisp facet.
      const float strata = 12.0f;
      h = std::floor(h * strata) / strata;
      return h;
    }
    case TerrainType::Count:
      break;
  }
  return 0.0f;
}

}  // namespace

const char* terrain_type_name(TerrainType type) {
  switch (type) {
    case TerrainType::Plains:
      return "Plains";
    case TerrainType::RollingHills:
      return "Rolling Hills";
    case TerrainType::Mountains:
      return "Mountains";
    case TerrainType::Mesa:
      return "Mesa";
    case TerrainType::Island:
      return "Island";
    case TerrainType::Dunes:
      return "Dunes";
    case TerrainType::Canyon:
      return "Canyon";
    case TerrainType::Count:
      break;
  }
  return "Unknown";
}

Heightmap generate(TerrainType type, const GenParams& params) {
  // Enforce the 16-bit index ceiling up front so callers can't silently
  // overflow the mesh builder.
  const int width = std::clamp(params.width, 2, 254);
  const int depth = std::clamp(params.depth, 2, 254);

  GenParams p = params;
  p.width = width;
  p.depth = depth;

  Heightmap hm(width, depth);
  for (int z = 0; z < depth; ++z) {
    for (int x = 0; x < width; ++x) {
      hm.set(x, z, height01(type, p, x, z) * p.height_scale);
    }
  }

  hm.recompute_bounds();
  return hm;
}

}  // namespace terrain
