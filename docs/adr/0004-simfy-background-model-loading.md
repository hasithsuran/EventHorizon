# ADR 0004: Load SimFy models in the background

- **Status:** Accepted
- **Date:** 2026-11-30

## Context

SimFy loaded its model inside the first rendered frame (and, before [ADR 0003](0003-simfy-opengl-renderer-in-qt-quick.md),
inside `QOpenGLWidget::initializeGL()`), so the window stayed empty until the
whole model was ready. For the rover (`space_rover.glb`, 12 MB with nine
embedded PNG textures, mostly 1024x1024, one of them embedded three times),
loading took ~180 ms of the ~450 ms until the model was on screen. Measured in
the dev container (4-core VM) under the compositor:

| Phase | Time |
|-------|------|
| Assimp import | ~45–60 ms |
| Texture decode, convert and upload (serial) | ~105–125 ms |
| Vertex arrays and buffers | ~10 ms |

Only the GPU upload needs the OpenGL context; parsing and image decoding do not.

## Decision

Split loading into a CPU stage and a GPU stage:

- `Rendering::loadModelData()` produces a `ModelData` (vertices, indices,
  materials, decoded images) without a GL context. `SceneView` runs it on the
  global thread pool via `QtConcurrent::run` as soon as `source` is set, and
  reports progress through its `status` property.
- Textures are decoded in parallel (`QtConcurrent::blockingMap`) and converted
  to `QImage::Format_RGBA8888` on the worker, so `QOpenGLTexture` does no
  conversion on the render thread.
- Identical embedded images (same bytes) and identical external files (same
  path) are decoded and uploaded once and shared between materials.
- `SceneRenderer` picks up the finished `ModelData` in `synchronize()` and
  `Model::upload()` creates the GL objects in `render()`. Until then it only
  clears, and `Main.qml` shows "Loading model…" (or the error).
- `SceneView` keeps the `ModelData`, so a renderer recreated by Qt Quick can
  upload it again without reloading the file.

## Consequences

- The window appears immediately; the model is on screen after ~325–335 ms
  instead of ~435–470 ms (warm launch). The texture phase dropped to ~50 ms and
  the loading work on the render thread to ~10 ms (upload only).
- The rover uses ~11 MB less GPU memory because `tex_03.png` is uploaded once
  instead of three times.
- About 22 MB of decoded images stay in RAM for the lifetime of the view.
- SimFy links Qt Concurrent (part of `qt6-base-dev`).

## Alternatives considered

- **Load on the GUI thread.** Keeps the render thread free, but blocks input
  and QML while loading.
- **Keep loading in the first frame, but parallelize decoding.** Faster, but
  the window still shows nothing until the model is ready.

Further load-time work: GPU-compressed BC7 textures are proposed in [ADR 0005](0005-simfy-gpu-compressed-textures.md);
cheaper Assimp post-processing is listed under "Known Limitations" in
`apps/SimFy/docs/architecture.md`.
