// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

// Terrain fragment shader: height-map normals, sand/rock shading, detail and
// edge fog. Needs terrain_common.glsl, lighting.glsl and shadow.glsl.

in vec2 vGrid;
in vec3 vWorldPos;

uniform sampler2D uDetailTex;     // tileable grain noise, tiled in world space
uniform float     uDetailTexSize;
uniform vec3      uCameraPos;
uniform vec3      uFogColor;      // display-space color the terrain edge fades into

out vec4 fragColor;

const float kDetailTiling = 1.6;  // detail tiles per model radius
const vec2  kRippleDir    = vec2(0.8, 0.6);
const float kRippleFreq   = 18.0; // ripples per model radius (x 1/2pi)

void main()
{
    // Normal from height map central differences, converted to world slope
    vec2  uv   = heightUv(vGrid);
    float t    = 1.0 / uHeightTexSize;
    float dn   = 2.0 / (uHeightTexSize - 1.0);
    vec2  hm   = texture(uHeightTex, uv).rg;
    float hx   = texture(uHeightTex, uv + vec2(t, 0.0)).r - texture(uHeightTex, uv - vec2(t, 0.0)).r;
    float hz   = texture(uHeightTex, uv + vec2(0.0, t)).r - texture(uHeightTex, uv - vec2(0.0, t)).r;
    vec2  grad = vec2(hx, hz) / (2.0 * dn) / (remapSlope(vGrid) * uHalfSize);
    float rock = hm.g;

    // Fine detail fades out with distance (it would only alias there)
    vec2  p          = vWorldPos.xz / uRadius;
    float camDist    = length(uCameraPos - vWorldPos) / uRadius;
    float detailFade = 1.0 - smoothstep(3.0, 12.0, camDist);

    // Grain: bump from the detail texture
    vec2  duv  = p * kDetailTiling;
    float dt   = 1.0 / uDetailTexSize;
    float d    = texture(uDetailTex, duv).r;
    vec2  dGrad = vec2(texture(uDetailTex, duv + vec2(dt, 0.0)).r - texture(uDetailTex, duv - vec2(dt, 0.0)).r,
                       texture(uDetailTex, duv + vec2(0.0, dt)).r - texture(uDetailTex, duv - vec2(0.0, dt)).r)
                  / (2.0 * dt / kDetailTiling);
    grad += dGrad * mix(0.010, 0.030, rock) * detailFade;

    // Wind ripples on sand only
    vec2  dir    = normalize(kRippleDir);
    float phase  = dot(p, dir) * kRippleFreq + d * 6.0;
    grad += dir * cos(phase) * kRippleFreq * 0.0015 * (1.0 - rock) * detailFade;

    vec3 N = normalize(vec3(-grad.x, 1.0, -grad.y));

    // Albedo (sRGB): Martian sand and darker basaltic rock; steep slopes look rocky
    float large     = texture(uDetailTex, p * 0.09).r;
    vec3  sand      = mix(vec3(0.52, 0.29, 0.16), vec3(0.74, 0.46, 0.28),
                          clamp(0.55 * d + 0.6 * large - 0.15, 0.0, 1.0));
    vec3  rockColor = mix(vec3(0.24, 0.18, 0.15), vec3(0.44, 0.34, 0.27), d);
    float rockiness = clamp(rock + 0.5 * smoothstep(0.35, 0.8, 1.0 - N.y), 0.0, 1.0);
    vec3  albedo    = pow(mix(sand, rockColor, rockiness), vec3(2.2));

    vec3  V     = normalize(uCameraPos - vWorldPos);
    float sun   = sunVisibility(vWorldPos, N, true);
    vec3  color = encodeOutput(shade(albedo, N, V, mix(0.04, 0.12, rockiness),
                                     mix(12.0, 24.0, rockiness), sun));

    // Fade the square edge into the background
    float edge = length(vWorldPos.xz - uCenter) / (uHalfSize * uRadius);
    fragColor  = vec4(mix(color, uFogColor, smoothstep(0.55, 0.95, edge)), 1.0);
}
