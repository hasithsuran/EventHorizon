// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

#include <renderer/SceneRenderer.h>

#include <QOpenGLFramebufferObject>
#include <QOpenGLFramebufferObjectFormat>
#include <QtMath>
#include <cmath>

#include <SceneView.h>
#include <renderer/DustParticles.h>
#include <renderer/Model.h>
#include <renderer/ModelData.h>
#include <renderer/Shaders.h>
#include <renderer/Terrain.h>
#include <renderer/TerrainData.h>

namespace EvH::SimFy::Rendering {

constexpr float kFovDegrees  = 40.0F;
constexpr int   kMsaaSamples = 4;

// Background color; the terrain edge fades into it (display space)
const QVector3D kClearColor(0.05F, 0.06F, 0.08F);

// Far plane in model radii: covers the terrain corners seen from the orbit
constexpr float kFarPlaneRadii = 40.0F;

namespace {

bool buildProgram(QOpenGLShaderProgram &program,
                  const QByteArray     &vertex,
                  const QByteArray     &fragment,
                  const char           *name)
{
    const bool ok = program.addShaderFromSourceCode(QOpenGLShader::Vertex, vertex)
                    && program.addShaderFromSourceCode(QOpenGLShader::Fragment, fragment)
                    && program.link();
    if (!ok) qCritical("SimFy: %s shader error: %s", name, qPrintable(program.log()));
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
    m_time        = view->sceneTime();
    m_yawDeg      = float(view->cameraYaw());
    m_pitchDeg    = float(view->cameraPitch());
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
}

void SceneRenderer::uploadModel()
{
    m_model.reset();
    if (!m_modelData) return; // no source, or still loading

    m_model = std::make_unique<Model>();
    m_model->upload(*m_modelData);

    m_target      = (m_model->boundsMin() + m_model->boundsMax()) * 0.5F;
    m_groundY     = m_model->boundsMin().y();
    m_sceneRadius = (m_model->boundsMax() - m_model->boundsMin()).length() * 0.5F;
    m_distance    = m_sceneRadius / qSin(qDegreesToRadians(kFovDegrees * 0.5F)) * 0.7F;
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

    updateCamera(framebufferObject()->size());
    drawTerrain();
    drawModel();
    drawDust();
}

Terrain::Placement SceneRenderer::terrainPlacement() const
{
    return {QVector2D(m_target.x(), m_target.z()), m_groundY, m_sceneRadius};
}

void SceneRenderer::drawTerrain()
{
    if (!m_terrain || !m_terrainProgramReady) return;

    m_terrainProgram.bind();
    m_terrainProgram.setUniformValue("uView", m_view);
    m_terrainProgram.setUniformValue("uProjection", m_projection);
    m_terrainProgram.setUniformValue("uCameraPos", m_cameraPos);
    m_terrainProgram.setUniformValue("uFogColor", kClearColor);
    m_terrain->draw(m_terrainProgram, terrainPlacement());
    m_terrainProgram.release();
}

void SceneRenderer::drawModel()
{
    if (!m_modelProgramReady) return;

    const QMatrix4x4 model; // identity: node transforms are baked in at load
    m_modelProgram.bind();
    m_modelProgram.setUniformValue("uModel", model);
    m_modelProgram.setUniformValue("uView", m_view);
    m_modelProgram.setUniformValue("uProjection", m_projection);
    m_modelProgram.setUniformValue("uNormalMatrix", model.normalMatrix());
    m_modelProgram.setUniformValue("uCameraPos", m_cameraPos);
    m_modelProgram.setUniformValue("uBaseColorTex", 0);
    m_model->draw(m_modelProgram);
    m_modelProgram.release();
}

void SceneRenderer::drawDust()
{
    if (!m_dustEnabled || !m_dustProgramReady) return;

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
    m_dust->draw();
    m_terrain->releaseTextures();
    m_dustProgram.release();

    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

} // namespace EvH::SimFy::Rendering
