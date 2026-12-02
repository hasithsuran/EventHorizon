// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

// Shadow lookup for receivers (needs lighting.glsl for uSunDir). The sun's
// shadow map is an orthographic depth map of the rover and terrain (unit 3,
// hardware depth compare) plus a dust layer (unit 4): the sunlight
// transmittance through the dust puffs in front of the nearest opaque surface
// (see ShadowMap).

uniform bool            uShadowsEnabled;
uniform sampler2DShadow uShadowMap;
uniform sampler2D       uDustShadowMap;
uniform mat4            uLightViewProj;
uniform float           uShadowTexel;   // world size of one shadow map texel

// Fraction of sunlight reaching worldPos (1 = fully lit). N is the surface
// normal, used to offset the lookup against shadow acne. withDust adds the dust
// layer, which is exact only for opaque receivers (dust behind them along the
// light is in their shadow and was depth-rejected when the layer was drawn).
float sunVisibility(vec3 worldPos, vec3 N, bool withDust)
{
    if (!uShadowsEnabled) return 1.0;

    // Normal offset, larger on surfaces at grazing angles to the sun
    float cosL = clamp(dot(N, -uSunDir), 0.0, 1.0);
    vec3  p    = worldPos + N * uShadowTexel * (1.0 + 2.0 * (1.0 - cosL));

    vec4 clip = uLightViewProj * vec4(p, 1.0);
    vec3 s    = clip.xyz * 0.5 + 0.5;
    // Fade out toward the map border, so its edge never shows as a line
    float inside = smoothstep(1.0, 0.85, max(abs(clip.x), abs(clip.y)));
    if (inside <= 0.0 || s.z >= 1.0) return 1.0;

    // 4x4 PCF; each tap is itself a bilinear 2x2 compare: soft penumbra
    vec2  texel = 1.0 / vec2(textureSize(uShadowMap, 0));
    float lit   = 0.0;
    for (int y = 0; y < 4; ++y)
        for (int x = 0; x < 4; ++x)
            lit += texture(uShadowMap, vec3(s.xy + (vec2(x, y) - 1.5) * texel, s.z));
    lit /= 16.0;

    if (withDust) lit *= texture(uDustShadowMap, s.xy).r;
    return mix(1.0, lit, inside);
}
