# SimFy Shaders

[← Back to SimFy architecture](architecture.md)

This page explains the GLSL in `apps/SimFy/src/renderer/shaders`: what each
file does, how the
files are put together into shader programs, and where to change things.

## How the Files Become Programs

Each file is one piece of GLSL 3.30 core. There are two kinds:

- **Stage files** (`.vert`, `.frag`) contain a `main()`. Each one is the last
  piece of one shader stage.
- **Chunk files** (`.glsl`) have no `main()`. They declare shared uniforms,
  constants and functions that several stages use.

None of the files has a `#version` line. Instead, `Shaders.cpp` builds each
stage by writing `#version 330 core`, then the chunks the stage needs, then
the stage file. GLSL 3.30 has no `#include`, so this concatenation replaces it.
A stage file can therefore use anything declared in the chunks that come
before it. The header comment of each file names the chunks it depends on.

The files are embedded in the binary as Qt resources under `:/simfy/shaders/`
(see `qt_add_resources` in `CMakeLists.txt`) and read with `QFile` the first
time they are needed. **A new file has to be added to that resource list**, or
it can't be loaded. If a file is missing, the program fails to compile and
SceneRenderer logs `SimFy: <name> shader error`.

| `Shaders::` function | Stage | Assembled from |
|---|---|---|
| `modelVertex()` | vertex | `model.vert` |
| `modelFragment()` | fragment | `lighting.glsl` + `shadow.glsl` + `model.frag` |
| `modelShadowFragment()` | fragment | `model_shadow.frag` |
| `terrainVertex()` | vertex | `terrain_common.glsl` + `terrain.vert` |
| `terrainFragment()` | fragment | `terrain_common.glsl` + `lighting.glsl` + `shadow.glsl` + `terrain.frag` |
| `terrainShadowFragment()` | fragment | `depth_only.frag` |
| `dustVertex()` | vertex | `terrain_common.glsl` + `dust.vert` |
| `dustFragment()` | fragment | `lighting.glsl` + `shadow.glsl` + `dust_shape.glsl` + `dust.frag` |
| `dustShadowFragment()` | fragment | `dust_shape.glsl` + `dust_shadow.frag` |

SceneRenderer links these stages into six programs. Each shadow program reuses
the vertex shader of the matching main program; it is drawn with the sun's
view and projection matrices instead of the camera's.

| Program | Vertex | Fragment | Used in |
|---|---|---|---|
| model | `modelVertex()` | `modelFragment()` | main pass |
| terrain | `terrainVertex()` | `terrainFragment()` | main pass |
| dust | `dustVertex()` | `dustFragment()` | main pass |
| model shadow | `modelVertex()` | `modelShadowFragment()` | shadow pass, depth layer |
| terrain shadow | `terrainVertex()` | `terrainShadowFragment()` | shadow pass, depth layer |
| dust shadow | `dustVertex()` | `dustShadowFragment()` | shadow pass, dust layer |

## Frame Order

```
 shadow pass (from the sun, into ShadowMap)          main pass (from the camera, into the MSAA FBO)
 ──────────────────────────────────────────          ──────────────────────────────────────────────
 depth layer, only when the sun or scene changed:    terrain   terrain.vert / terrain.frag
   terrain   terrain.vert / depth_only.frag          rover     model.vert / model.frag
   rover     model.vert / model_shadow.frag          dust      dust.vert / dust.frag
 dust layer, every frame while dust is on:                     (blended, no depth writes)
   dust      dust.vert / dust_shadow.frag
                     │
                     └── sampled by shadow.glsl ──▶ terrain, rover and dust in the main pass
```

## Shared Chunks

### `lighting.glsl`

The one lighting model that the rover, terrain and dust share, so all three
look like they are in the same place.

- **Input:** `uSunDir`, the direction the sunlight travels in world space
  (set by SceneRenderer from the sun angles).
- **Constants:** sun color and strength, a fixed bluish fill light, and the
  sky and ground colors used for ambient light.
- **`shade(albedo, N, V, specStrength, shininess, sunVisibility)`:** returns
  the lit color in linear space. It adds:
  - hemisphere ambient: a blend from ground to sky color by how much the
    normal points up;
  - the sun: Blinn-Phong diffuse and specular, scaled by `sunVisibility`
    (0 in shadow, 1 in full sun);
  - the fill light: diffuse only and never shadowed, so shadows don't go
    black.
- **`encodeOutput(color)`:** turns linear color into display color with a
  Reinhard tone map and gamma 2.2. Every main-pass fragment shader ends with
  it.

### `shadow.glsl`

The shadow lookup for everything that receives shadows. It needs
`lighting.glsl` before it, for `uSunDir`.

