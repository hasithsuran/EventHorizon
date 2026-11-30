// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

/**
 * @file Terrain.h
 * @brief GPU-resident terrain: a displaced grid with height and detail textures.
 */

#pragma once
#include <QOpenGLBuffer>
#include <QOpenGLExtraFunctions>
#include <QOpenGLTexture>
#include <QOpenGLVertexArrayObject>
#include <QVector2D>
#include <memory>

class QOpenGLShaderProgram;

namespace EvH::SimFy::Rendering {

struct TerrainData;

/**
 * @class Terrain
 * @brief Draws a TerrainData as ground under the model.
 *
 * The mesh is a flat grid of kGridSize^2 vertices that stores only the grid
 * coordinate n in [-1, 1]^2. The vertex shader places each vertex
 * (TerrainData::remap()) and displaces it by sampling the height map, so
 * geometry is never rebuilt on the CPU. Normals, sand/rock shading, grain,
 * ripples and the edge fog are computed per fragment (Shaders::terrainVertex()
 * / Shaders::terrainFragment()).
 *
 * Texture units: 1 = height map (RG32F, no mipmaps), 2 = detail (R8, mipmapped,
 * repeating). Unit 0 is left to the model's base color textures.
 *
 * @note All methods require a current OpenGL context.
 */
class Terrain : protected QOpenGLExtraFunctions
{
public:
    /// Where the terrain sits in the world.
    struct Placement
    {
        QVector2D center;  ///< world xz under the model's center
        float     groundY; ///< world y of height 0 (the model's lowest point)
        float     radius;  ///< model radius: the terrain's unit of length
    };

    static constexpr int kGridSize = 385; ///< vertices per side (odd: one row through the center)

    Terrain();
    ~Terrain();

    Terrain(const Terrain &)            = delete;
    Terrain &operator=(const Terrain &) = delete;

    /// Creates the grid and uploads the height map and detail texture.
    void upload(const TerrainData &data);

    /**
     * @brief Draws the terrain with the given (already bound) terrain program.
     *
     * Sets the terrain's own uniforms and binds its textures; the caller sets
     * uView, uProjection, uCameraPos and uFogColor.
     */
    void draw(QOpenGLShaderProgram &program, const Placement &placement);

    /**
     * @brief Makes the terrain samplable by another (already bound) program.
     *
     * Sets the uniforms declared by the shared terrain GLSL chunk (height map,
     * placement, remap) plus uDetailTex, and binds the textures to units 1 and
     * 2. Used by DustParticles to follow the ground. Pair with releaseTextures().
     */
    void bindTextures(QOpenGLShaderProgram &program, const Placement &placement);
    void releaseTextures();

private:
    QOpenGLVertexArrayObject        m_vao;
    QOpenGLBuffer                   m_vbo{QOpenGLBuffer::VertexBuffer};
    QOpenGLBuffer                   m_ebo{QOpenGLBuffer::IndexBuffer};
    GLsizei                         m_indexCount = 0;
    std::unique_ptr<QOpenGLTexture> m_heightTex;
    std::unique_ptr<QOpenGLTexture> m_detailTex;
    int                             m_heightSize = 0;
    int                             m_detailSize = 0;
};

} // namespace EvH::SimFy::Rendering
