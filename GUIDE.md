# Raylib Terrains Practice Guide

This repo is my sandbox for learning how terrain gets made and drawn in a game. Each technique is its own small executable in `bin/`. Every executable sits on a shared set of libraries in `lib/`, so you can compare approaches without any of them getting in each other's way.

This guide covers the shared pieces first, since every example uses them. Then it covers each example in the order I'd learn them. For each one I explain what it does, how it works, and why I built it.

## Building and running

Everything is C++20 with CMake, and raylib is fetched for you.

```sh
cmake -B build
cmake --build build
./build/terrain_explorer     # or: blender, chunking, marching_cubes, voxel
```

Textures and models are loaded through an absolute `PROJECT_ASSET_DIR` that CMake bakes in. You can launch from any working directory and the assets still load.

**Controls in every example** (from `FlyCamera`):

| Input | Action |
| --- | --- |
| Right mouse (hold) + move | Look around |
| `W` `A` `S` `D` | Move |
| `Q` / `E` | Down / up |
| `Shift` | Sprint (3x) |

## How the project is laid out

```
lib/core/      window, game loop, fly camera, scene interface
lib/terrain/   noise, heightmaps, generators, meshing, shaders, render styles
bin/<name>/    one example: a main.cpp plus one IScene implementation
```

`CMakeLists.txt` has an `add_terrain_module(name)` function. It globs `bin/<name>/*.cpp` into an executable and links it against `terrains_core` and `terrains_terrain`. To add an example, make a folder and add one line.

### The scene pattern (`lib/core`)

Every example is the same shape, which is why they're easy to compare:

```cpp
int main() {
  Application app(std::make_unique<SomeScene>());
  app.run();
}
```

- `IScene` (`scene.hpp`) is a small interface: `on_enter`, `on_exit`, `on_update`, `on_draw_3d`, `on_draw_2d`.
- `Application` opens the window, runs the loop, and calls the scene's hooks. It knows nothing about any specific demo.
- `Application::run()` calls `on_exit()` *before* the window closes. GPU resources (meshes, shaders, textures) have to be freed while the OpenGL context still exists. This is easy to get wrong.
- Some `main.cpp` files reposition the camera before `run()` so the scene is framed nicely (`voxel`, `marching_cubes` and `chunking` do this).

### The terrain toolkit (`lib/terrain`)

This is where the real learning is. The pieces stack on top of each other:

1. **Noise** (`noise.hpp`). `hash_to_unit` turns integer coordinates plus a seed into a stable pseudo-random number. `value_noise` interpolates those numbers smoothly (it uses the quintic "smootherstep" so there are no grid creases). Everything is deterministic: same coordinate and seed always give the same value. That's what lets a whole world come from one integer.
2. **Fractal noise.** Raw value noise looks like soft blobs. Layering it is what makes it look like land.
   - `fbm` sums octaves, each with higher frequency (`lacunarity`) and lower amplitude (`gain`). This gives you rolling hills.
   - `ridged` folds each octave with `1 - |2n - 1|` so the peaks become sharp crests. This gives you mountains.
