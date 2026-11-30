// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

#include <SceneView.h>
#include <renderer/SceneRenderer.h>

#include <QVector3D>
#include <QtMath>
#include <cmath>

namespace EvH::SimFy {

constexpr qreal kMaxPitchDeg = 85.0; // keep away from the poles

SceneView::SceneView(QQuickItem *parent)
    : QQuickFramebufferObject(parent)
{
    // The FBO is rendered with GL's bottom-left origin; Qt Quick samples
    // textures top-left first, so flip it when compositing.
    setMirrorVertically(true);

    // Initial three-quarter view from front-right, slightly above
    const QVector3D viewDir = QVector3D(1.0F, 0.55F, 1.2F).normalized();
    m_yawDeg                = qRadiansToDegrees(std::atan2(viewDir.x(), viewDir.z()));
    m_pitchDeg              = qRadiansToDegrees(std::asin(viewDir.y()));
}

QQuickFramebufferObject::Renderer *SceneView::createRenderer() const
{
    return new Rendering::SceneRenderer();
}

void SceneView::setSource(const QUrl &source)
{
    if (source == m_source) return;
    m_source = source;
    emit sourceChanged();
    update();
}

void SceneView::setCameraYaw(qreal degrees)
{
    degrees = std::fmod(degrees, 360.0);
    if (qFuzzyCompare(degrees, m_yawDeg)) return;
    m_yawDeg = degrees;
    emit cameraYawChanged();
    update();
}

void SceneView::setCameraPitch(qreal degrees)
{
    degrees = qBound(-kMaxPitchDeg, degrees, kMaxPitchDeg);
    if (qFuzzyCompare(degrees, m_pitchDeg)) return;
    m_pitchDeg = degrees;
    emit cameraPitchChanged();
    update();
}

qreal SceneView::maxCameraPitch() const
{
    return kMaxPitchDeg;
}

} // namespace EvH::SimFy
