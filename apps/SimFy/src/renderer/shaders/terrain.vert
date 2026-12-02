// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

// Terrain vertex shader: displaces a flat grid by the height map (see Terrain).
// Needs terrain_common.glsl.

layout(location = 0) in vec2 aGrid;

uniform mat4 uView;
uniform mat4 uProjection;

out vec2 vGrid;
out vec3 vWorldPos;

void main()
{
    float h    = textureLod(uHeightTex, heightUv(aGrid), 0.0).r;
    vec2  xz   = uCenter + remap(aGrid) * uHalfSize * uRadius;
    vWorldPos  = vec3(xz.x, uGroundY + h * uRadius, xz.y);
    vGrid      = aGrid;
    gl_Position = uProjection * uView * vec4(vWorldPos, 1.0);
}
