// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

/**
 * @file Shaders.h
 * @brief GLSL 330 sources for the SimFy scene.
 */

#pragma once
#include <QByteArray>

/**
 * @brief GLSL sources, assembled from shared chunks.
 *
 * The GLSL lives in src/renderer/shaders (one file per stage or shared chunk,
 * without a #version line) and is embedded as Qt resources under
 * :/simfy/shaders. Each function prepends "#version 330 core" and concatenates
 * the chunks the stage needs, e.g. lighting.glsl + shadow.glsl + model.frag.
 *
 * All fragment shaders share one lighting model so the rover and the terrain
 * are lit identically: Blinn-Phong with a directional sun (uniform uSunDir,
 * shadowed through the sun's shadow map, see ShadowMap) and a fill light fixed
 * in world space, hemisphere ambient, lighting in linear space, then a
 * Reinhard tone map and gamma 2.2 encode.
 *
 * The *ShadowFragment() shaders render the shadow casters from the sun; they
 * pair with the same vertex shader as the normal pass (drawn with the light's
 * view/projection).
 */
namespace EvH::SimFy::Rendering::Shaders {

/// Model vertex shader: attributes position (0), normal (1), uv (2).
QByteArray modelVertex();
/// Model fragment shader: base color factor and optional sRGB base color texture.
QByteArray modelFragment();
/// Model shadow caster: depth only, alpha-tested against the base color alpha.
QByteArray modelShadowFragment();
/// Terrain vertex shader: displaces a flat grid by the height map (see Terrain).
QByteArray terrainVertex();
/// Terrain fragment shader: height-map normals, sand/rock shading, detail and edge fog.
QByteArray terrainFragment();
/// Terrain shadow caster: depth only.
QByteArray terrainShadowFragment();
/// Dust vertex shader: animates and billboards one instanced particle (see DustParticles).
QByteArray dustVertex();
/// Dust fragment shader: soft, wispy, lit dust puff with premultiplied alpha.
QByteArray dustFragment();
/// Dust shadow caster: writes puff opacity for the multiplicative dust shadow layer.
QByteArray dustShadowFragment();

} // namespace EvH::SimFy::Rendering::Shaders
