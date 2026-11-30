// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

#include <renderer/Shaders.h>

namespace EvH::SimFy::Rendering::Shaders {

namespace {

constexpr const char *kVersion = "#version 330 core\n";

// Shared lighting: Blinn-Phong key + fill light, hemisphere ambient. All inputs
// are linear; encodeOutput() tone maps and converts for display.
constexpr const char *kLighting = R"(
const vec3 kKeyDir    = normalize(vec3(-0.5, -1.0, -0.4)); // direction light travels
const vec3 kKeyColor  = vec3(1.0, 0.96, 0.9) * 1.6;
const vec3 kFillDir   = normalize(vec3(0.7, -0.3, 0.6));
const vec3 kFillColor = vec3(0.45, 0.55, 0.7) * 0.5;
const vec3 kSky       = vec3(0.35, 0.40, 0.50);
const vec3 kGround    = vec3(0.12, 0.10, 0.09);

vec3 shade(vec3 albedo, vec3 N, vec3 V, float specStrength, float shininess)
{
    vec3 color = albedo * mix(kGround, kSky, N.y * 0.5 + 0.5);

    vec3  L    = -kKeyDir;
    float diff = max(dot(N, L), 0.0);
    float spec = pow(max(dot(N, normalize(L + V)), 0.0), shininess) * specStrength;
    color += (albedo * diff + spec) * kKeyColor;

    color += albedo * max(dot(N, -kFillDir), 0.0) * kFillColor;
    return color;
}

vec3 encodeOutput(vec3 color)
{
    color = color / (color + vec3(1.0)); // Reinhard tone map
    return pow(color, vec3(1.0 / 2.2));
}
)";

constexpr const char *kModelVertex = R"(
layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUv;

uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProjection;
uniform mat3 uNormalMatrix;

out vec3 vWorldPos;
out vec3 vNormal;
out vec2 vUv;

void main()
{
    vec4 world  = uModel * vec4(aPosition, 1.0);
    vWorldPos   = world.xyz;
    vNormal     = uNormalMatrix * aNormal;
    vUv         = aUv;
    gl_Position = uProjection * uView * world;
}
)";

// Textures are sRGB; lighting is done in linear space.
constexpr const char *kModelFragment = R"(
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

    fragColor = vec4(encodeOutput(shade(base.rgb, N, V, 0.3, 48.0)), base.a);
}
)";

// Terrain placement shared by both terrain stages. The grid coordinate n is in
// [-1, 1]^2; remap() concentrates it near the center (see TerrainData::remap()),
// and the height map is stored on the same remapped layout.
constexpr const char *kTerrainCommon = R"(
uniform sampler2D uHeightTex;     // r: height (model radii), g: rock coverage
uniform float     uHeightTexSize; // texels per side
uniform vec2      uCenter;        // world xz of the terrain center
uniform float     uGroundY;       // world y of height 0
uniform float     uRadius;        // model radius: the terrain's unit of length
uniform float     uHalfSize;      // half the terrain width, in model radii
uniform float     uRemapA;        // grid density at the center (see TerrainData)

vec2 remap(vec2 n) { return n * (uRemapA + (1.0 - uRemapA) * n * n); }

// d remap / d n, per axis
vec2 remapSlope(vec2 n) { return vec2(uRemapA) + 3.0 * (1.0 - uRemapA) * n * n; }

// Grid coordinate -> height map uv, so n = -1 / +1 hit the first / last texel centers
vec2 heightUv(vec2 n)
{
    return (n * 0.5 + 0.5) * (uHeightTexSize - 1.0) / uHeightTexSize + 0.5 / uHeightTexSize;
}
)";

constexpr const char *kTerrainVertex = R"(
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
)";

constexpr const char *kTerrainFragment = R"(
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

    vec3 V     = normalize(uCameraPos - vWorldPos);
    vec3 color = encodeOutput(shade(albedo, N, V, mix(0.04, 0.12, rockiness),
                                    mix(12.0, 24.0, rockiness)));

    // Fade the square edge into the background
    float edge = length(vWorldPos.xz - uCenter) / (uHalfSize * uRadius);
    fragColor  = vec4(mix(color, uFogColor, smoothstep(0.55, 0.95, edge)), 1.0);
}
)";

QByteArray join(std::initializer_list<const char *> parts)
{
    QByteArray source;
    for (const char *part : parts) source += part;
    return source;
}

} // namespace

QByteArray modelVertex()
{
    return join({kVersion, kModelVertex});
}

QByteArray modelFragment()
{
    return join({kVersion, kLighting, kModelFragment});
}

QByteArray terrainVertex()
{
    return join({kVersion, kTerrainCommon, kTerrainVertex});
}

QByteArray terrainFragment()
{
    return join({kVersion, kTerrainCommon, kLighting, kTerrainFragment});
}

} // namespace EvH::SimFy::Rendering::Shaders
