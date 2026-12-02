// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

// Puff shape shared by the dust color and dust shadow passes

in vec2  vCorner;
in vec2  vNoiseUv;
in float vAlpha;
in vec3  vWorldPos;

uniform sampler2D uDetailTex;

// Opacity of this fragment of the puff; discards outside the disc
float dustAlpha()
{
    float r2 = dot(vCorner, vCorner);
    if (r2 >= 1.0) discard;

    float falloff = (1.0 - r2) * (1.0 - r2);
    float wisp    = smoothstep(0.25, 0.75, texture(uDetailTex, vNoiseUv).r);
    return vAlpha * falloff * wisp;
}
