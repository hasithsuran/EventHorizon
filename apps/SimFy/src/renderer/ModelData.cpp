// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

#include <renderer/ModelData.h>

#include <EvH/Log.h>

#include <QByteArray>
#include <QFileInfo>
#include <QHash>
#include <QtConcurrent/QtConcurrentMap>
#include <assimp/Importer.hpp>
#include <assimp/postprocess.h>
#include <assimp/scene.h>
#include <limits>
#include <string_view>

namespace EvH::SimFy::Rendering {

namespace {

/// One image to decode. Exactly one source is set.
struct ImageJob
{
    const aiTexture *embedded = nullptr;
    QString          filePath;
    QImage           result;
};

/// Converts an Assimp texture (compressed or raw BGRA texels) to a QImage.
QImage imageFromEmbedded(const aiTexture *tex)
{
    if (tex->mHeight == 0) {
        // Compressed (PNG/JPEG): mWidth holds the byte size
        return QImage::fromData(reinterpret_cast<const uchar *>(tex->pcData),
                                static_cast<int>(tex->mWidth));
    }
    // Raw aiTexel (b, g, r, a) matches QImage::Format_ARGB32 on little-endian.
    // Not detached: the caller converts the format, which copies.
    return QImage(reinterpret_cast<const uchar *>(tex->pcData), static_cast<int>(tex->mWidth),
                  static_cast<int>(tex->mHeight), QImage::Format_ARGB32);
}

/// Key identifying an image source, so duplicates are decoded once.
/// Embedded textures are keyed by content (glTF exporters often embed the
/// same image several times); external files by absolute path.
QByteArray imageKey(const aiTexture *embedded, const QString &filePath)
{
    if (!embedded) return filePath.toUtf8();
    const qsizetype size = embedded->mHeight == 0
                               ? qsizetype(embedded->mWidth)
                               : qsizetype(embedded->mWidth) * embedded->mHeight * 4;
    // Raw view of Assimp-owned memory; only used while the importer is alive
    return QByteArray::fromRawData(reinterpret_cast<const char *>(embedded->pcData), size);
}

void readMaterials(const aiScene *scene, const QString &baseDir, ModelData &out)
{
    std::vector<ImageJob>  jobs;
    QHash<QByteArray, int> jobForKey;

    for (unsigned int i = 0; i < scene->mNumMaterials; ++i) {
        const aiMaterial       *src = scene->mMaterials[i];
        ModelData::MaterialData mat;

        aiColor4D color;
        if (src->Get(AI_MATKEY_BASE_COLOR, color) == AI_SUCCESS
            || src->Get(AI_MATKEY_COLOR_DIFFUSE, color) == AI_SUCCESS)
            mat.baseColor = QVector4D(color.r, color.g, color.b, color.a);

        aiString alphaMode;
        if (src->Get("$mat.gltf.alphaMode", 0, 0, alphaMode) == AI_SUCCESS)
            mat.blend = (std::string_view(alphaMode.C_Str()) == "BLEND");

        aiString texPath;
        if (src->GetTexture(aiTextureType_BASE_COLOR, 0, &texPath) == AI_SUCCESS
            || src->GetTexture(aiTextureType_DIFFUSE, 0, &texPath) == AI_SUCCESS) {
            ImageJob job;
            job.embedded = scene->GetEmbeddedTexture(texPath.C_Str());
            if (!job.embedded) job.filePath = baseDir + u'/' + QString::fromUtf8(texPath.C_Str());

            const QByteArray key = imageKey(job.embedded, job.filePath);
            auto             it  = jobForKey.constFind(key);
            if (it == jobForKey.cend()) {
                it = jobForKey.insert(key, int(jobs.size()));
                jobs.push_back(std::move(job));
            }
            mat.image = *it;
        }

        out.materials.push_back(mat);
    }

    // Decoding dominates load time; spread it over the thread pool
    QtConcurrent::blockingMap(jobs, [](ImageJob &job) {
        const QImage image = job.embedded ? imageFromEmbedded(job.embedded) : QImage(job.filePath);
        // QOpenGLTexture uploads RGBA8888; convert here instead of on the render thread
        if (!image.isNull()) job.result = image.convertToFormat(QImage::Format_RGBA8888);
    });

    out.images.reserve(jobs.size());
    for (ImageJob &job : jobs) {
        if (job.result.isNull()) {
            if (job.embedded)
                Log::warn("Could not load embedded texture '{}'", job.embedded->mFilename.C_Str());
            else
                Log::warn("Could not load texture '{}'", job.filePath);
        }
        out.images.push_back(std::move(job.result));
    }
}

void readMeshes(const aiScene *scene, ModelData &out)
{
    constexpr float inf = std::numeric_limits<float>::max();
    out.boundsMin       = QVector3D(inf, inf, inf);
    out.boundsMax       = QVector3D(-inf, -inf, -inf);

    for (unsigned int m = 0; m < scene->mNumMeshes; ++m) {
        const aiMesh       *src = scene->mMeshes[m];
        ModelData::MeshData mesh;
        mesh.material = src->mMaterialIndex;

        mesh.vertices.resize(src->mNumVertices);
        for (unsigned int v = 0; v < src->mNumVertices; ++v) {
            const aiVector3D &p = src->mVertices[v];
            const aiVector3D  n = src->HasNormals() ? src->mNormals[v] : aiVector3D(0, 1, 0);
            const aiVector3D  t
                = src->HasTextureCoords(0) ? src->mTextureCoords[0][v] : aiVector3D(0, 0, 0);
            mesh.vertices[v] = {{p.x, p.y, p.z}, {n.x, n.y, n.z}, {t.x, t.y}};

            out.boundsMin = QVector3D(qMin(out.boundsMin.x(), p.x), qMin(out.boundsMin.y(), p.y),
                                      qMin(out.boundsMin.z(), p.z));
            out.boundsMax = QVector3D(qMax(out.boundsMax.x(), p.x), qMax(out.boundsMax.y(), p.y),
                                      qMax(out.boundsMax.z(), p.z));
        }

        mesh.indices.reserve(static_cast<size_t>(src->mNumFaces) * 3);
        for (unsigned int f = 0; f < src->mNumFaces; ++f) {
            const aiFace &face = src->mFaces[f];
            if (face.mNumIndices != 3) continue; // skip leftover points/lines
            mesh.indices.insert(mesh.indices.end(), face.mIndices, face.mIndices + 3);
        }
        if (mesh.indices.empty()) continue;

        out.meshes.push_back(std::move(mesh));
    }
}

} // namespace

ModelData loadModelData(const QString &path)
{
    ModelData out;

    // FlipUVs restores glTF's top-left UV origin, matching the unflipped
    // QImage rows uploaded by Model::upload().
    Assimp::Importer importer;
    const aiScene   *scene = importer.ReadFile(
        path.toStdString(), aiProcess_Triangulate | aiProcess_PreTransformVertices
                                | aiProcess_GenSmoothNormals | aiProcess_JoinIdenticalVertices
                                | aiProcess_FlipUVs);
    if (!scene || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE) || !scene->mRootNode) {
        out.error = QString::fromUtf8(importer.GetErrorString());
        return out;
    }

    readMaterials(scene, QFileInfo(path).absolutePath(), out);
    readMeshes(scene, out);

    if (out.meshes.empty()) out.error = QStringLiteral("Model contains no triangle meshes");
    return out;
}

} // namespace EvH::SimFy::Rendering
