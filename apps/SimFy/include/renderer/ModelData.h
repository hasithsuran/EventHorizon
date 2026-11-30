// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

/**
 * @file ModelData.h
 * @brief CPU-side model data, loaded without an OpenGL context.
 */

#pragma once
#include <QImage>
#include <QString>
#include <QVector3D>
#include <QVector4D>
#include <cstdint>
#include <vector>

namespace EvH::SimFy::Rendering {

/**
 * @struct ModelData
 * @brief Everything needed to create a Model's GPU resources.
 *
 * Produced by loadModelData() on any thread and consumed by Model::upload()
 * on the render thread, so the slow parts of loading (file parsing, image
 * decoding) never block rendering.
 */
struct ModelData
{
    /// Interleaved vertex layout uploaded as-is (attribute locations 0, 1, 2).
    struct Vertex
    {
        float position[3];
        float normal[3];
        float uv[2];
    };

    struct MeshData
    {
        std::vector<Vertex>        vertices;
        std::vector<std::uint32_t> indices;
        unsigned int               material = 0;
    };

    struct MaterialData
    {
        QVector4D baseColor{1.0F, 1.0F, 1.0F, 1.0F};
        int       image = -1; ///< index into images, or -1 for no base color texture
        bool      blend = false;
    };

    std::vector<MeshData>     meshes;
    std::vector<MaterialData> materials;
    /// Decoded base color textures in QImage::Format_RGBA8888 (ready for upload).
    /// Identical source images are decoded once and shared between materials.
    std::vector<QImage> images;
    QVector3D           boundsMin;
    QVector3D           boundsMax;
    QString             error; ///< non-empty if loading failed

    bool isValid() const { return error.isEmpty() && !meshes.empty(); }
};

/**
 * @brief Loads a model file (glTF/GLB, OBJ, FBX, ...) through Assimp.
 *
 * Node transforms are baked into the vertices. Base color textures (embedded
 * or external) are decoded in parallel on the global thread pool.
 * Thread-safe; needs no OpenGL context.
 *
 * @param path  Path to a local model file.
 * @return      The model; on failure ModelData::error describes the problem.
 */
ModelData loadModelData(const QString &path);

} // namespace EvH::SimFy::Rendering
