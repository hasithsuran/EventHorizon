// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

#include <renderer/SceneRenderer.h>

#include <QOpenGLFramebufferObject>
#include <QOpenGLFramebufferObjectFormat>
#include <QtMath>
#include <cmath>

#include <EvH/Log.h>
#include <SceneView.h>
#include <renderer/DustParticles.h>
#include <renderer/GpuProfiler.h>
#include <renderer/Model.h>
#include <renderer/ModelData.h>
#include <renderer/Shaders.h>
#include <renderer/ShadowMap.h>
#include <renderer/Terrain.h>
#include <renderer/TerrainData.h>

namespace EvH::SimFy::Rendering {

constexpr float kFovDegrees  = 40.0F;
constexpr int   kMsaaSamples = 4;

// Background color; the terrain edge fades into it (display space)
const QVector3D kClearColor(0.05F, 0.06F, 0.08F);

// Far plane in model radii: covers the terrain corners seen from the orbit
constexpr float kFarPlaneRadii = 40.0F;

// Shadow map half width around the model, in model radii. Covers the rover's
// shadow and the nearby ground and dust; beyond it shadows fade out. At 4096
// texels that is ~0.004 radii per texel.
constexpr float kShadowExtentRadii = 8.0F;
// Height range of everything that casts or receives (hills, dust), in model radii
constexpr float kShadowDepthMarginRadii = 4.0F;

namespace {

bool buildProgram(QOpenGLShaderProgram &program,
                  const QByteArray     &vertex,
                  const QByteArray     &fragment,
                  const char           *name)
{
    const bool ok = program.addShaderFromSourceCode(QOpenGLShader::Vertex, vertex)
                    && program.addShaderFromSourceCode(QOpenGLShader::Fragment, fragment)
                    && program.link();
    if (!ok) Log::error("{} shader program failed to build:\n{}", name, program.log());
    return ok;
}

} // namespace

SceneRenderer::SceneRenderer() = default;

// Qt Quick destroys the renderer on the render thread with the context
// current, so the GL objects owned by the members release cleanly.
SceneRenderer::~SceneRenderer() = default;

QOpenGLFramebufferObject *SceneRenderer::createFramebufferObject(const QSize &size)
{
    QOpenGLFramebufferObjectFormat format;
    format.setAttachment(QOpenGLFramebufferObject::CombinedDepthStencil);
    format.setSamples(kMsaaSamples);
    return new QOpenGLFramebufferObject(size, format);
}

void SceneRenderer::synchronize(QQuickFramebufferObject *item)
{
    // GUI thread is blocked here, so reading the item is safe
    const auto *view = static_cast<const SceneView *>(item);
    if (view->modelData() != m_modelData) {
        m_modelData     = view->modelData();
        m_uploadPending = true;
    }
    if (view->terrainData() != m_terrainData) {
        m_terrainData          = view->terrainData();
        m_terrainUploadPending = true;
    }
    m_dustEnabled = view->dustEnabled();

    const auto sunAzimuth   = float(view->sunAzimuth());
    const auto sunElevation = float(view->sunElevation());
    const bool shadows      = view->shadowsEnabled();
    if (sunAzimuth != m_sunAzimuthDeg || sunElevation != m_sunElevationDeg
        || shadows != m_shadowsEnabled)
        m_shadowDepthValid = false;
    m_sunAzimuthDeg   = sunAzimuth;
    m_sunElevationDeg = sunElevation;
    m_shadowsEnabled  = shadows;

    m_time     = view->sceneTime();
    m_yawDeg   = float(view->cameraYaw());
    m_pitchDeg = float(view->cameraPitch());
}

void SceneRenderer::initializeGl()
{
    initializeOpenGLFunctions();
    m_glInitialized = true;

    m_modelProgramReady
        = buildProgram(m_modelProgram, Shaders::modelVertex(), Shaders::modelFragment(), "model");
    m_terrainProgramReady = buildProgram(m_terrainProgram, Shaders::terrainVertex(),
                                         Shaders::terrainFragment(), "terrain");
    m_dustProgramReady
        = buildProgram(m_dustProgram, Shaders::dustVertex(), Shaders::dustFragment(), "dust");

    m_dust = std::make_unique<DustParticles>();
    m_dust->create();

    m_shadowProgramsReady = buildProgram(m_modelShadowProgram, Shaders::modelVertex(),
                                         Shaders::modelShadowFragment(), "model shadow")
                            && buildProgram(m_terrainShadowProgram, Shaders::terrainVertex(),
                                            Shaders::terrainShadowFragment(), "terrain shadow");
    m_dustShadowReady = buildProgram(m_dustShadowProgram, Shaders::dustVertex(),
                                     Shaders::dustShadowFragment(), "dust shadow");

    m_shadowMap = std::make_unique<ShadowMap>();
    if (!m_shadowMap->create()) m_shadowMap.reset();

    if constexpr (GpuProfiler::ENABLED) {
        m_profiler = std::make_unique<GpuProfiler>();
        if (!m_profiler->create()) m_profiler.reset();
    }
}

void SceneRenderer::uploadModel()
{
    m_model.reset();
    if (!m_modelData) return; // no source, or still loading

    m_model = std::make_unique<Model>();
    m_model->upload(*m_modelData);

    m_target           = (m_model->boundsMin() + m_model->boundsMax()) * 0.5F;
    m_groundY          = m_model->boundsMin().y();
    m_sceneRadius      = (m_model->boundsMax() - m_model->boundsMin()).length() * 0.5F;
    m_distance         = m_sceneRadius / qSin(qDegreesToRadians(kFovDegrees * 0.5F)) * 0.7F;
    m_shadowDepthValid = false;
}

void SceneRenderer::updateSun()
{
    // Same convention as the camera: azimuth around +Y from +Z, elevation above the horizon
    const float     az = qDegreesToRadians(m_sunAzimuthDeg);
    const float     el = qDegreesToRadians(m_sunElevationDeg);
    const QVector3D toSun(std::cos(el) * std::sin(az), std::sin(el), std::cos(el) * std::cos(az));
    m_sunDir = -toSun;

    // Orthographic box around the model, looking along the sunlight. The
    // ground under the box's footprint stretches along the light by
    // extent / tan(elevation), so the depth range grows as the sun sets.
    const float extent   = kShadowExtentRadii * m_sceneRadius;
    const float tanEl    = std::max(std::tan(el), 0.05F);
    const float distance = extent / tanEl + kShadowDepthMarginRadii * m_sceneRadius;
    m_sunPos             = m_target + toSun * distance;

    // Any up vector not parallel to the light; the sun is never below the horizon
    const QVector3D up
        = std::abs(toSun.y()) > 0.95F ? QVector3D(0.0F, 0.0F, 1.0F) : QVector3D(0.0F, 1.0F, 0.0F);
    m_lightView.setToIdentity();
    m_lightView.lookAt(m_sunPos, m_target, up);
    m_lightProjection.setToIdentity();
    m_lightProjection.ortho(-extent, extent, -extent, extent, 0.0F, 2.0F * distance);
    m_lightViewProj = m_lightProjection * m_lightView;
    m_shadowTexel   = 2.0F * extent / float(ShadowMap::kSize);
}

void SceneRenderer::updateCamera(const QSize &viewportSize)
{
    const float     yaw   = qDegreesToRadians(m_yawDeg);
    const float     pitch = qDegreesToRadians(m_pitchDeg);
    const QVector3D dir(std::cos(pitch) * std::sin(yaw), std::sin(pitch),
                        std::cos(pitch) * std::cos(yaw));

    m_cameraPos = m_target + dir * m_distance;
    m_view.setToIdentity();
    m_view.lookAt(m_cameraPos, m_target, QVector3D(0.0F, 1.0F, 0.0F));

    const float aspect = viewportSize.height() > 0
                             ? float(viewportSize.width()) / float(viewportSize.height())
                             : 1.0F;
    m_projection.setToIdentity();
    m_projection.perspective(kFovDegrees, aspect, m_sceneRadius * 0.05F,
                             m_sceneRadius * kFarPlaneRadii);
}

void SceneRenderer::render()
{
    if (!m_glInitialized) initializeGl();
    if (m_uploadPending) {
        m_uploadPending = false;
        uploadModel();
    }
    if (m_terrainUploadPending) {
        m_terrainUploadPending = false;
        m_terrain.reset();
        if (m_terrainData) {
            m_terrain = std::make_unique<Terrain>();
            m_terrain->upload(*m_terrainData);
        }
        m_shadowDepthValid = false;
    }

    // Qt Quick shares this context and only resets state to GL defaults before
    // calling render(); the FBO is bound and the viewport covers it.
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);
    glEnable(GL_MULTISAMPLE);
    glClearColor(kClearColor.x(), kClearColor.y(), kClearColor.z(), 1.0F);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    // Draw nothing until both are ready (SceneView::status): the terrain is
    // placed relative to the model, and the model should not float in a void
    if (!m_model || !m_terrain) return;
    if (m_profiler) m_profiler->beginFrame();

