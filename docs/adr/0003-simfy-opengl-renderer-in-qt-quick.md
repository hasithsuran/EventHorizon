# ADR 0003: Keep SimFy's OpenGL renderer inside Qt Quick

- **Status:** Accepted
- **Date:** 2026-11-30

## Context

When SimFy moved to Qt Quick ([ADR 0002](0002-qml-for-compositor-hosted-apps.md)), it already had a working renderer:
Assimp model loading, GLSL 330 Blinn-Phong shading with a key light, fill light
and hemisphere ambient, and alpha-blended materials, drawn into a
`QOpenGLWidget`. Qt Quick renders through its RHI and may do so on a separate
render thread, so raw OpenGL needs a defined integration point.

## Decision

Host the existing renderer in a `QQuickFramebufferObject`:

- `SceneView` (the QML item) keeps GUI-thread state: source, status and camera
  angles. `Rendering::SceneRenderer` runs on the render thread, copies that
  state in `synchronize()` and draws into a 4x MSAA framebuffer object that Qt
  Quick composites.
- `main()` forces `QSGRendererInterface::OpenGL` and requests an OpenGL 3.3
  core context before the application starts.
- The item sets `mirrorVertically` because the framebuffer object is rendered
  with OpenGL's bottom-left origin.

## Consequences

- Shaders, lighting and model code carried over unchanged, so the scene looks
  the same as before.
- SimFy cannot run on Qt Quick's Vulkan, Metal or Direct3D backends.
- Everything visual (materials, lights, camera) remains custom code; normal,
  metallic/roughness and occlusion maps are still unused.

## Alternatives considered

- **Qt Quick 3D.** Would remove the custom renderer, the shaders and Assimp
  (`RuntimeLoader` or build-time conversion with `balsam`), add physically
  based materials using the normal and metallic/roughness maps, provide an
  orbit camera controller, and work on any graphics backend; it also has a
  particle system. Rejected: it is a rewrite and changes the look (lighting
  would need retuning).
- **Render under or over the scene graph** (`QQuickWindow::beforeRendering` /
  `afterRendering`). Avoids the extra framebuffer, but the scene can then only
  fill the whole window and cannot be composed with other items as easily.
