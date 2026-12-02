// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

// Model fragment shader. Textures are sRGB; lighting is done in linear space.

in vec3 vWorldPos;
in vec3 vNormal;
in vec2 vUv;

uniform sampler2D uBaseColorTex;
uniform bool      uHasTexture;
uniform vec4      uBaseColor;
uniform vec3      uCameraPos;

out vec4 fragColor;

void main()
{
    vec4 base = uBaseColor;
    if (uHasTexture) {
        vec4 tex = texture(uBaseColorTex, vUv);
        base *= vec4(pow(tex.rgb, vec3(2.2)), tex.a);
    }

    vec3 N = normalize(vNormal);
    if (!gl_FrontFacing) N = -N;
    vec3 V = normalize(uCameraPos - vWorldPos);

    float sun = sunVisibility(vWorldPos, N, true);
    fragColor = vec4(encodeOutput(shade(base.rgb, N, V, 0.3, 48.0, sun)), base.a);
}
