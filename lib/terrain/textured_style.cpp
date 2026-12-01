#include "textured_style.hpp"

#include "raymath.h"
#include "heightmap.hpp"
#include "terrain_mesh.hpp"

#ifndef PROJECT_ASSET_DIR
#define PROJECT_ASSET_DIR "assets"  // fallback if CMake didn't inject the path
#endif

namespace terrain {
namespace {

constexpr float kCellSize = 1.5f;

// Slot i (textures_[i] / material map i) is sampled as "texture{i}" in the
// shader. We use the first four material-map slots as generic texture channels.
constexpr const char* kFlatAlbedoPath = PROJECT_ASSET_DIR "/sandygravel/sandy_gravel_02_diff_2k.png";
constexpr const char* kSteepAlbedoPath = PROJECT_ASSET_DIR "/redlaterite/red_laterite_soil_stones_diff_2k.png";
constexpr const char* kFlatNormalPath = PROJECT_ASSET_DIR "/sandygravel/sandy_gravel_02_nor_gl_2k.png";
constexpr const char* kSteepNormalPath = PROJECT_ASSET_DIR "/redlaterite/red_laterite_soil_stones_nor_gl_2k.png";

constexpr const char* kTexturedVertexShader = R"(
#version 330
in vec3 vertexPosition;
in vec3 vertexNormal;
in vec2 vertexTexCoord;

uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matNormal;
uniform float uvScale;

out vec3 fragPosition;
out vec3 fragNormal;
out vec2 fragTexCoord;

void main() {
    fragPosition = vec3(matModel * vec4(vertexPosition, 1.0));
    fragNormal = normalize(vec3(matNormal * vec4(vertexNormal, 0.0)));
    fragTexCoord = vertexTexCoord * uvScale;
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)";

// Splat two materials by slope, then normal-map the blended result. The tangent
// frame is rebuilt from screen-space derivatives, so the mesh needs no tangents.
constexpr const char* kTexturedFragmentShader = R"(
#version 330
in vec3 fragPosition;
in vec3 fragNormal;
in vec2 fragTexCoord;

uniform sampler2D texture0;   // flat-ground albedo (sandy gravel)
uniform sampler2D texture1;   // steep-face albedo  (red laterite)
uniform sampler2D texture2;   // flat-ground normal
uniform sampler2D texture3;   // steep-face normal
uniform vec3 lightDir;
uniform vec3 lightColor;
uniform vec3 ambient;

out vec4 finalColor;

mat3 cotangent_frame(vec3 N, vec3 p, vec2 uv) {
    vec3 dp1 = dFdx(p);
    vec3 dp2 = dFdy(p);
    vec2 duv1 = dFdx(uv);
    vec2 duv2 = dFdy(uv);
    vec3 dp2perp = cross(dp2, N);
    vec3 dp1perp = cross(N, dp1);
    vec3 T = dp2perp * duv1.x + dp1perp * duv2.x;
    vec3 B = dp2perp * duv1.y + dp1perp * duv2.y;
    float invmax = inversesqrt(max(dot(T, T), dot(B, B)));
    return mat3(T * invmax, B * invmax, N);
}

void main() {
    vec3 N = normalize(fragNormal);

    // Macro splat weight from terrain slope (geometric normal): 1 on flats,
    // 0 on cliffs. smoothstep gives a soft transition band.
    float flatness = smoothstep(0.55, 0.80, N.y);

    vec3 albedo = mix(texture(texture1, fragTexCoord).rgb, texture(texture0, fragTexCoord).rgb, flatness);
    vec3 nSteep = texture(texture3, fragTexCoord).rgb * 2.0 - 1.0;
    vec3 nFlat = texture(texture2, fragTexCoord).rgb * 2.0 - 1.0;
    vec3 nmap = normalize(mix(nSteep, nFlat, flatness));

    mat3 tbn = cotangent_frame(N, fragPosition, fragTexCoord);
    vec3 n = normalize(tbn * nmap);

    float diff = max(dot(n, normalize(lightDir)), 0.0);
    finalColor = vec4(albedo * (ambient + lightColor * diff), 1.0);
}
)";

Texture2D load_texture_or(const char* path, Image fallback) {
  if (FileExists(path)) {
    UnloadImage(fallback);
    return LoadTexture(path);
  }
  TraceLog(LOG_WARNING, "TexturedStyle: '%s' not found, using generated fallback", path);
  Texture2D tex = LoadTextureFromImage(fallback);
  UnloadImage(fallback);
  return tex;
}

void configure_tiling(Texture2D& tex) {
  GenTextureMipmaps(&tex);  // required for anisotropic filtering / no shimmer
  SetTextureFilter(tex, TEXTURE_FILTER_ANISOTROPIC_16X);
  SetTextureWrap(tex, TEXTURE_WRAP_REPEAT);
}

}  // namespace

