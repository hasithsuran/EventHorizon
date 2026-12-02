// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

// Rover into the sun's depth map: alpha-tested so cut-out textures cast
// matching shadows. Blended materials do not write depth (Model::draw()), so
// they cast none.

in vec2 vUv;

uniform sampler2D uBaseColorTex;
uniform bool      uHasTexture;
uniform vec4      uBaseColor;

void main()
{
    float alpha = uBaseColor.a;
    if (uHasTexture) alpha *= texture(uBaseColorTex, vUv).a;
    if (alpha < 0.5) discard;
}