- **Inputs:** `uShadowsEnabled`, `uShadowMap` (depth layer, texture unit 3,
  with hardware depth compare), `uDustShadowMap` (dust layer, unit 4),
  `uLightViewProj` (the sun's view-projection matrix) and `uShadowTexel` (the
  world size of one shadow map texel). ShadowMap binds them.
- **`sunVisibility(worldPos, N, withDust)`:** returns how much sunlight
  reaches a point, from 0 to 1:
  1. Moves the point a little along the normal before the lookup, more where
     the surface faces away from the sun. This keeps surfaces from shadowing
     themselves (shadow acne).
  2. Projects the point into the shadow map. Toward the edge of the map the
     shadow fades out, so the map's border never shows as a line.
  3. Takes 4×4 depth-compare samples (PCF). Each sample is itself a filtered
     2×2 compare, which gives soft shadow edges.
  4. If `withDust` is true, it multiplies by the dust layer: the fraction of
     sunlight that gets through the dust puffs.

### `terrain_common.glsl`

The terrain's layout: how a grid coordinate maps to the world and to the
height map. The terrain, dust and terrain shadow vertex shaders and the
terrain fragment shader all include it.

- **Inputs:** `uHeightTex` (unit 1; red = height, green = rock coverage),
  `uHeightTexSize`, `uCenter`, `uGroundY`, `uRadius` (the rover's bounding
  radius, the unit of length for the terrain), `uHalfSize` and `uRemapA`.
  `Terrain` binds them.
- **`remap(n)`:** spreads the grid unevenly, with dense vertices near the
  rover and sparse ones at the edge. It matches `TerrainData::remap()` on the
  CPU, which uses the same layout to store the height map.
- **`remapSlope(n)`:** the slope of `remap()`. The terrain fragment shader
  uses it to convert height differences into world slopes. The dust uses it to
  invert `remap()`.
- **`heightUv(n)`:** converts a grid coordinate into a height map texture
  coordinate, so the grid's edges land on the centers of the first and last
  texels.

### `dust_shape.glsl`

The shape of one dust puff, shared by the dust color and dust shadow passes so
a puff and its shadow match.

- **Inputs:** the varyings from `dust.vert` (`vCorner`, `vNoiseUv`, `vAlpha`,
  `vWorldPos`) and `uDetailTex` (the terrain grain texture, unit 2).
- **`dustAlpha()`:** the opacity of this fragment. It discards anything
  outside a circle, fades softly toward the circle's edge, and breaks the
  puff into wisps using the grain texture.

## Rover

### `model.vert`

Vertex shader for the rover model, used in both the main pass and the shadow
pass.

- **Attributes:** position (location 0), normal (1), texture coordinate (2),
  from `Mesh`.
- **Uniforms:** `uModel`, `uView`, `uProjection` and `uNormalMatrix`.
- Moves each vertex into world space and then onto the screen. It passes the
  world position, the world normal and the texture coordinate to the fragment
  shader.

### `model.frag`

Fragment shader for the rover in the main pass.

- **Inputs:** `uBaseColor` (the material color), `uBaseColorTex` (unit 0),
  `uHasTexture`, `uCameraPos`.
- Multiplies the material color by the texture, if there is one. Textures are
  sRGB, so they are converted to linear before lighting.
- Flips the normal on back faces, so single-sided parts are lit from both
  sides.
- Lights the color with `shade()`, with medium-strength highlights. It gets
  the shadow from `sunVisibility()`, including dust shadows, and writes the
  material's alpha so blended materials work.

### `model_shadow.frag`

Fragment shader for the rover in the shadow pass. It only writes depth.

- Computes the same alpha as `model.frag` and discards fragments below 0.5,
  so cut-out textures (grilles, decals) cast cut-out shadows.
- Blended materials don't write depth (`Model::draw()`), so they cast no
  shadow.

## Terrain

### `terrain.vert`

Vertex shader for the terrain. It needs `terrain_common.glsl`.

- **Attribute:** grid coordinate in [-1, 1]² (location 0), from `Terrain`.
- Reads the height from `uHeightTex` and places the vertex at
  `uCenter + remap(grid)` horizontally and `uGroundY + height` vertically. The
  flat grid becomes the landscape on the GPU, so the CPU never builds terrain
  geometry.
- Passes the grid coordinate and world position on. The shadow pass uses the
  same shader with the sun's matrices.

### `terrain.frag`

Fragment shader for the terrain in the main pass. It is the largest shader and
works out the ground's look per pixel.

- **Inputs:** everything from `terrain_common.glsl`, plus `uDetailTex` (grain,
  unit 2), `uDetailTexSize`, `uCameraPos` and `uFogColor` (the background
  color).
