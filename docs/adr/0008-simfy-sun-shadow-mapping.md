# ADR 0008: Directional sun with shadow-mapped rover and dust shadows

- **Status:** Accepted
- **Date:** 2026-12-01

## Context

SimFy lit the scene with a "key light" whose direction was a constant in the
shared GLSL lighting chunk, and drew no shadows. The rover looked like it
floated slightly above the terrain ([ADR 0006](0006-simfy-procedural-terrain.md)),
and the dust haze ([ADR 0007](0007-simfy-dust-particles.md)) neither shaded the
ground nor darkened where the rover blocked the sun. The renderer is
hand-written OpenGL 3.3 core
([ADR 0003](0003-simfy-opengl-renderer-in-qt-quick.md)).

## Decision

Make the key light an explicit directional **sun**, controllable from QML, and
give it a **shadow map** that both the rover and the dust particles cast into.

### Sun

- `SceneView.sunAzimuth` / `sunElevation` (degrees, same convention as the
  camera angles; elevation clamped to 5–90°). The default matches the old key
  light. `Main.qml` moves the sun with a right-button drag.
- `SceneRenderer` turns the angles into `uSunDir`, a uniform of the shared
  lighting chunk, so the rover, terrain and dust are lit by the same sun.

### Shadow map (`ShadowMap`)

One 4096² framebuffer seen from the sun through an orthographic box of ±8
model radii around the model (~0.004 radii per texel). Its depth range grows as
`extent / tan(elevation)` so low suns still fit the ground. It has two layers:

| Layer | Format | Content | Redrawn |
|-------|--------|---------|---------|
| Depth | `DEPTH_COMPONENT24`, hardware compare | nearest opaque caster: rover (alpha-tested) and terrain | only when the model, terrain, sun or `shadowsEnabled` change |
| Dust | `R16F`, cleared to 1 | sunlight transmittance through the dust puffs in front of the nearest opaque caster | every frame while the dust is on |

- **Opaque pass:** the normal vertex shaders with the light's view/projection
  and depth-only fragment shaders; slope-scaled polygon offset, no culling.
- **Dust pass:** the dust vertex shader billboards the puffs toward the sun;
  each puff multiplies the layer by `1 - opacity`
  (`GL_ZERO, GL_ONE_MINUS_SRC_COLOR`), so order does not matter. It is depth
  tested against the depth layer without writing depth, so a puff behind the
  rover or a hill (already in shadow) does not count. Puff opacity is boosted
  2.5× for the shadow, since a single puff is very faint.

### Receivers (shared GLSL shadow chunk, `sunVisibility()`)

- 4×4 PCF of hardware-filtered compares (soft penumbra), normal-offset lookup
  against acne, and a fade to fully lit toward the map border so its edge never
  shows.
- **Rover and terrain** use depth × dust: correct for opaque surfaces, because
  every puff counted in the dust layer lies between the sun and the nearest
  opaque surface.
- **Dust** uses the depth layer only: the dust layer cannot tell whether
  another puff is in front of or behind the receiving puff. Puffs in the
  rover's or a hill's shadow lose their sun term, which draws shadow shafts
  into the haze.
- The sun term (diffuse + specular) is multiplied by the visibility; sky
  ambient and the fill light are unshadowed.

## Consequences

- The rover is grounded by its shadow, hills shade each other, the haze casts
  soft moving dappled shade on the rover and ground, and the haze is darker in
  the rover's shadow. The sun can be moved at runtime.
- Cost while the dust is on: one 4000-quad instanced draw into a 4096² R16F
  target per frame (plus a clear). The depth pass (terrain grid + rover) runs
  only on changes, so orbiting the camera costs nothing extra.
- GPU memory: 4096² × (4 + 2) bytes ≈ 96 MB for the two layers.
- Shadows are limited to ±8 radii around the model and fade out beyond; with a
  very low sun the rover's shadow can run out of the map.
- No dust self-shadowing (dust does not shade other dust).
- Blended (`BLEND`) rover materials cast no shadow, since they do not write
  depth.
- `shadowsEnabled: false` removes the passes for slower GPUs.

## Alternatives considered

- **Fake blob shadow under the rover:** cheap and grounds the rover, but it
  ignores the sun direction and the rover's shape, and the dust could not cast
  into it.
- **Cascaded shadow maps:** better resolution near the camera and shadows to
  the horizon, but several passes and cascade selection; the camera only
  orbits close to the model, so one fitted map covers what is seen.
- **Deep / Fourier opacity maps for the dust:** correct dust self-shadowing
  along the light, but several layers or extra passes for an effect that is
  subtle in a thin haze.
- **Dust as opaque casters with alpha test:** reuses the depth pass, but gives
  hard, dotted shadows instead of soft partial shade.