TexturedStyle::TexturedStyle() {
  shader_ = LoadShaderFromMemory(kTexturedVertexShader, kTexturedFragmentShader);
  uv_scale_loc_ = GetShaderLocation(shader_, "uvScale");

  // raylib auto-wires texture0/1/2, but not texture3. Set all four map sampler
  // locations explicitly so DrawModel binds every material-map slot we use.
  shader_.locs[SHADER_LOC_MAP_DIFFUSE] = GetShaderLocation(shader_, "texture0");
  shader_.locs[SHADER_LOC_MAP_METALNESS] = GetShaderLocation(shader_, "texture1");
  shader_.locs[SHADER_LOC_MAP_NORMAL] = GetShaderLocation(shader_, "texture2");
  shader_.locs[SHADER_LOC_MAP_ROUGHNESS] = GetShaderLocation(shader_, "texture3");

  const Vector3 light_dir = Vector3Normalize(Vector3{0.45f, 0.8f, 0.35f});
  SetShaderValue(shader_, GetShaderLocation(shader_, "lightDir"), &light_dir, SHADER_UNIFORM_VEC3);
  const Vector3 light_color = {1.0f, 0.97f, 0.92f};
  SetShaderValue(shader_, GetShaderLocation(shader_, "lightColor"), &light_color, SHADER_UNIFORM_VEC3);
  const Vector3 ambient = {0.30f, 0.31f, 0.33f};
  SetShaderValue(shader_, GetShaderLocation(shader_, "ambient"), &ambient, SHADER_UNIFORM_VEC3);

  textures_[0] = load_texture_or(kFlatAlbedoPath,
                                 GenImageChecked(512, 512, 32, 32, Color{170, 140, 100, 255}, Color{120, 95, 65, 255}));
  textures_[1] = load_texture_or(kSteepAlbedoPath,
                                 GenImageChecked(512, 512, 32, 32, Color{150, 70, 45, 255}, Color{110, 50, 35, 255}));
  textures_[2] = load_texture_or(kFlatNormalPath, GenImageColor(4, 4, Color{128, 128, 255, 255}));
  textures_[3] = load_texture_or(kSteepNormalPath, GenImageColor(4, 4, Color{128, 128, 255, 255}));
  for (int i = 0; i < kTextureCount; ++i) {
    configure_tiling(textures_[i]);
  }
}

TexturedStyle::~TexturedStyle() {
  for (int i = 0; i < kTextureCount; ++i) {
    UnloadTexture(textures_[i]);
  }
  UnloadShader(shader_);
}

Model TexturedStyle::build_model(const Heightmap& heightmap, Palette /*palette*/) {
  MeshParams params;
  params.cell_size = kCellSize;
  params.flat_shading = false;  // smooth, so the textures read continuously

  Model model = LoadModelFromMesh(build_mesh(heightmap, params));

  default_shader_ = model.materials[0].shader;
  model.materials[0].shader = shader_;
  // Map slots 0..3 line up with the sampler uniforms texture0..texture3.
  for (int i = 0; i < kTextureCount; ++i) {
    default_maps_[i] = model.materials[0].maps[i].texture;
    model.materials[0].maps[i].texture = textures_[i];
  }
  return model;
}

void TexturedStyle::release_model(Model& model) {
  // Restore defaults so UnloadModel frees none of the style's resources.
  model.materials[0].shader = default_shader_;
  for (int i = 0; i < kTextureCount; ++i) {
    model.materials[0].maps[i].texture = default_maps_[i];
  }
  UnloadModel(model);
}

void TexturedStyle::update_uniforms() {
  SetShaderValue(shader_, uv_scale_loc_, &uv_scale_, SHADER_UNIFORM_FLOAT);
}

}  // namespace terrain
