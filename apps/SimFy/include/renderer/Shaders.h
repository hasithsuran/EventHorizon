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
 * All fragment shaders share one lighting model so the rover and the terrain
 * are lit identically: Blinn-Phong with a key light and a fill light fixed in
 * world space, hemisphere ambient, lighting in linear space, then a Reinhard
 * tone map and gamma 2.2 encode.
 */
namespace EvH::SimFy::Rendering::Shaders {

/// Model vertex shader: attributes position (0), normal (1), uv (2).
QByteArray modelVertex();
/// Model fragment shader: base color factor and optional sRGB base color texture.
QByteArray modelFragment();
/// Terrain vertex shader: displaces a flat grid by the height map (see Terrain).
QByteArray terrainVertex();
/// Terrain fragment shader: height-map normals, sand/rock shading, detail and edge fog.
QByteArray terrainFragment();
/// Dust vertex shader: animates and billboards one instanced particle (see DustParticles).
QByteArray dustVertex();
/// Dust fragment shader: soft, wispy, lit dust puff with premultiplied alpha.
QByteArray dustFragment();

} // namespace EvH::SimFy::Rendering::Shaders