    updateCamera(framebufferObject()->size());
    updateSun();
    renderShadowMap();

    // Back to Qt Quick's FBO (render() left it bound before the shadow passes)
    framebufferObject()->bind();
    glViewport(0, 0, framebufferObject()->width(), framebufferObject()->height());
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);

    drawTerrain();
    drawModel();
    drawDust();
}

Terrain::Placement SceneRenderer::terrainPlacement() const
{
    return {QVector2D(m_target.x(), m_target.z()), m_groundY, m_sceneRadius};
}

void SceneRenderer::renderShadowMap()
{
    if (!m_shadowsEnabled || !m_shadowMap) return;

    // Depth layer: the casters are static, so only when something changed
    if (!m_shadowDepthValid && m_shadowProgramsReady) {
        const GpuProfiler::Scope timing(m_profiler.get(), GpuProfiler::Pass::ShadowDepth);
        m_shadowMap->beginOpaquePass();

        m_terrainShadowProgram.bind();
        m_terrainShadowProgram.setUniformValue("uView", m_lightView);
        m_terrainShadowProgram.setUniformValue("uProjection", m_lightProjection);
        m_terrain->draw(m_terrainShadowProgram, terrainPlacement());
        m_terrainShadowProgram.release();

        const QMatrix4x4 model;
        m_modelShadowProgram.bind();
        m_modelShadowProgram.setUniformValue("uModel", model);
        m_modelShadowProgram.setUniformValue("uView", m_lightView);
        m_modelShadowProgram.setUniformValue("uProjection", m_lightProjection);
        m_modelShadowProgram.setUniformValue("uNormalMatrix", model.normalMatrix());
        m_modelShadowProgram.setUniformValue("uBaseColorTex", 0);
        m_model->draw(m_modelShadowProgram);
        m_modelShadowProgram.release();

        m_shadowMap->endOpaquePass();
        m_shadowDepthValid = true;
    }

    // Dust layer: puffs move, so every frame while the dust is on
    const bool dust = m_dustEnabled && m_dustShadowReady;
    if (dust || m_shadowDustDrawn) {
        const GpuProfiler::Scope timing(m_profiler.get(), GpuProfiler::Pass::ShadowDust);
        m_shadowMap->beginDustPass();
        if (dust) {
            m_dustShadowProgram.bind();
            m_dustShadowProgram.setUniformValue("uView", m_lightView);
            m_dustShadowProgram.setUniformValue("uProjection", m_lightProjection);
            // From the sun: no near-camera fade (the shadow camera is far away)
            m_dustShadowProgram.setUniformValue("uCameraPos", m_sunPos);
            m_dustShadowProgram.setUniformValue("uTime", m_time);
            m_terrain->bindTextures(m_dustShadowProgram, terrainPlacement());
            m_dust->draw();
            m_terrain->releaseTextures();
            m_dustShadowProgram.release();
        }
        m_shadowMap->endDustPass();
        m_shadowDustDrawn = dust;
    }
}

