// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

#include <renderer/Shaders.h>

#include <EvH/Log.h>
#include <QFile>
#include <QHash>
#include <QString>
#include <initializer_list>

namespace EvH::SimFy::Rendering::Shaders {

namespace {

constexpr const char *kVersion = "#version 330 core\n";

// Resource prefix of the GLSL files in src/renderer/shaders (see CMakeLists.txt)
constexpr const char *kResourceDir = ":/simfy/shaders/";

// Contents of one shader file. Files are read once and cached; all callers run
// on the render thread. A missing file is logged and yields an empty chunk, so
// the program fails to compile and SceneRenderer reports the shader error.
QByteArray chunk(const char *name)
{
    static QHash<QByteArray, QByteArray> cache;

    const auto cached = cache.constFind(name);
    if (cached != cache.constEnd()) return *cached;

    QFile file(QString::fromLatin1(kResourceDir) + QString::fromLatin1(name));
    if (!file.open(QIODevice::ReadOnly)) {
        Log::error("Cannot read shader '{}': {}", name, file.errorString());
        return {};
    }
    return *cache.insert(name, file.readAll());
}

// The #version line followed by the named files, in order
QByteArray assemble(std::initializer_list<const char *> names)
{
    QByteArray source = kVersion;
    for (const char *name : names) source += chunk(name);
    return source;
}

} // namespace

QByteArray modelVertex()
{
    return assemble({"model.vert"});
}

QByteArray modelFragment()
{
    return assemble({"lighting.glsl", "shadow.glsl", "model.frag"});
}

QByteArray modelShadowFragment()
{
    return assemble({"model_shadow.frag"});
}

QByteArray terrainVertex()
{
    return assemble({"terrain_common.glsl", "terrain.vert"});
}

QByteArray terrainFragment()
{
    return assemble({"terrain_common.glsl", "lighting.glsl", "shadow.glsl", "terrain.frag"});
}

QByteArray terrainShadowFragment()
{
    return assemble({"depth_only.frag"});
}

QByteArray dustVertex()
{
    return assemble({"terrain_common.glsl", "dust.vert"});
}

QByteArray dustFragment()
{
    return assemble({"lighting.glsl", "shadow.glsl", "dust_shape.glsl", "dust.frag"});
}

QByteArray dustShadowFragment()
{
    return assemble({"dust_shape.glsl", "dust_shadow.frag"});
}

} // namespace EvH::SimFy::Rendering::Shaders