- **Normal:** from height map differences between neighboring texels,
  converted into a world-space slope with `remapSlope()`. Lighting is
  therefore smooth per pixel, however coarse the grid.
- **Detail on the normal:**
  - grain: bumps from the grain texture, stronger on rock;
  - wind ripples: a wave across the wind direction, on sand only.

  Both fade out with distance from the camera, where they would only shimmer.
- **Color:** two shades of Martian sand mixed by grain and a large-scale
  pattern, and darker basalt rock. Rock is used where the height map's rock
  coverage is high and on steep slopes. The color is converted to linear and
  lit with `shade()`: soft highlights on sand, slightly sharper ones on rock.
  It receives rover and dust shadows.
- **Edge fade:** blends toward `uFogColor` near the terrain's square edge, so
  the edge disappears into the background.

### `depth_only.frag`

An empty fragment shader for the terrain in the shadow pass. The GPU writes
the depth itself, so nothing else is needed.

## Dust

### `dust.vert`

Vertex shader for the dust puffs, used in both dust passes. It needs
`terrain_common.glsl`. The particles store no state between frames: each
puff's position is worked out from the time and its random seeds, so nothing
is simulated on the CPU.

- **Attributes:** quad corner (location 0, one per vertex), plus two
  per-instance random values from `DustParticles`:
  - `aSeed` (1): start position in the box, height, size;
  - `aMotion` (2): speed, phase, sway frequency, opacity.
- **Uniforms:** `uView`, `uProjection`, `uCameraPos` and `uTime`. In the
  shadow pass, `uCameraPos` is the sun's position.
- **Motion:** each puff drifts with the wind (the same direction as the sand
  ripples) and sways sideways. It wraps around inside a 24-radius box centered
  on the rover, using `fract()`.
- **Height:** `terrainHeight()` finds the ground height under the puff. It
  inverts `remap()` with four Newton steps and reads the height map. The puff
  floats above that height and bobs slowly. Big puffs sit higher, and a few
  rise well above the ground.
- **Billboard:** turns the quad to face the camera, using the camera's right
  and up axes from the view matrix.
- **Opacity:** thin overall and thinner higher up. It fades near the box walls
  to hide the wrap-around, and close to the camera.
- **Wisps:** gives each puff a slowly rotating window into the grain texture,
  which `dust_shape.glsl` uses to break the puff up.

### `dust.frag`

Fragment shader for the dust in the main pass. It needs `lighting.glsl`,
`shadow.glsl` and `dust_shape.glsl`.

- Gets the puff's opacity from `dustAlpha()`.
- Lights the dust with the sky color from all sides (light bouncing between
  dust grains) plus the sun. The sun term gets brighter when the camera looks
  toward the sun, because fine dust scatters light forward.
- Uses the rover's and terrain's shadows, but not the dust layer. That layer
  would also count puffs behind this one, so dust doesn't shadow itself.
  Puffs in shadow lose their sun term, which draws shafts of shadow into the
  haze.
- Writes premultiplied alpha, blended with `GL_ONE, GL_ONE_MINUS_SRC_ALPHA`.
  All puffs have the same color, so the draw order doesn't matter and the
  puffs don't need sorting.

### `dust_shadow.frag`

Fragment shader for the dust in the shadow pass. It writes into the
ShadowMap's dust layer. It needs `dust_shape.glsl`.

- Writes the puff's opacity, multiplied by 2.5 and clamped to 1: the haze is
  so thin that its real shadow would be invisible, and the boost makes it show
  as dappled light on the ground.
- The layer starts cleared to 1 and is blended with
  `GL_ZERO, GL_ONE_MINUS_SRC_COLOR`. Each puff multiplies the stored light by
  (1 − its opacity), so the result is the same in any order. `shadow.glsl`
  reads the result as the fraction of sunlight getting through.

## Where to Change Things

| To change | Edit |
|---|---|
| Sun, fill and sky colors and strength, tone mapping | `lighting.glsl` |
| Shadow softness (PCF), acne offset, edge fade | `shadow.glsl` |
| Sand and rock colors, grain, ripples, edge fade | `terrain.frag` |
| Wind direction and speed, box size, puff size, height and opacity | `dust.vert` |
| Puff shape and wisps | `dust_shape.glsl` |
| Dust color and forward scattering | `dust.frag` |
| How dark dust shadows are | `dust_shadow.frag` |
| Which chunks make up a stage | `Shaders.cpp` (and the resource list in `CMakeLists.txt`) |

The wind direction appears twice, in `dust.vert` (`kWindDir`) and
`terrain.frag` (`kRippleDir`). Change both to keep the dust moving with the
ripples.
