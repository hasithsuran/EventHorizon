// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

#include <renderer/Model.h>
#include <renderer/ModelData.h>

#include <QOpenGLShaderProgram>
#include <cstddef>

namespace EvH::SimFy::Rendering {

using Vertex = ModelData::Vertex;

Model::Model() = default;

// Members release their GL objects; the owner must make the context current.
Model::~Model() = default;

void Model::upload(const ModelData &data)
{
    initializeOpenGLFunctions();
    m_meshes.clear();
    m_materials.clear();
    m_textures.clear();
    m_boundsMin = data.boundsMin;
    m_boundsMax = data.boundsMax;

    for (const QImage &image : data.images) {
        if (image.isNull()) {
            m_textures.push_back(nullptr);
            continue;
        }
        auto texture = std::make_unique<QOpenGLTexture>(QOpenGLTexture::Target2D);
        texture->setData(image); // RGBA8888 already; rows uploaded top-down (no mirroring)
        texture->setMinificationFilter(QOpenGLTexture::LinearMipMapLinear);
        texture->setMagnificationFilter(QOpenGLTexture::Linear);
        texture->setWrapMode(QOpenGLTexture::Repeat);
        m_textures.push_back(std::move(texture));
    }

    for (const ModelData::MaterialData &src : data.materials) {
        Material mat;
        mat.baseColor = src.baseColor;
        mat.blend     = src.blend;
        if (src.image >= 0) mat.texture = m_textures[size_t(src.image)].get();
        m_materials.push_back(mat);
    }

    for (const ModelData::MeshData &src : data.meshes) {
        auto mesh        = std::make_unique<Mesh>();
        mesh->indexCount = static_cast<GLsizei>(src.indices.size());
        mesh->material   = src.material;
        mesh->vao        = std::make_unique<QOpenGLVertexArrayObject>();
        mesh->vao->create();
        mesh->vao->bind();

        mesh->vbo.create();
        mesh->vbo.bind();
        mesh->vbo.allocate(src.vertices.data(),
                           static_cast<int>(src.vertices.size() * sizeof(Vertex)));

        mesh->ebo.create();
        mesh->ebo.bind();
        mesh->ebo.allocate(src.indices.data(),
                           static_cast<int>(src.indices.size() * sizeof(std::uint32_t)));

        constexpr auto stride = static_cast<GLsizei>(sizeof(Vertex));
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride,
                              reinterpret_cast<void *>(offsetof(Vertex, position)));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride,
                              reinterpret_cast<void *>(offsetof(Vertex, normal)));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride,
                              reinterpret_cast<void *>(offsetof(Vertex, uv)));

        mesh->vao->release();
        m_meshes.push_back(std::move(mesh));
    }
}

void Model::draw(QOpenGLShaderProgram &program)
{
    // Opaque first, then alpha-blended surfaces without depth writes
    for (const auto &mesh : m_meshes)
        if (!m_materials[mesh->material].blend) drawMesh(program, *mesh);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    for (const auto &mesh : m_meshes)
        if (m_materials[mesh->material].blend) drawMesh(program, *mesh);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

void Model::drawMesh(QOpenGLShaderProgram &program, const Mesh &mesh)
{
    const Material &mat = m_materials[mesh.material];
    program.setUniformValue("uBaseColor", mat.baseColor);
    program.setUniformValue("uHasTexture", mat.texture != nullptr);
    if (mat.texture) mat.texture->bind(0);

    mesh.vao->bind();
    glDrawElements(GL_TRIANGLES, mesh.indexCount, GL_UNSIGNED_INT, nullptr);
    mesh.vao->release();
}

} // namespace EvH::SimFy::Rendering
