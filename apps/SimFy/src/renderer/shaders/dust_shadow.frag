// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

// Dust into the sun's dust shadow layer: drawn with GL_ZERO,
// GL_ONE_MINUS_SRC_COLOR onto a layer cleared to 1, so each puff multiplies the
// transmittance by (1 - its opacity) in any order. The haze is very thin per
// puff, so its shadow opacity is boosted to read as dappled light on the ground.
// Needs dust_shape.glsl.

out vec4 fragColor;

const float kShadowOpacity = 2.5; // puff opacity -> sunlight it blocks

void main()
{
    fragColor = vec4(clamp(dustAlpha() * kShadowOpacity, 0.0, 1.0));
}
