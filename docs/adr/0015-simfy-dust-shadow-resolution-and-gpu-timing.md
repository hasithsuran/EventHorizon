# ADR 0015: Lower-resolution dust shadow layer and per-pass GPU timing in SimFy

- **Status:** Accepted (amends the shadow map layout of [ADR 0008](0008-simfy-sun-shadow-mapping.md))
- **Date:** 2026-12-07

## Context

SimFy feels sluggish in the dev container, which runs inside a VMware VM
whose GPU is VMware's virtual SVGA3D adapter. Nothing measured where the
render time went.

Reading the renderer pointed at the dust pass of the sun's shadow map
([ADR 0008](0008-simfy-sun-shadow-mapping.md)). While the dust is on, every
frame clears the 4096² R16F dust layer (32 MB) and draws the 4000 dust puffs
into it, seen from the sun. The map covers 16 model radii, so 256 texels per
radius, and an average puff (1.6 radii wide) covers about 410 × 410 texels.
About 44% of the puffs fall inside the map, which adds up to roughly 300
million blended half-float fragments per frame. Receivers read that layer
with a single bilinear sample, and the haze it describes is soft, so most of
that resolution is never seen.

## Decision

- **The dust layer gets its own framebuffer at 1024²** (`ShadowMap::DUST_SIZE`)
  instead of sharing the 4096² framebuffer with the depth layer. The dust pass
  now fills 16× fewer texels and clears 2 MB instead of 32 MB.
- **The dust pass depth-tests against a 1024² copy of the depth layer.** The
  copy is a depth renderbuffer in the dust framebuffer, filled by a nearest
  `glBlitFramebuffer` at the end of each opaque pass (`endOpaquePass()`).
  Opaque passes run only when the sun or the casters change, so the copy costs
  nothing per frame.
- The depth layer stays at 4096² (`ShadowMap::kSize`): the rover's and the
  hills' shadow edges need that resolution.
- **Optional GPU timing** (`GpuProfiler`), compiled in only with the CMake
  option `SIMFY_GPU_PROFILER=ON` (off by default): each pass (shadow depth,
  dust shadow, terrain, rover, dust) is wrapped in a `GL_TIME_ELAPSED` query,
  and the averages are logged at info level once per second. Queries are read
  four frames later, so measuring does not stall the GPU. In default builds
  `GpuProfiler` is an empty inline stand-in, so release binaries carry no
  profiling code.

## Consequences

- Measured on the VMware VM (dev container, Release, SimFy standalone over
  X11, dust on, 12 s each): **16–18 fps before, 25–33 fps after** (mostly
  31–33). The profiler put the dust shadow pass at ~0.50 ms before and
  ~0.04 ms after.
- VMware's SVGA3D driver reports timer query results far too small (about
  1 ms of GPU time per frame at 17 fps), so on that VM the profiler is useful
  only for comparing passes with each other; fps is the reliable measure.
- GPU memory for the shadow layers drops from ~96 MB (4096² × (4 + 2) bytes)
  to ~70 MB (64 MB depth + 2 MB dust + 4 MB dust depth copy).
- Dust shadows on the ground are slightly softer (4 depth-layer texels per
  dust texel). Near the rover's and the hills' silhouettes, the
  nearest-sample depth copy can let a puff's shadow reach one dust texel
  (~0.016 radii) too far or stop one texel short.
- Render passes can now be measured, so later optimizations can be checked
  against numbers instead of estimates.

## Alternatives considered

- **Redraw the opaque casters into the dust framebuffer instead of copying the
  depth:** gives an exact 1024² depth, but draws the terrain grid and the
  rover twice on every sun change. The copy is one blit.
- **Depth-test in the dust shader by sampling the 4096² depth texture:**
  needs no second depth buffer, but adds a texture lookup to every dust
  fragment and loses the early depth rejection.
- **512² dust layer:** another 4× cheaper, but the wisps inside a puff start
  to blur. Easy to try later by changing `DUST_SIZE`.
