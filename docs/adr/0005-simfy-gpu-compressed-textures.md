# ADR 0005: GPU-compressed (BC7) textures for SimFy

- **Status:** Proposed — deferred (not a priority; revisit when the 3D world
  gains more and larger textures)
- **Date:** 2026-11-30

## Context

SimFy's base color textures are PNG images embedded in the model, decoded and
uploaded as uncompressed RGBA8 at every launch ([ADR 0004](0004-simfy-background-model-loading.md)). Measured in the dev
container (4-core VM, Mesa SVGA3D virtual GPU) for the rover's 6 unique
textures:

| | Decode (parallel) | GPU upload | Total | GPU memory | Disk |
|---|---|---|---|---|---|
| PNG (current) | 41 ms | 13.5 ms (incl. mipmap generation) | ~55 ms | 33.6 MB | 5.6 MB |
| JPEG q90 | 14 ms | 13.5 ms | ~28 ms | 33.6 MB | 1.1 MB |
| BC7 + pre-built mipmaps | none | 1.5 ms | ~2 ms | 8.4 MB | 8.4 MB |

For the rover alone, BC7 would take ~50 ms (~15%) off the ~330 ms until the
model is on screen. The gain grows with content: an environment (terrain,
rocks, skybox) and particle systems are planned, and a 4K PNG costs roughly
16x the decode time and memory of a 1024² one, while BC7 stays 4x smaller than
RGBA8, needs no decode, and is cheaper to sample every frame.

Tooling in the dev container (Debian 12): no BC7 encoder is packaged.
`libnvtt-bin` is 2.0.8, which predates BC7 (it does BC1–BC5); KTX-Software is
not packaged. The SVGA3D driver supports BPTC (BC7) and S3TC.

## Decision (proposed)

When this is picked up:

- **Encoder:** vendor the single-file `bc7enc.c/.h` from bc7enc_rdo (check its
  license first) and add a small converter tool to the repo. It generates mip
  levels with QImage, encodes each level to BC7 and writes one `.ktx` per
  texture. No Containerfile change.
- **Build stage, not configure stage:** build the tool, then run it with
  `add_custom_command`, with the model file and the tool as dependencies, so the
  slow BC7 encode re-runs only when either changes. Copy the output next to the
  `SimFy` executable along with `assets/`. Configure-time `execute_process`
  would re-run on every reconfigure, is not dependency-tracked, and needs the
  tool before the project is configured.
- **Runtime:** `loadModelData()` prefers `<texture>.ktx` next to the model and
  falls back to decoding the embedded image, so unconverted models keep
  working. Upload with `glCompressedTexImage2D` (BPTC is core in OpenGL 4.2 and
  available as `GL_ARB_texture_compression_bptc` before that), skip
  `glGenerateMipmap`, and keep the compressed bytes (8.4 MB instead of ~22 MB
  decoded) in `ModelData`.

## Consequences

- ~50 ms faster load for the rover, more as textures are added; 4x less
  texture GPU memory; lower texture bandwidth per frame.
- Slightly larger files on disk (8.4 MB vs 5.6 MB for the rover) unless KTX2
  zstd supercompression is added (a few ms to unpack at load time).
- BC7 encoding is slow (seconds per 1024² texture), paid at build time only
  when assets change.
- New code to maintain: the converter tool, a minimal KTX reader and the
  compressed upload path.

## Alternatives considered

- **BC1/BC3 via `nvcompress` (`libnvtt-bin`):** available in the container
  today, same load-time gain, but lower quality on smooth gradients.
- **KTX-Software built in the Containerfile:** heavier dependency; its tools
  mainly produce Basis Universal (UASTC), which must be transcoded to BC7 at
  load time (a few ms per texture plus a runtime library).
- **AMD Compressonator or Intel ISPC texture compressor:** good BC7 quality but
  large dependencies (ISPC needs its own compiler).
- **JPEG instead of PNG:** saves only ~20–25 ms, keeps the full GPU memory cost,
  and cannot be used for `tex_03`, whose alpha channel is used.
- **Commit pre-converted textures instead of converting at build time:**
  fastest builds, but binary files must be kept in sync with the model by hand.
