// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

/**
 * @file Model.h
 * @brief GPU-resident 3D model.
 */

#pragma once
#include <QOpenGLBuffer>
#include <QOpenGLExtraFunctions>
#include <QOpenGLTexture>
#include <QOpenGLVertexArrayObject>
#include <QVector3D>
#include <memory>
#include <vector>

#include <renderer/Material.h>
#include <renderer/Mesh.h>

class QOpenGLShaderProgram;

namespace EvH::SimFy::Rendering {

struct ModelData;

/**
 * @class Model
 * @brief Uploads a loaded ModelData to the GPU and draws it.
 *
 * Node transforms are already baked into the vertices, so the model is drawn
 * with a single model matrix. Each material supports a base color factor, an
 * optional base color texture and alpha blending. Opaque meshes are drawn
 * before blended ones.
 *
 * @note All methods except the bounds accessors require a current OpenGL context.
 */
class Model : protected QOpenGLExtraFunctions
{
public:
    Model();
    ~Model();

    Model(const Model &)            = delete;
    Model &operator=(const Model &) = delete;

    /**
     * @brief Creates the vertex buffers and textures for @p data.
     *
     * Fast compared to loadModelData(): images are already decoded and in the
     * upload format, so this is buffer/texture creation and mipmap generation.
     *
     * @param data  A valid model (ModelData::isValid()).
     */
    void upload(const ModelData &data);

    /**
     * @brief Draws all meshes with the given (already bound) shader program.
     *
     * Sets the uniforms @c uBaseColor, @c uHasTexture and binds the base color
     * texture to unit 0 for each mesh.
     */
    void draw(QOpenGLShaderProgram &program);

    /// @brief Minimum corner of the model's axis-aligned bounding box.
    QVector3D boundsMin() const { return m_boundsMin; }
    /// @brief Maximum corner of the model's axis-aligned bounding box.
    QVector3D boundsMax() const { return m_boundsMax; }

private:
    void drawMesh(QOpenGLShaderProgram &program, const Mesh &mesh);

    std::vector<std::unique_ptr<Mesh>>           m_meshes;
    std::vector<Material>                        m_materials;
    std::vector<std::unique_ptr<QOpenGLTexture>> m_textures;
    QVector3D                                    m_boundsMin;
    QVector3D                                    m_boundsMax;
};

} // namespace EvH::SimFy::Rendering
