# ADR 0007: Mars dust haze as stateless GPU particles

- **Status:** Accepted
- **Date:** 2026-11-30

## Context

The Mars scene ([ADR 0006](0006-simfy-procedural-terrain.md)) is static. Mars
air carries fine dust, so the scene should show a haze drifting with the wind.
The renderer is hand-written OpenGL 3.3 core
([ADR 0003](0003-simfy-opengl-renderer-in-qt-quick.md)), and until now it only
rendered when something changed (camera drag, load finished).

## Decision

Render the haze as a particle system of soft, faint, camera-facing dust puffs
whose motion is computed entirely in the vertex shader.

### Particles (`DustParticles`)

- **Stateless:** 4000 puffs, each storing only 8 random seeds (wrap-box
  position, height, size, speed, phase, sway frequency, opacity), uploaded
  once with a deterministic generator. Nothing is simulated, stored or
  uploaded per frame; the CPU only sets the time uniform.
- **One instanced draw:** a 4-vertex quad (triangle strip) plus the seeds as
  per-instance attributes (`glVertexAttribDivisor`), drawn with
  `glDrawArraysInstanced`.

### Vertex shader (`Shaders::dustVertex()`)

1. **Motion:** position = seed + wind drift (`speed * time`) + sideways sway
   and a smaller along-wind wobble (sines with per-puff frequency and phase).
   The wind blows along the sand ripples. Units are model radii.
2. **Wrap:** `fract()` keeps every puff inside a 24 x 24 radii box centered on
   the model, so the haze never runs out.
3. **Follow the ground:** the shader samples the terrain height map at the
   puff's position (the grid remap is inverted with four Newton steps) and
   places the puff above it, mostly low, bobbing slowly.
4. **Billboard:** the quad is spanned by the camera's right and up axes, taken
   from the view matrix rows.
5. **Opacity:** per-puff opacity, thinner with height, faded near the box walls
   (hides the wrap) and close to the camera (avoids screen-filling puffs and
   overdraw).

### Fragment shader (`Shaders::dustFragment()`)

- Round soft falloff, broken into wisps by a slowly turning window into the
  terrain's grain texture.
- Dust color lit by the shared lights: strong sky term (light scattered from
  all directions) plus the sun, brighter when looking toward the sun (forward
  scattering of fine dust).
- **Premultiplied alpha, no sorting:** blended with
  `GL_ONE, GL_ONE_MINUS_SRC_ALPHA` after all other geometry, depth test on and
  depth writes off. All puffs share one color, so "over" blending gives the
  same result in any order.

### Animation (`SceneView`)

- `SceneView` holds a clock (`sceneTime()`), copied to the renderer in
  `synchronize()`.
- While `dustEnabled` is true and the scene is Ready, the item calls `update()`
  after every presented frame (`QQuickWindow::frameSwapped`), so SimFy renders
  continuously at the display rate. With it off, rendering is on demand again.

## Consequences

- A moving dust haze that thickens toward the horizon and hugs the ground,
  with no CPU simulation and no new dependencies.
- SimFy now renders continuously while the dust is on: ~110–160 fps in the dev
  container VM, with constant GPU/CPU use instead of idling. `dustEnabled`
  turns it off.
- No soft particles: puffs are cut sharply where they intersect the rover or
  hills (softening needs the scene depth as a texture, which the MSAA FBO does
  not provide without a resolve).
- Against the dark background the haze above the horizon reads as a dust
  wall; a sky would make it blend in.
- `uTime` is a float of seconds since start: motion stays smooth for days,
  then precision slowly degrades.

## Alternatives considered

- **CPU-simulated particles (update and upload positions every frame):** easy
  to add forces and collisions, but costs CPU and bandwidth every frame for
  motion that is just a function of time.
- **Transform feedback / compute shader state:** GPU-side persistent particles
  allow true simulation (collisions, spawning), but compute needs OpenGL 4.3
  and both are more machinery than drifting haze needs.
- **Volumetric fog by ray marching:** physically nicer, continuous haze, but a
  full-screen pass per frame and a different technique than the particle
  system asked for.
- **Distance fog only:** cheap, but static; it does not move with the wind.
