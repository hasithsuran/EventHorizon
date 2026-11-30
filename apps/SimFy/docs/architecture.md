# SimFy

<a href="../../html/index.html">&larr; Back to xECU-pro overview</a>

## Overview

SimFy is the xECU-pro 3D world simulator. It is a Qt Quick (QML) application
whose scene is drawn by a custom C++ item, `SceneView`, rendering the vehicle
model (`assets/space_rover.glb`, loaded with [Assimp](https://github.com/assimp/assimp))
with raw OpenGL 3.3 core, standing on procedurally generated Mars terrain
in a drifting dust haze.
`main()` forces Qt Quick onto the OpenGL graphics API so the item can share
the window's GL context.

The camera starts framed on the model. Drag with the left mouse button (or
one finger) to orbit around it: left/right rotates around the vertical axis,
up/down tilts the view (limited to 5–85°, so it stays above the ground).
There is no panning or zoom.

## Components

| Part | Role |
|------|------|
| `qml/Main.qml` | Window; hosts a `SceneView` and turns drags into camera angles with a `DragHandler` |
| SceneView | `QQuickFramebufferObject` exposed to QML as `SceneView` (module `EvH.SimFy`); holds `source`, `status`, `cameraYaw`, `cameraPitch` on the GUI thread and starts the background model load and terrain generation |
| ModelData / `loadModelData()` | CPU-side model: Assimp import, baked node transforms, base color textures decoded in parallel and de-duplicated. Needs no GL context |
| TerrainData / `generateTerrain()` | CPU-side terrain: height map with rock mask and a tileable grain texture, generated procedurally. Needs no GL context |
| SceneRenderer | Render-thread half of SceneView: owns the shader programs, model and terrain, frames the camera on the model's bounds, draws into a 4x MSAA FBO |
| Model | Uploads a ModelData's meshes, materials and textures to the GPU and draws them |
| Terrain | Uploads a TerrainData (grid, height map, grain texture) and draws it, displaced in the vertex shader |
| DustParticles | Instanced dust puffs whose motion is computed in the vertex shader from time and per-puff seeds |
| Shaders | GLSL 330 sources; model, terrain and dust share one lighting chunk |

## Threading

Loading is kept off both the GUI and the render thread, so the window shows
up immediately and the scene appears when it is ready. The terrain is
generated the same way, in parallel, as a second task started when the item is
created; `status` becomes Ready, and the renderer starts drawing, only when
both the model and the terrain are done:

```
 thread pool                 GUI thread                     render thread (GL context current)
 ───────────                 ──────────                     ─────────────────────────────────
                             Main.qml sets source
                                   │
 loadModelData() ◀── run ── SceneView  status: Loading
   Assimp import                   │      ▲ cameraYaw / cameraPitch
   decode textures (parallel)      │      └─ Main.qml DragHandler
        │                          │
        └─ ModelData ──finished──▶ SceneView  status: Ready
                                   │ update()
                                   ▼
                             synchronize() ───────────▶ SceneRenderer (takes ModelData + angles)
                             (GUI blocked)                   │
                                                             ▼
                                                         render(): upload once, draw ─▶ FBO
                                                             └─▶ composited by Qt Quick
```

Until both are ready, `render()` only clears and `Main.qml` shows a
"Loading model…" line (or the error if loading failed). The GPU upload is the
only loading work on the render thread. SceneView keeps the decoded data, so
a renderer recreated by Qt Quick (e.g. after the scene graph is invalidated)
can upload it again without reloading the file.

## Rendering Pipeline

```
 space_rover.glb ──▶ loadModelData(): Assimp (triangulate, pre-transform, flip UVs),
                          │           PNG/JPEG decode to RGBA8888
                          ▼
                 ┌──────────────────┐   VAO/VBO/EBO + base color textures
                 │      Model       │ ─────────────────────────────────────┐
                 └──────────────────┘                                      │
                                                                           ▼
                 ┌──────────────────┐  view/projection, lights   ┌──────────────────┐
                 │  SceneRenderer   │ ─────────────────────────▶ │  GLSL 330 shader │
                 └──────────────────┘                            └──────────────────┘
```

- Materials: glTF base color factor and base color texture (embedded PNG/JPEG supported);
  identical embedded images are decoded and uploaded once
- Opaque meshes are drawn first; `BLEND` materials are drawn last with depth writes off
- Shading: Blinn-Phong key + fill light, hemisphere ambient, linear-space lighting with tone mapping
- Not yet used: normal, metallic/roughness and occlusion maps

## Runtime Assets

The `.glb` file is too large to embed through Qt's resource compiler, so the
build copies `assets/` next to the `SimFy` executable; `main()` passes its
path to `Main.qml` as the `modelSource` property. `SceneView.source` must be a
local file for the same reason (Assimp cannot read from Qt resources).

## Terrain

The ground is generated, not loaded: see
<a href="../../html/md_docs_adr_0006_simfy_procedural_terrain.html">ADR 0006</a>
for the reasoning and alternatives.

```
 generateTerrain() (thread pool)            Terrain (render thread)
 ─────────────────────────────              ───────────────────────
 height map 1024², RG32F                    grid 385² of n in [-1,1]²
   r: dunes + hills (fBm value noise)         │
      + pebbles / boulders (jittered grid)    ▼
   g: rock coverage                         vertex shader: xz = center + remap(n) · halfSize
 grain texture 256², R8, tileable                          y  = groundY + height(n)
                                              │
                                              ▼
                                            fragment shader: normal from height-map
                                              differences, sand/rock albedo, grain bump,
                                              wind ripples, shared lighting, edge fog
```

- **Units:** lengths are in model radii (the radius of the model's bounding
  box), so the terrain fits any model. It spans 32 radii, centered under the
  model, with height 0 at the model's lowest point.
- **Non-uniform layout:** grid and height map are laid out in the coordinate
  `n`, placed at `remap(n) = n · (a + (1 − a) n²)` with a = 0.15, so samples
  are dense near the model (where the camera looks) and sparse at the edge.
  Shading normals divide height differences by `remap'(n)` to get world slopes.
- **Flat patch:** within one radius of the model center the ground is flat and
  rock-free, blending into the dunes over the next 1.2 radii.
- **Texture units:** 0 model base color, 1 terrain height map, 2 terrain grain
  (the dust samples units 1 and 2 too, via `Terrain::bindTextures()`).
- **Tuning:** dune/hill amplitudes, rock layers (`kPebbles`, `kBoulders`) and
  sizes are in `TerrainData.cpp`; colors, grain and ripple strength in the
  terrain fragment shader (`Shaders.cpp`).

## Dust Haze

See <a href="../../html/md_docs_adr_0007_simfy_dust_particles.html">ADR 0007</a>.

- **Stateless particles:** 4000 puffs store only random seeds; the vertex
  shader computes drift, sway and bobbing from `uTime`, wraps them in a box of
  24 radii around the model (`fract`), lifts them above the terrain by sampling
  its height map, and billboards them toward the camera. One instanced draw.
- **Blending:** drawn last, depth-tested without depth writes, premultiplied
  alpha (`GL_ONE, GL_ONE_MINUS_SRC_ALPHA`). All puffs share one color, so no
  sorting is needed.
- **Animation:** `SceneView` requests a new frame after every presented frame
  (`QQuickWindow::frameSwapped`) while `dustEnabled` is true and the scene is
  Ready, so SimFy renders continuously; otherwise it renders on demand.
- **Tuning:** count in `DustParticles.h`; wind, box size, height, size,
  opacity and color in the dust shaders (`Shaders.cpp`).

## Known Limitations

- Textures are decoded from PNG and uploaded uncompressed at every launch
  (~55 ms and 33.6 MB of GPU memory for the rover). GPU-compressed BC7
  textures are proposed but deferred: see <a href="../../html/md_docs_adr_0005_simfy_gpu_compressed_textures.html">ADR 0005</a>.
- SimFy renders continuously while the dust is on (constant GPU/CPU use);
  set `dustEnabled: false` to render on demand.
- Dust puffs have hard edges where they cut through the rover or hills (no
  soft particles: the MSAA scene depth is not available as a texture).
- No shadows: the rover casts none on the terrain, so it can look like it
  floats slightly. Shadow mapping is the natural next step for the renderer.
- Terrain generation takes ~140 ms in a Release build but ~400 ms in the
  default unoptimized build, delaying the scene there (it waits for both
  model and terrain).
- The Assimp import (~45–60 ms) always runs `aiProcess_JoinIdenticalVertices`
  and `aiProcess_GenSmoothNormals`, although glTF files normally already have
  indexed vertices and normals. Dropping them, or generating normals only for
  meshes without any, may cut import time; measure before changing.

## See Also

- <a href="../../html/index.html">xECU-pro system architecture</a>
