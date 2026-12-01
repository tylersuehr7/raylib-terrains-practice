#pragma once

#include "raylib.h"

namespace terrain {

// A minimal directional-light shader (Lambert diffuse + flat ambient) intended
// for meshes that carry per-vertex colors, like our terrain. It is compiled
// from embedded GLSL, so there are no shader files to ship or path to resolve.
//
// Ownership: free the returned Shader with UnloadShader.
Shader load_directional_light_shader();

// Point the light in a new direction. dir_to_light is the direction *from the
// surface toward the light* (it gets normalized for you).
void set_light_direction(Shader shader, Vector3 dir_to_light);

}  // namespace terrain
