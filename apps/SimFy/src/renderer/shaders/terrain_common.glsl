// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

// Terrain placement shared by the terrain and dust stages. The grid coordinate
// n is in [-1, 1]^2; remap() concentrates it near the center (see
// TerrainData::remap()), and the height map is stored on the same remapped
// layout.

uniform sampler2D uHeightTex;     // r: height (model radii), g: rock coverage
uniform float     uHeightTexSize; // texels per side
uniform vec2      uCenter;        // world xz of the terrain center
uniform float     uGroundY;       // world y of height 0
uniform float     uRadius;        // model radius: the terrain's unit of length
uniform float     uHalfSize;      // half the terrain width, in model radii
uniform float     uRemapA;        // grid density at the center (see TerrainData)

vec2 remap(vec2 n) { return n * (uRemapA + (1.0 - uRemapA) * n * n); }

// d remap / d n, per axis
vec2 remapSlope(vec2 n) { return vec2(uRemapA) + 3.0 * (1.0 - uRemapA) * n * n; }

// Grid coordinate -> height map uv, so n = -1 / +1 hit the first / last texel centers
vec2 heightUv(vec2 n)
{
    return (n * 0.5 + 0.5) * (uHeightTexSize - 1.0) / uHeightTexSize + 0.5 / uHeightTexSize;
}
