# SimFy

<a href="../../html/index.html">&larr; Back to xECU-pro overview</a>

## Overview

SimFy is the xECU-pro 3D world simulator. It is a Qt Quick (QML) application
whose scene is drawn by a custom C++ item, `SceneView`, rendering the vehicle
model (`assets/space_rover.glb`, loaded with [Assimp](https://github.com/assimp/assimp))
with raw OpenGL 3.3 core. `main()` forces Qt Quick onto the OpenGL graphics API
so the item can share the window's GL context.

The camera starts framed on the model. Drag with the left mouse button (or
one finger) to orbit around it: left/right rotates around the vertical axis,
up/down tilts the view (limited to ±85°). There is no panning or zoom.

## Components

| Part | Role |
|------|------|
| `qml/Main.qml` | Window; hosts a `SceneView` and turns drags into camera angles with a `DragHandler` |
| SceneView | `QQuickFramebufferObject` exposed to QML as `SceneView` (module `EvH.SimFy`); holds `source`, `status`, `cameraYaw`, `cameraPitch` on the GUI thread and starts background model loads |
| ModelData / `loadModelData()` | CPU-side model: Assimp import, baked node transforms, base color textures decoded in parallel and de-duplicated. Needs no GL context |
| SceneRenderer | Render-thread half of SceneView: owns the shader program and model, frames the camera on the model's bounds, draws into a 4x MSAA FBO |
| Model | Uploads a ModelData's meshes, materials and textures to the GPU and draws them |

## Threading

Loading is kept off both the GUI and the render thread, so the window shows
up immediately and the model appears when it is ready:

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

Until the model is ready, `render()` only clears and `Main.qml` shows a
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

## Known Limitations

- Textures are decoded from PNG and uploaded uncompressed at every launch
  (~55 ms and 33.6 MB of GPU memory for the rover). GPU-compressed BC7
  textures are proposed but deferred: see <a href="../../html/md_docs_adr_0005_simfy_gpu_compressed_textures.html">ADR 0005</a>.
- The Assimp import (~45–60 ms) always runs `aiProcess_JoinIdenticalVertices`
  and `aiProcess_GenSmoothNormals`, although glTF files normally already have
  indexed vertices and normals. Dropping them, or generating normals only for
  meshes without any, may cut import time; measure before changing.

## See Also

- <a href="../../html/index.html">xECU-pro system architecture</a>
