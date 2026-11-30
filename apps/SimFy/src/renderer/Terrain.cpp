// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

#include <renderer/Terrain.h>
#include <renderer/TerrainData.h>

#include <QOpenGLShaderProgram>
#include <cstdint>
#include <vector>

namespace EvH::SimFy::Rendering {

Terrain::Terrain() = default;

// Members release their GL objects; the owner must make the context current.
Terrain::~Terrain() = default;

void Terrain::upload(const TerrainData &data)
{
    initializeOpenGLFunctions();

    // Grid of n in [-1, 1]^2; positions are computed in the vertex shader
    std::vector<float> vertices;
    vertices.reserve(size_t(kGridSize) * kGridSize * 2);
    for (int j = 0; j < kGridSize; ++j) {
        for (int i = 0; i < kGridSize; ++i) {
            vertices.push_back(-1.0F + 2.0F * float(i) / float(kGridSize - 1));
            vertices.push_back(-1.0F + 2.0F * float(j) / float(kGridSize - 1));
        }
    }

    std::vector<std::uint32_t> indices;
    indices.reserve(size_t(kGridSize - 1) * (kGridSize - 1) * 6);
    for (int j = 0; j + 1 < kGridSize; ++j) {
        for (int i = 0; i + 1 < kGridSize; ++i) {
            const auto a = std::uint32_t(j * kGridSize + i);
            const auto b = a + 1;
            const auto c = a + std::uint32_t(kGridSize);
            const auto d = c + 1;
            // Counter-clockwise seen from above (+y)
            indices.insert(indices.end(), {a, c, b, b, c, d});
        }
    }
    m_indexCount = GLsizei(indices.size());

    m_vao.create();
    m_vao.bind();
    m_vbo.create();
    m_vbo.bind();
    m_vbo.allocate(vertices.data(), int(vertices.size() * sizeof(float)));
    m_ebo.create();
    m_ebo.bind();
    m_ebo.allocate(indices.data(), int(indices.size() * sizeof(std::uint32_t)));
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), nullptr);
    m_vao.release();

    // Height (r) + rock coverage (g); sampled in the vertex shader, so no mipmaps
    m_heightSize = data.heightSize;
    m_heightTex  = std::make_unique<QOpenGLTexture>(QOpenGLTexture::Target2D);
    m_heightTex->setFormat(QOpenGLTexture::RG32F);
    m_heightTex->setSize(data.heightSize, data.heightSize);
    m_heightTex->setMipLevels(1);
    m_heightTex->allocateStorage(QOpenGLTexture::RG, QOpenGLTexture::Float32);
    m_heightTex->setData(QOpenGLTexture::RG, QOpenGLTexture::Float32, data.heightRock.data());
    m_heightTex->setMinMagFilters(QOpenGLTexture::Linear, QOpenGLTexture::Linear);
    m_heightTex->setWrapMode(QOpenGLTexture::ClampToEdge);

    m_detailSize = data.detailSize;
    m_detailTex  = std::make_unique<QOpenGLTexture>(QOpenGLTexture::Target2D);
    m_detailTex->setFormat(QOpenGLTexture::R8_UNorm);
    m_detailTex->setSize(data.detailSize, data.detailSize);
    m_detailTex->setMipLevels(m_detailTex->maximumMipLevels());
    m_detailTex->allocateStorage(QOpenGLTexture::Red, QOpenGLTexture::UInt8);
    m_detailTex->setData(QOpenGLTexture::Red, QOpenGLTexture::UInt8, data.detail.data());
    m_detailTex->generateMipMaps();
    m_detailTex->setMinMagFilters(QOpenGLTexture::LinearMipMapLinear, QOpenGLTexture::Linear);
    m_detailTex->setWrapMode(QOpenGLTexture::Repeat);
}

void Terrain::bindTextures(QOpenGLShaderProgram &program, const Placement &placement)
{
    program.setUniformValue("uHeightTex", 1);
    program.setUniformValue("uDetailTex", 2);
    program.setUniformValue("uHeightTexSize", float(m_heightSize));
    program.setUniformValue("uDetailTexSize", float(m_detailSize));
    program.setUniformValue("uCenter", placement.center);
    program.setUniformValue("uGroundY", placement.groundY);
    program.setUniformValue("uRadius", placement.radius);
    program.setUniformValue("uHalfSize", TerrainData::kHalfSize);
    program.setUniformValue("uRemapA", TerrainData::kRemapA);

    m_heightTex->bind(1);
    m_detailTex->bind(2);
}

void Terrain::releaseTextures()
{
    m_detailTex->release(2);
    m_heightTex->release(1);
}

void Terrain::draw(QOpenGLShaderProgram &program, const Placement &placement)
{
    bindTextures(program, placement);
    m_vao.bind();
    glDrawElements(GL_TRIANGLES, m_indexCount, GL_UNSIGNED_INT, nullptr);
    m_vao.release();
    releaseTextures();
}

} // namespace EvH::SimFy::Rendering
