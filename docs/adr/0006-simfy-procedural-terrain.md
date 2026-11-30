# ADR 0006: Procedural Mars terrain by vertex-shader displacement

- **Status:** Accepted
- **Date:** 2026-11-30

## Context

SimFy showed the rover floating in an empty scene. It needs ground under it
that reads as the Martian surface: sand with height variation, scattered rocks
and boulders, and a horizon. The repository has no terrain height maps or
textures, and the renderer is hand-written OpenGL 3.3 core
([ADR 0003](0003-simfy-opengl-renderer-in-qt-quick.md)). The orbit camera
always looks at the rover, so detail matters most near it and little at the
horizon.

## Decision

Generate the terrain procedurally on the CPU, displace a flat grid with it in
the vertex shader, and shade it per fragment.

### Layout and units

- **Model-relative units:** every length is in model radii (half the diagonal
  of the model's bounding box), so the terrain fits any model. It is a square
  of 32 radii centered under the model; height 0 is the model's lowest point.
- **Non-uniform layout:** grid and height map are laid out in a coordinate
  `n` in [-1, 1]², placed in the world at `remap(n) * 16` with
  `remap(n) = n * (a + (1 - a) n²)`, a = 0.15. Samples are ~7x denser than a
  uniform grid at the model, where the orbit camera always looks, and ~2.7x
  sparser at the fogged-out edge.

### Generation (`generateTerrain()`, thread pool, needs no GL)

Runs in parallel with the model load, rows split across the pool. The seed is
fixed, so the terrain is the same every launch; nothing in it is tiled.

- **Noise: value noise**, not Perlin. Each integer lattice point gets a hashed
  random value; the noise blends the four surrounding values with the quintic
  fade `6t⁵ − 15t⁴ + 10t³` (from Perlin's improved noise). Octaves at doubling
  frequency and halving amplitude are summed and normalized (fBm).
- **Height map** (1024², RG32F), sampled at each texel's world position:
  - *Dunes and hills:* fBm (5 octaves, ~7 radii wavelength, ±0.5 radii) plus a
    single broad octave (~22 radii, ±1.25 radii) for hills on the horizon.
  - *Flat patch:* the dunes are multiplied by a smoothstep from 1 to 2.2 radii
    around the model center, so the model stands on flat ground.
  - *Rocks:* two layers, pebbles (0.03–0.09 radii) and boulders (0.12–0.4
    radii), scattered on jittered grids, the cell-scatter idea behind Worley
    noise. Each cell holds at most one rock, with a hashed chance, position and
    size; a texel checks its 3x3 neighboring cells. A rock is a dome sunk into
    the sand, with its outline radius varied by noise (irregular shape) and
    its surface scaled by high-frequency noise (rough). Rocks overlapping the
    flat patch are skipped. The tallest rock wins and is added to the dunes.
  - *Second channel:* rock coverage (smoothstep of rock height), used for
    shading.
- **Grain texture** (256², R8): fBm with a periodic lattice so it tiles
  seamlessly; it is the only repeating element (see Consequences).

### Rendering (each frame, render thread)

1. **Upload once** (`Terrain::upload()`): a 385² grid of `n` (2 floats per
   vertex, ~0.3 M triangles), the height map (texture unit 1, linear, no
   mipmaps) and the grain texture (unit 2, mipmapped, repeating).
2. **Vertex shader:** `xz = center + remap(n) * halfSize * radius`; sample the
   height map with `textureLod` at the same `n`; `y = groundY + height * radius`.
   No geometry is rebuilt on the CPU.
3. **Fragment shader:**
   - *Normal* from height-map central differences in `n`, converted to a world
     slope by dividing by `remap'(n) * halfSize`.
   - *Detail*, faded out between 3 and 12 radii from the camera: a grain bump
     from the grain texture's gradient (stronger on rock) and sine wind ripples
     on sand only, phase-shifted by the grain.
   - *Albedo:* sand (two oranges mixed by grain and a large-scale variation)
     versus darker rock, chosen by the rock channel plus slope (steep looks
     rocky); converted from sRGB to linear.
   - *Lighting:* the shared Blinn-Phong chunk used by the model (lower, broader
     specular for sand), then tone map and gamma.
   - *Edge fade:* mixed into the background color between 55% and 95% of the
     half width from the center, hiding the square edge.
4. **Draw order:** terrain, then the model's opaque meshes, then its blended
   meshes, all in the same 4x MSAA framebuffer object.

### Integration

- `SceneView.status` becomes Ready only when both the model and the terrain
  are ready, and the renderer draws nothing before that, so the rover never
  appears without ground.
- The camera pitch is limited to 5–85° so the camera stays above the ground.

## Consequences

- The rover stands on Martian ground with no asset files or new dependencies.
- Generation takes ~140 ms in a Release build (about as long as the model
  load, in parallel) but ~400 ms in the default unoptimized build, where the
  scene therefore appears later (~0.45 s instead of ~0.33 s).
- Memory: 8 MB for the height map (kept in RAM by SceneView and on the GPU),
  ~0.3 M triangles per frame for the terrain.
- Rocks are bumps in the height field: they cannot overhang, and their
  silhouettes are limited by the grid density.
- No shadows yet, so the rover does not cast one on the ground.
- Terrain changes (size, rock density, colors) are code changes in
  `TerrainData.cpp` and the terrain shaders.
- Repetition: shapes, rocks and rock coloring never repeat. The grain texture
  repeats every ~0.6 radii (the ripples follow it) and the large-scale sand
  color variation, also taken from it, every ~11 radii (about three times
  across the terrain); visible only from high camera angles.
- Value noise shows faint grid-aligned blobs that gradient noise would not.

## Alternatives considered

- **Height map baked into a mesh on the CPU:** simpler shaders, but the mesh
  must be rebuilt for any change and cannot easily use the non-uniform layout
  for both geometry and shading.
- **Tessellation-shader displacement:** adaptive detail on the GPU, but needs
  OpenGL 4.0, above SimFy's 3.3 requirement.
- **Geometry clipmaps / CDLOD:** the standard for large, camera-centered
  terrains with a free-moving camera; more machinery than an orbit camera
  around one point needs.
- **Perlin or simplex (gradient) noise:** smoother, less grid-aligned
  features. Value noise was chosen as the simplest to implement and reason
  about; switching changes only `valueNoise()` in `TerrainData.cpp`.
- **Image assets (height map, sand and rock textures, rock meshes):** more
  realistic, but none are in the repository yet. The renderer can take them
  later by replacing `generateTerrain()` and the albedo terms in the shader.
