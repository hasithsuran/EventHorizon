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
| SceneView | `QQuickFramebufferObject` exposed to QML as `SceneView` (module `EvH.SimFy`); holds `source`, `cameraYaw`, `cameraPitch` on the GUI thread |
| SceneRenderer | Render-thread half of SceneView: owns the shader program and model, frames the camera on the model's bounds, draws into a 4x MSAA FBO |
| Model | Loads a model file through Assimp, bakes node transforms, uploads meshes/materials/textures to the GPU |

## Threading

Qt Quick may render on a dedicated thread, so GUI state and GL state are split:

```
 GUI thread                               render thread (GL context current)
 ──────────                               ─────────────────────────────────
 Main.qml DragHandler
      │ cameraYaw / cameraPitch
      ▼
 SceneView ── update() ──▶ synchronize() ─▶ SceneRenderer  (copies source + angles)
   (QML item)              (GUI blocked)       │
                                               ▼
                                           render()  ─▶ FBO ─▶ composited by Qt Quick
```

`SceneRenderer` loads the model lazily in the first `render()` after the
source changes, since GL resources must be created with the context current.

## Rendering Pipeline

```
 space_rover.glb ──▶ Assimp (triangulate, pre-transform, flip UVs)
                          │
                          ▼
                 ┌──────────────────┐   VAO/VBO/EBO + base color textures
                 │      Model       │ ─────────────────────────────────────┐
                 └──────────────────┘                                      │
                                                                           ▼
                 ┌──────────────────┐  view/projection, lights   ┌──────────────────┐
                 │  SceneRenderer   │ ─────────────────────────▶ │  GLSL 330 shader │
                 └──────────────────┘                            └──────────────────┘
```

- Materials: glTF base color factor and base color texture (embedded PNG/JPEG supported)
- Opaque meshes are drawn first; `BLEND` materials are drawn last with depth writes off
- Shading: Blinn-Phong key + fill light, hemisphere ambient, linear-space lighting with tone mapping
- Not yet used: normal, metallic/roughness and occlusion maps

## Runtime Assets

The `.glb` file is too large to embed through Qt's resource compiler, so the
build copies `assets/` next to the `SimFy` executable; `main()` passes its
path to `Main.qml` as the `modelSource` property. `SceneView.source` must be a
local file for the same reason (Assimp cannot read from Qt resources).

## See Also

- <a href="../../html/index.html">xECU-pro system architecture</a>
