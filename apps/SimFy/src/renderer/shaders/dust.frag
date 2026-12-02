// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

// Premultiplied alpha. All puffs share one color, so "over" blending gives the
// same result in any order: no sorting needed. Puffs in the shadow of the rover
// or a hill lose their sunlit term, which draws shadow shafts into the haze.
// Needs lighting.glsl, shadow.glsl and dust_shape.glsl.

uniform vec3 uCameraPos;

out vec4 fragColor;

void main()
{
    float alpha = dustAlpha();

    // Fine dust scatters forward: brighter when looking toward the sun
    vec3  toFrag  = normalize(vWorldPos - uCameraPos);
    float forward = pow(max(dot(toFrag, -uSunDir), 0.0), 6.0);
    // Opaque shadows only: the dust layer would also count puffs behind this one
    float sun     = sunVisibility(vWorldPos, -uSunDir, false);
    vec3  albedo  = pow(vec3(0.80, 0.60, 0.44), vec3(2.2)); // sRGB Mars dust
    // Lit from all sides by the sky (multiple scattering) plus the sun
    vec3  color   = encodeOutput(albedo * (kSky * 1.6 + kSunColor * (0.75 + 0.8 * forward) * sun));

    fragColor = vec4(color * alpha, alpha);
}