3. **Heightmap** (`heightmap.hpp`). A 2D grid of heights. It has no rendering logic. It can interpolate (`sample`, which is how you'd stand a character on the ground) and compute surface normals by central differences (`normal_at`).
4. **Generators** (`generators.hpp`). Seven `TerrainType` recipes. Each one is a function from a cell to a height in `[0, 1]`, built from the same noise primitives:

   | Type | Recipe |
   | --- | --- |
   | Plains | fBm at 12% amplitude |
   | Rolling Hills | plain fBm |
   | Mountains | ridged noise raised to a power to deepen valleys |
   | Mesa | fBm quantized into 6 terraces, plus a little fine noise |
   | Island | fBm multiplied by a radial falloff so the edges sink |
   | Dunes | sine ridges whose crest line is bent by noise (*domain warping*) |
   | Canyon | domain-warped channels carved by `|fbm - 0.5|`, a smoothstep plateau, then quantized into strata |

   Grids are capped at 254x254. raylib's indexed meshes use 16-bit indices, so more than 65,535 vertices would overflow.
5. **Meshing** (`terrain_mesh.hpp`). `build_mesh` turns a heightmap into a raylib `Mesh` with two modes:
   - **Smooth** shares vertices (indexed) and averages normals.
   - **Flat** gives every triangle its own three vertices with the face normal. That's the faceted low-poly look. It costs about 6x the vertices but has no 16-bit limit.

   Vertex colors come from a height ramp plus a slope term, so steep faces trend toward bare rock. There are two palettes: `Natural` (sand, grass, rock, snow) and `Desert` (the red/ochre bands for canyons).
6. **Lighting** (`lighting.hpp`). One tiny GLSL directional-light shader: Lambert diffuse plus flat ambient, tinted by vertex color. The GLSL is embedded as strings, so there are no shader files to resolve.
7. **Render styles** (`render_style.hpp`). This is the Strategy pattern. A `TerrainType` says *what the land is*. An `IRenderStyle` says *how it looks*. Keeping those separate means any geometry can use any look.
   - `LowPolyStyle`: flat shading, vertex-color ramp, the directional shader.
   - `TexturedStyle`: smooth shading, two tiled PBR materials (sandy gravel on flats, red laterite on cliffs) blended by slope in the fragment shader, with normal mapping. It rebuilds the tangent frame from screen-space derivatives, so the mesh needs no tangents. If a texture file is missing it falls back to a generated one, so it always runs.

One ownership rule shows up in every example. When I swap a model's shader or textures for my own, I put raylib's defaults back *before* `UnloadModel`. Otherwise `UnloadModel` frees resources the style still owns.

---

## Example 1: `terrain_explorer`

**Purpose:** the starting point. It shows heightmap terrain end to end: noise, then heightmap, then mesh, then shader. It also lets you flip the variables and see what each one does.

**How it works:** `TerrainScene` holds a `TerrainType`, a `GenParams` (size, seed, frequency, height scale) and a list of render styles. `regenerate()` runs the whole pipeline:

```
generate(type, params) -> Heightmap -> style.build_model(heightmap, palette) -> Model
```

Any key that changes something releases the old model and calls `regenerate()`. The palette is chosen from the geology (`Canyon` gets `Desert`, everything else gets `Natural`), not from the render style.

**Controls:**

| Key | Action |
| --- | --- |
| `TAB` | Next terrain type |
| `V` | Switch render style (Low-Poly / Textured) |
| `R` | New seed |
| `F` | Wireframe |
| `Up` / `Down` | Height scale +/- 5 |

**What to try:**
- Cycle through all seven types with `TAB` in Low-Poly. Then read `generators.cpp` next to what you see. Plains vs. Hills is just amplitude. Mountains vs. Hills is `ridged` instead of `fbm`.
- Turn on wireframe (`F`) and switch between styles. Flat shading has about 6x the vertices.
- On Canyon, compare Low-Poly and Textured. Flat shading makes each strata step a crisp facet. Textured shows slope-based splatting, with gravel on the flats and red soil on the cliffs.

**Limitation to keep in mind:** a heightmap stores *one height per (x, z)*. It can never represent an overhang or a cave. The `marching_cubes` example exists to get past that.

---

## Example 2: `blender`

**Purpose:** shows the other way terrain gets into a game, which is loading a mesh an artist authored. Everything else in this repo generates geometry in code. This one loads it from disk with `LoadModel`.

**How it works:** the repo doesn't ship a Blender file. On first run, `ensure_exported_model()` generates a Rolling Hills terrain (seed 7), builds a smooth mesh and calls `ExportMesh` to write `assets/blender/terrain_export.obj`. That stands in for a DCC export. The scene then loads that file back like any external asset. If the file already exists, it skips the export.

It also uses a *different shader* from the rest of the project. `.obj` carries positions, UVs and normals but no vertex colors. So this shader lights a uniform `albedo` (a dry-grass tan) instead of reading vertex color.

**To use your own model:** put your export in `assets/blender/` and point `kModelPath` at it.

**Gotchas:**
- Blender is **Z-up** and raylib is **Y-up**. Export glTF with "+Y up", or rotate the model -90 degrees about X on load.
- The on-screen hint says `.glb`. The code currently loads the `.obj` it generates, and `LoadModel` handles both.
- Only `materials[0]` is rewired. A multi-material model would need each material handled.

**Takeaway:** an asset pipeline is mostly format and orientation housekeeping. The loaded mesh draws through the same shader and `DrawModel` path as everything else.

---

## Example 3: `chunking`

**Purpose:** teaches how to build a world that *never ends* without running out of memory or stalling the frame. It covers three ideas that every large-world game uses: chunking, level of detail (LOD) and streaming.

**How it works** (`ChunkedTerrainScene`):

1. **Heights come from a world-space function.** `height_at(wx, wz, seed)` is `fbm` of world coordinates, not chunk-local ones. A chunk is just a window onto that function, so neighboring chunks agree at their borders and there are no seams. Normals are computed by sampling the function around each vertex, for the same reason.
2. **Chunks.** The world is a grid of chunks, each 64 cells (`kRes = 65` vertices) wide. They're stored in an `unordered_map` keyed by the packed `(cx, cz)` coordinates.
3. **Streaming.** Every frame, `update_streaming`:
   - finds the camera's chunk and builds a list of missing chunks inside `kStreamRadius` (4),
   - sorts them nearest-first,
   - builds at most `kMaxNewPerFrame` (3) of them, so a fast flight causes small hiccups instead of one big one,
   - frees chunks farther than radius + 1. The extra ring is *hysteresis*, so a chunk on the boundary doesn't load and unload repeatedly.
4. **LOD.** Each chunk prebuilds three meshes at strides 1, 2 and 4, so a far chunk has 1/4 or 1/16 of the vertices. At draw time the distance from the camera picks one (under 1.6 chunk spans is LOD0, under 3.2 is LOD1, otherwise LOD2).
5. **Skirts.** Neighboring chunks at different LODs have different edge vertices, so cracks can open between them. Each chunk gets a wall hanging down from its edges (deeper at coarser LODs) that hides the gap. Backface culling is turned off while drawing so the skirts are visible from any angle.

The HUD shows how many chunks are loaded and drawn, the LOD split, and how many were built this frame.

**What to try:** fly in one direction for a while. Watch "loaded" stay flat while the world keeps appearing. Watch the LOD counts shift as you move.

**Trade-offs:**
- Prebuilding all 3 LODs per chunk spends memory to save time at draw. Building the coarser ones on demand is the alternative.
- Chunk generation is on the main thread. A real engine would hand it to worker threads, which this example doesn't do.
- Skirts are cheap and effective, but they hide the crack rather than fix it. Other approaches stitch the edges.

---

## Example 4: `voxel`

**Purpose:** Minecraft-style terrain, but mainly a lesson in **meshing**. The terrain data is trivial. What matters is how you turn blocks into triangles without drowning the GPU.

**How it works** (`VoxelScene`):

- The world is 72x40x72 voxels. Terrain is stored as one height per column (from `fbm`). A voxel is solid if `y < column height`, and anything out of bounds is empty.
- Material depends on depth below the column top: grass cap, 3 layers of dirt, then stone.
- Two meshers build from the same data, and you can toggle between them:
  - **Naive** emits a quad for every exposed face of every solid voxel. It checks each neighbor and skips hidden faces. It's simple and correct, and it makes a lot of triangles.
  - **Greedy** sweeps the volume once per axis. For each slice it builds a 2D mask of exposed faces, where the sign encodes which way the face points and the magnitude encodes the material. Then it peels off the largest rectangles it can from the mask. One big quad replaces many. Faces only merge if they share a material, so colors stay correct.
- Each face gets an explicit outward normal, so triangle winding doesn't matter. The scene draws with backface culling off.

**Controls:** `G` toggles naive/greedy. `R` reseeds.

**What to try:** press `G` and watch the triangle count in the HUD. The flat grass tops are where greedy wins most. A whole flat area collapses into a few rectangles. Wireframe-style thinking helps here: picture the quads, not the cubes.

**Trade-offs:** greedy meshing is much cheaper to render but costs more CPU to build and gets more complex when you add per-voxel lighting or ambient occlusion. Real voxel engines do it per chunk, which pairs well with the `chunking` example.

---

## Example 5: `marching_cubes`

**Purpose:** gets past the heightmap's limit. A heightmap can't make an overhang or a cave because it has one height per column. Marching cubes extracts a smooth surface from a full **3D density field**, so overhangs fall out naturally.

**How it works** (`MarchingCubesScene`):

1. **The density function.** `density(x, y, z)` returns a number where **> 0 is solid and 0 is the surface**. It starts as a heightfield (`surface - y`, using the familiar 2D `fbm`). Then it adds a 3D noise term (`fbm3`, with its own 3D value noise, since `noise.hpp` is 2D only). The 3D term pushes the surface in and out, and that's what creates overhangs.
2. **Sample once.** The density is evaluated at every grid corner (a 56x44x56 cell grid) and cached. That way each corner is computed once, not once per neighboring cube.
3. **March the cubes.** For each cube:
   - set one bit per corner that's solid. That gives an 8-bit `cube_index` from 0 to 255,
   - look up `kEdgeTable[cube_index]` to find which of the 12 edges the surface crosses (zero means the cube is entirely inside or outside, so skip it),
   - place a vertex on each crossed edge by **linear interpolation** of the two corner densities to find where the value hits zero,
   - look up `kTriTable[cube_index]` to see how to connect those vertices into up to 5 triangles.
4. **Normals.** Each vertex's normal is the negative gradient of the density, estimated by central differences. It points from solid toward empty, so lighting is smooth even though the mesh is triangles.

The lookup tables in `mc_tables.hpp` are the canonical Paul Bourke tables. They encode all the topological cases once, so you don't write 256 cases by hand.

**Controls:** `R` reseeds.

**What to try:** fly around and under the surface. Look for ledges and arches that no heightmap example can produce. Then try raising `kOverhang` or `kField3Freq` in the scene file and see how the shape changes.

**Trade-offs:**
- The mesh is non-indexed, so vertices are duplicated across triangles. That's simple but wasteful.
- It's a full-volume sweep done on the main thread. Larger worlds would use chunks, as in the `chunking` example.
- The original table has some ambiguous cases that can leave tiny holes. It's fine for terrain.

---

## How the examples relate

| Example | Data model | Core lesson |
| --- | --- | --- |
| `terrain_explorer` | 2D heightmap | Noise recipes, meshing, flat vs. smooth shading, texture splatting |
| `blender` | Authored mesh file | Asset loading, Y-up vs. Z-up, shaders for meshes without vertex color |
| `chunking` | Heightfunction in world space | Streaming, LOD, hiding seams |
| `voxel` | Boolean grid | Meshing efficiency (naive vs. greedy) |
| `marching_cubes` | 3D density field | Smooth isosurfaces, overhangs and caves |

If you only have time for a few, my suggested order is `terrain_explorer`, then `chunking`, then `marching_cubes`. That runs from "how do I make land" to "how do I make a lot of it" to "how do I make land a heightmap can't."

## Ideas for taking it further

- Per-chunk voxel and marching-cubes worlds, using the streaming from `chunking`.
- Moving chunk generation to a worker thread.
- Using `Heightmap::sample` to put a character on the terrain.
- Erosion passes on the heightmap.
- Normal-based stitching for LOD edges instead of skirts.

---
> © 2026 Tyler R. Suehr