void SceneRenderer::bindShadows(QOpenGLShaderProgram &program)
{
    program.setUniformValue("uSunDir", m_sunDir);
    const bool enabled = m_shadowsEnabled && m_shadowMap && m_shadowDepthValid;
    if (m_shadowMap)
        m_shadowMap->bindTextures(program, enabled, m_lightViewProj, m_shadowTexel);
    else
        ShadowMap::bindDisabled(program);
}

void SceneRenderer::releaseShadows()
{
    if (m_shadowMap) m_shadowMap->releaseTextures();
}

void SceneRenderer::drawTerrain()
{
    if (!m_terrain || !m_terrainProgramReady) return;
    const GpuProfiler::Scope timing(m_profiler.get(), GpuProfiler::Pass::Terrain);

    m_terrainProgram.bind();
    m_terrainProgram.setUniformValue("uView", m_view);
    m_terrainProgram.setUniformValue("uProjection", m_projection);
    m_terrainProgram.setUniformValue("uCameraPos", m_cameraPos);
    m_terrainProgram.setUniformValue("uFogColor", kClearColor);
    bindShadows(m_terrainProgram);
    m_terrain->draw(m_terrainProgram, terrainPlacement());
    releaseShadows();
    m_terrainProgram.release();
}

void SceneRenderer::drawModel()
{
    if (!m_modelProgramReady) return;
    const GpuProfiler::Scope timing(m_profiler.get(), GpuProfiler::Pass::Model);

    const QMatrix4x4 model; // identity: node transforms are baked in at load
    m_modelProgram.bind();
    m_modelProgram.setUniformValue("uModel", model);
    m_modelProgram.setUniformValue("uView", m_view);
    m_modelProgram.setUniformValue("uProjection", m_projection);
    m_modelProgram.setUniformValue("uNormalMatrix", model.normalMatrix());
    m_modelProgram.setUniformValue("uCameraPos", m_cameraPos);
    m_modelProgram.setUniformValue("uBaseColorTex", 0);
    bindShadows(m_modelProgram);
    m_model->draw(m_modelProgram);
    releaseShadows();
    m_modelProgram.release();
}

void SceneRenderer::drawDust()
{
    if (!m_dustEnabled || !m_dustProgramReady) return;
    const GpuProfiler::Scope timing(m_profiler.get(), GpuProfiler::Pass::Dust);

    // Over all geometry: depth-tested so the rover and hills hide it, but not
    // written, and premultiplied-alpha blended
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);

    m_dustProgram.bind();
    m_dustProgram.setUniformValue("uView", m_view);
    m_dustProgram.setUniformValue("uProjection", m_projection);
    m_dustProgram.setUniformValue("uCameraPos", m_cameraPos);
    m_dustProgram.setUniformValue("uTime", m_time);
    m_terrain->bindTextures(m_dustProgram, terrainPlacement());
    bindShadows(m_dustProgram);
    m_dust->draw();
    releaseShadows();
    m_terrain->releaseTextures();
    m_dustProgram.release();

    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

} // namespace EvH::SimFy::Rendering
