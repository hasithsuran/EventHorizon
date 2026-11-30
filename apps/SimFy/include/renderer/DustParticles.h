// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

/**
 * @file DustParticles.h
 * @brief Drifting Mars dust haze: an instanced, GPU-animated particle system.
 */

#pragma once
#include <QOpenGLBuffer>
#include <QOpenGLExtraFunctions>
#include <QOpenGLVertexArrayObject>

class QOpenGLShaderProgram;

namespace EvH::SimFy::Rendering {

/**
 * @class DustParticles
 * @brief Draws kCount soft dust puffs that drift with the wind around the model.
 *
 * Stateless GPU particles: each puff stores only random seeds (position in the
 * wrap box, height, size, speed, phase, sway frequency, opacity). The vertex
 * shader (Shaders::dustVertex()) computes its position from the seeds and the
 * current time, follows the terrain height map, and billboards a quad toward
 * the camera, so nothing is simulated or uploaded per frame. All puffs are
 * drawn with one instanced call.
 *
 * Draw after all opaque and blended geometry with depth test on, depth writes
 * off and premultiplied-alpha blending (GL_ONE, GL_ONE_MINUS_SRC_ALPHA). The
 * caller binds the dust program, sets uView, uProjection, uCameraPos and
 * uTime, and makes the terrain samplable (Terrain::bindTextures()).
 *
 * @note All methods require a current OpenGL context.
 */
class DustParticles : protected QOpenGLExtraFunctions
{
public:
    static constexpr int kCount = 4000;

    DustParticles();
    ~DustParticles();

    DustParticles(const DustParticles &)            = delete;
    DustParticles &operator=(const DustParticles &) = delete;

    /// Creates the quad and the per-particle seeds (deterministic).
    void create();

    /// Issues the instanced draw call.
    void draw();

private:
    QOpenGLVertexArrayObject m_vao;
    QOpenGLBuffer            m_quad{QOpenGLBuffer::VertexBuffer};
    QOpenGLBuffer            m_seeds{QOpenGLBuffer::VertexBuffer};
};

} // namespace EvH::SimFy::Rendering
