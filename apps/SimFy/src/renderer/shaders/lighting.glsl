// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

// Shared lighting: Blinn-Phong directional sun + fill light, hemisphere ambient.
// All inputs are linear; encodeOutput() tone maps and converts for display.
// sunVisibility (0..1, from shadow.glsl) scales only the sun term.

uniform vec3 uSunDir; // unit direction the sunlight travels (world space)

const vec3 kSunColor  = vec3(1.0, 0.96, 0.9) * 1.6;
const vec3 kFillDir   = normalize(vec3(0.7, -0.3, 0.6));
const vec3 kFillColor = vec3(0.45, 0.55, 0.7) * 0.5;
const vec3 kSky       = vec3(0.35, 0.40, 0.50);
const vec3 kGround    = vec3(0.12, 0.10, 0.09);

vec3 shade(vec3 albedo, vec3 N, vec3 V, float specStrength, float shininess, float sunVisibility)
{
    vec3 color = albedo * mix(kGround, kSky, N.y * 0.5 + 0.5);

    vec3  L    = -uSunDir;
    float diff = max(dot(N, L), 0.0);
    float spec = pow(max(dot(N, normalize(L + V)), 0.0), shininess) * specStrength;
    color += (albedo * diff + spec) * kSunColor * sunVisibility;

    color += albedo * max(dot(N, -kFillDir), 0.0) * kFillColor;
    return color;
}

vec3 encodeOutput(vec3 color)
{
    color = color / (color + vec3(1.0)); // Reinhard tone map
    return pow(color, vec3(1.0 / 2.2));
}
