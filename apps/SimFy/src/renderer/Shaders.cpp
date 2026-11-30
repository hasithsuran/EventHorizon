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

// Stateless particles: each puff's position is a function of time and its
// random seeds, so nothing is simulated or stored between frames. Puffs drift
// with the wind (the same direction as the sand ripples), sway and bob, wrap
// around inside a box centered on the model, and float above the terrain.
constexpr const char *kDustVertex = R"(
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
)";

// Premultiplied alpha. All puffs share one color, so "over" blending gives the
// same result in any order: no sorting needed.
constexpr const char *kDustFragment = R"(
in vec2  vCorner;
in vec2  vNoiseUv;
in float vAlpha;
in vec3  vWorldPos;

uniform sampler2D uDetailTex;
uniform vec3      uCameraPos;

out vec4 fragColor;

void main()
{
    float r2 = dot(vCorner, vCorner);
    if (r2 >= 1.0) discard;

    float falloff = (1.0 - r2) * (1.0 - r2);
    float wisp    = smoothstep(0.25, 0.75, texture(uDetailTex, vNoiseUv).r);
    float alpha   = vAlpha * falloff * wisp;

    // Fine dust scatters forward: brighter when looking toward the sun
    vec3  toFrag  = normalize(vWorldPos - uCameraPos);
    float forward = pow(max(dot(toFrag, -kKeyDir), 0.0), 6.0);
    vec3  albedo  = pow(vec3(0.80, 0.60, 0.44), vec3(2.2)); // sRGB Mars dust
    // Lit from all sides by the sky (multiple scattering) plus the sun
    vec3  color   = encodeOutput(albedo * (kSky * 1.6 + kKeyColor * (0.75 + 0.8 * forward)));

    fragColor = vec4(color * alpha, alpha);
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

QByteArray dustVertex()
{
    return join({kVersion, kTerrainCommon, kDustVertex});
}

QByteArray dustFragment()
{
    return join({kVersion, kLighting, kDustFragment});
}

} // namespace EvH::SimFy::Rendering::Shaders
