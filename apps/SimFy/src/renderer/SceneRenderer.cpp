// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

#include <renderer/SceneRenderer.h>

#include <QOpenGLFramebufferObject>
#include <QOpenGLFramebufferObjectFormat>
#include <QtMath>
#include <cmath>

#include <SceneView.h>
#include <renderer/Model.h>

namespace EvH::SimFy::Rendering {

constexpr float kFovDegrees  = 40.0F;
constexpr int   kMsaaSamples = 4;

const char *kVertexShader = R"(
#version 330 core
layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUv;

uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProjection;
uniform mat3 uNormalMatrix;

out vec3 vWorldPos;
out vec3 vNormal;
out vec2 vUv;

void main()
{
    vec4 world  = uModel * vec4(aPosition, 1.0);
    vWorldPos   = world.xyz;
    vNormal     = uNormalMatrix * aNormal;
    vUv         = aUv;
    gl_Position = uProjection * uView * world;
}
)";

// Lighting is done in linear space: textures are sRGB, output is re-encoded.
const char *kFragmentShader = R"(
#version 330 core
in vec3 vWorldPos;
in vec3 vNormal;
in vec2 vUv;

uniform sampler2D uBaseColorTex;
uniform bool      uHasTexture;
uniform vec4      uBaseColor;
uniform vec3      uCameraPos;

out vec4 fragColor;

const vec3 kKeyDir   = normalize(vec3(-0.5, -1.0, -0.4)); // direction light travels
const vec3 kKeyColor = vec3(1.0, 0.96, 0.9) * 1.6;
const vec3 kFillDir  = normalize(vec3(0.7, -0.3, 0.6));
const vec3 kFillColor = vec3(0.45, 0.55, 0.7) * 0.5;
const vec3 kSky      = vec3(0.35, 0.40, 0.50);
const vec3 kGround   = vec3(0.12, 0.10, 0.09);

void main()
{
    vec4 base = uBaseColor;
    if (uHasTexture) {
        vec4 tex = texture(uBaseColorTex, vUv);
        base *= vec4(pow(tex.rgb, vec3(2.2)), tex.a);
    }

    vec3 N = normalize(vNormal);
    if (!gl_FrontFacing) N = -N;
    vec3 V = normalize(uCameraPos - vWorldPos);

    vec3 color = base.rgb * mix(kGround, kSky, N.y * 0.5 + 0.5);

    vec3  L    = -kKeyDir;
    float diff = max(dot(N, L), 0.0);
    float spec = pow(max(dot(N, normalize(L + V)), 0.0), 48.0) * 0.3;
    color += (base.rgb * diff + spec) * kKeyColor;

    L     = -kFillDir;
    color += base.rgb * max(dot(N, L), 0.0) * kFillColor;

    color     = color / (color + vec3(1.0));      // Reinhard tone map
    fragColor = vec4(pow(color, vec3(1.0 / 2.2)), base.a);
}
)";

SceneRenderer::SceneRenderer() = default;

// Qt Quick destroys the renderer on the render thread with the context
// current, so the GL objects owned by m_model and m_program release cleanly.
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
    if (view->source() != m_source) {
        m_source        = view->source();
        m_reloadPending = true;
    }
    m_yawDeg   = float(view->cameraYaw());
    m_pitchDeg = float(view->cameraPitch());
}

void SceneRenderer::initializeGl()
{
    initializeOpenGLFunctions();
    m_glInitialized = true;

    m_programReady = m_program.addShaderFromSourceCode(QOpenGLShader::Vertex, kVertexShader)
                     && m_program.addShaderFromSourceCode(QOpenGLShader::Fragment, kFragmentShader)
                     && m_program.link();
    if (!m_programReady) qCritical("SimFy: shader error: %s", qPrintable(m_program.log()));
}

void SceneRenderer::loadModel()
{
    m_model.reset();
    if (m_source.isEmpty()) return;

    const QString path  = m_source.isLocalFile() ? m_source.toLocalFile() : m_source.toString();
    auto          model = std::make_unique<Model>();
    if (!model->load(path)) {
        qCritical("SimFy: failed to load '%s': %s", qPrintable(path),
                  qPrintable(model->errorString()));
        return;
    }
    m_model = std::move(model);

    m_target      = (m_model->boundsMin() + m_model->boundsMax()) * 0.5F;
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
    m_projection.perspective(kFovDegrees, aspect, m_sceneRadius * 0.05F, m_sceneRadius * 20.0F);
}

void SceneRenderer::render()
{
    if (!m_glInitialized) initializeGl();
    if (m_reloadPending) {
        m_reloadPending = false;
        loadModel();
    }

    // Qt Quick shares this context and only resets state to GL defaults before
    // calling render(); the FBO is bound and the viewport covers it.
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);
    glEnable(GL_MULTISAMPLE);
    glClearColor(0.05F, 0.06F, 0.08F, 1.0F);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    if (!m_model || !m_programReady) return;

    updateCamera(framebufferObject()->size());

    const QMatrix4x4 model; // identity: node transforms are baked in at load
    m_program.bind();
    m_program.setUniformValue("uModel", model);
    m_program.setUniformValue("uView", m_view);
    m_program.setUniformValue("uProjection", m_projection);
    m_program.setUniformValue("uNormalMatrix", model.normalMatrix());
    m_program.setUniformValue("uCameraPos", m_cameraPos);
    m_program.setUniformValue("uBaseColorTex", 0);
    m_model->draw(m_program);
    m_program.release();
}

} // namespace EvH::SimFy::Rendering
