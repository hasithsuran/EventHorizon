// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

// Stateless particles: each puff's position is a function of time and its
// random seeds, so nothing is simulated or stored between frames. Puffs drift
// with the wind (the same direction as the sand ripples), sway and bob, wrap
// around inside a box centered on the model, and float above the terrain.
// Needs terrain_common.glsl.

layout(location = 0) in vec2 aCorner; // quad corner in [-1, 1]^2
layout(location = 1) in vec4 aSeed;   // box x, box z, height, size; all in [0, 1)
layout(location = 2) in vec4 aMotion; // speed, phase, sway frequency, opacity; all in [0, 1)

uniform mat4  uView;
uniform mat4  uProjection;
uniform vec3  uCameraPos;
uniform float uTime; // seconds

out vec2  vCorner;
out vec2  vNoiseUv;
out float vAlpha;
out vec3  vWorldPos;

const float kBoxHalf   = 12.0;              // wrap box half width, model radii
const vec2  kWindDir   = vec2(0.8, 0.6);    // matches the sand ripples
const float kWindSpeed = 0.45;              // model radii per second
const float kTau       = 6.2831853;

// Terrain height (model radii) under world xz: invert the grid remap with Newton steps
float terrainHeight(vec2 xz)
{
    vec2 x = clamp((xz - uCenter) / (uHalfSize * uRadius), -1.0, 1.0);
    vec2 n = x;
    for (int i = 0; i < 4; ++i)
        n -= (remap(n) - x) / remapSlope(n);
    return textureLod(uHeightTex, heightUv(n), 0.0).r;
}

void main()
{
    vec2  wind  = normalize(kWindDir);
    vec2  side  = vec2(-wind.y, wind.x);
    float freq  = mix(0.08, 0.3, aMotion.z) * kTau;
    float phase = aMotion.y * kTau;

    // Drift + sway (model radii), wrapped into the box
    vec2 travel = wind * mix(0.6, 1.4, aMotion.x) * kWindSpeed * uTime
                  + side * sin(uTime * freq + phase) * 0.6
                  + wind * cos(uTime * freq * 0.7 + phase * 2.0) * 0.3;
    vec2 boxPos = fract(aSeed.xy + travel / (2.0 * kBoxHalf)); // [0, 1)^2
    vec2 xz     = uCenter + (boxPos * 2.0 - 1.0) * kBoxHalf * uRadius;

    // Height above the local ground: hugging it, bobbing slowly
    float size   = mix(0.8, 2.4, aSeed.w);
    float lift   = 1.2 * pow(aSeed.z, 2.0);
    float above  = 0.4 * size + lift + 0.15 * sin(uTime * freq * 1.3 + phase * 3.0);
    vec3  center = vec3(xz.x, uGroundY + (terrainHeight(xz) + above) * uRadius, xz.y);

    // Camera-facing quad: the view matrix rows are the camera axes in world space
    vec3 right = vec3(uView[0][0], uView[1][0], uView[2][0]);
    vec3 up    = vec3(uView[0][1], uView[1][1], uView[2][1]);
    vWorldPos  = center + (right * aCorner.x + up * aCorner.y) * 0.5 * size * uRadius;

    // Fade out near the box walls (hides the wrap) and close to the camera
    vec2  fromCenter = abs(boxPos * 2.0 - 1.0);
    float edgeFade   = 1.0 - smoothstep(0.75, 1.0, max(fromCenter.x, fromCenter.y));
    float nearFade   = smoothstep(0.8, 2.5, length(center - uCameraPos) / uRadius);
    float thinning   = 1.0 - 0.6 * (lift / 1.2); // denser near the ground
    vAlpha           = mix(0.04, 0.10, aMotion.w) * thinning * edgeFade * nearFade;

    // Wisp pattern: a slowly turning window into the grain texture
    float angle = uTime * mix(-0.08, 0.08, aMotion.x) + phase;
    mat2  rot   = mat2(cos(angle), sin(angle), -sin(angle), cos(angle));
    vNoiseUv    = rot * aCorner * 0.3 + aSeed.xy * 7.0;
    vCorner     = aCorner;
    gl_Position = uProjection * uView * vec4(vWorldPos, 1.0);
}
