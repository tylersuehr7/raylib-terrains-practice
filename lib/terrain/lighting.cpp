#include "lighting.hpp"

#include "raymath.h"

namespace terrain {
namespace {

// raylib auto-binds the standard attribute/uniform names below (vertexPosition,
// vertexNormal, vertexColor, mvp, matModel, matNormal) when the shader loads,
// and sets matNormal/mvp for us every draw. We only have to push the lights.
constexpr const char* kVertexShader = R"(
#version 330
in vec3 vertexPosition;
in vec3 vertexNormal;
in vec4 vertexColor;

uniform mat4 mvp;
uniform mat4 matNormal;   // inverse-transpose model matrix, supplied by raylib

out vec3 fragNormal;
out vec4 fragColor;

void main() {
    // Transform the normal into world space (w = 0: direction, not position).
    fragNormal = normalize(vec3(matNormal * vec4(vertexNormal, 0.0)));
    fragColor = vertexColor;
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)";

constexpr const char* kFragmentShader = R"(
#version 330
in vec3 fragNormal;
in vec4 fragColor;

uniform vec3 lightDir;     // direction from surface toward the light (normalized)
uniform vec3 lightColor;
uniform vec3 ambient;

out vec4 finalColor;

void main() {
    vec3 n = normalize(fragNormal);
    float diff = max(dot(n, normalize(lightDir)), 0.0);   // Lambert term
    vec3 lit = fragColor.rgb * (ambient + lightColor * diff);
    finalColor = vec4(lit, 1.0);
}
)";

}  // namespace

Shader load_directional_light_shader() {
  Shader shader = LoadShaderFromMemory(kVertexShader, kFragmentShader);

  set_light_direction(shader, Vector3{0.45f, 0.8f, 0.35f});

  const Vector3 light_color = {1.0f, 0.97f, 0.92f};  // warm sun
  SetShaderValue(shader, GetShaderLocation(shader, "lightColor"), &light_color, SHADER_UNIFORM_VEC3);

  const Vector3 ambient = {0.28f, 0.30f, 0.34f};  // cool skylight fill
  SetShaderValue(shader, GetShaderLocation(shader, "ambient"), &ambient, SHADER_UNIFORM_VEC3);

  return shader;
}

void set_light_direction(Shader shader, Vector3 dir_to_light) {
  const Vector3 dir = Vector3Normalize(dir_to_light);
  SetShaderValue(shader, GetShaderLocation(shader, "lightDir"), &dir, SHADER_UNIFORM_VEC3);
}

}  // namespace terrain
