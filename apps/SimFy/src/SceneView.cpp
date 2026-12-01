// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

#include <SceneView.h>
#include <renderer/ModelData.h>
#include <renderer/SceneRenderer.h>
#include <renderer/TerrainData.h>

#include <QQuickWindow>
#include <QVector3D>
#include <QtConcurrent/QtConcurrentRun>
#include <QtMath>
#include <cmath>

namespace EvH::SimFy {

constexpr qreal         kMinPitchDeg        = 5.0;  // stay above the ground
constexpr qreal         kMaxPitchDeg        = 85.0; // keep away from the pole
constexpr qreal         kMinSunElevationDeg = 5.0;  // shadows get too long below this
constexpr qreal         kMaxSunElevationDeg = 90.0;
constexpr std::uint32_t kTerrainSeed        = 0x4d415253U; // "MARS": same terrain every launch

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

    // Afternoon sun from the front left of the initial view, high enough that
    // the rover's shadow falls mostly beside it
    const QVector3D toSun = QVector3D(0.5F, 1.0F, 0.4F).normalized();
    m_sunAzimuthDeg       = qRadiansToDegrees(std::atan2(toSun.x(), toSun.z()));
    m_sunElevationDeg     = qRadiansToDegrees(std::asin(toSun.y()));

    connect(&m_loader, &QFutureWatcher<ModelDataPtr>::finished, this, &SceneView::onLoadFinished);

    m_clock.start();

    // The terrain does not depend on the model (it is sized in model radii),
    // so it is generated in parallel with the model load.
    connect(&m_terrainLoader, &QFutureWatcher<TerrainDataPtr>::finished, this, [this] {
        m_terrainData = m_terrainLoader.result();
        updateReadyStatus();
    });
    m_terrainLoader.setFuture(QtConcurrent::run([] {
        return std::make_shared<const Rendering::TerrainData>(
            Rendering::generateTerrain(kTerrainSeed));
    }));
}

// A load still running keeps going on the pool; it holds no reference to
// this item and its result is simply dropped.
SceneView::~SceneView() = default;

QQuickFramebufferObject::Renderer *SceneView::createRenderer() const
{
    return new Rendering::SceneRenderer();
}

void SceneView::setSource(const QUrl &source)
{
    if (source == m_source) return;
    m_source = source;
    emit sourceChanged();

    // Drop the old model now rather than showing it while the new one loads
    m_modelData.reset();
    update();

    if (m_source.isEmpty()) {
        m_loader.setFuture({}); // stop watching any load in flight
        setStatus(Null);
        return;
    }

    const QString path = m_source.isLocalFile() ? m_source.toLocalFile() : m_source.toString();
    setStatus(Loading);
    // setFuture() also discards a pending result of a previous load
    m_loader.setFuture(QtConcurrent::run([path] {
        return std::make_shared<const Rendering::ModelData>(Rendering::loadModelData(path));
    }));
}

void SceneView::onLoadFinished()
{
    ModelDataPtr data = m_loader.result();
    if (!data->isValid()) {
        qCritical("SimFy: failed to load '%s': %s", qPrintable(m_source.toString()),
                  qPrintable(data->error));
        setStatus(Error, data->error);
        return;
    }
    m_modelData = std::move(data);
    updateReadyStatus();
}

void SceneView::updateReadyStatus()
{
    // The model and terrain finish independently; show them together
    if (m_status != Loading || !m_modelData || !m_terrainData) return;
    setStatus(Ready);
    update();
}

void SceneView::setStatus(Status status, const QString &errorString)
{
    if (status == m_status && errorString == m_errorString) return;
    m_status      = status;
    m_errorString = errorString;
    emit statusChanged();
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
    degrees = qBound(kMinPitchDeg, degrees, kMaxPitchDeg);
    if (qFuzzyCompare(degrees, m_pitchDeg)) return;
    m_pitchDeg = degrees;
    emit cameraPitchChanged();
    update();
}

void SceneView::setDustEnabled(bool enabled)
{
    if (enabled == m_dustEnabled) return;
    m_dustEnabled = enabled;
    emit dustEnabledChanged();
    update(); // also restarts the frame loop (onFrameSwapped)
}

void SceneView::setSunAzimuth(qreal degrees)
{
    degrees = std::fmod(degrees, 360.0);
    if (qFuzzyCompare(degrees, m_sunAzimuthDeg)) return;
    m_sunAzimuthDeg = degrees;
    emit sunAzimuthChanged();
    update();
}

void SceneView::setSunElevation(qreal degrees)
{
    degrees = qBound(kMinSunElevationDeg, degrees, kMaxSunElevationDeg);
    if (qFuzzyCompare(degrees, m_sunElevationDeg)) return;
    m_sunElevationDeg = degrees;
    emit sunElevationChanged();
    update();
}

qreal SceneView::minSunElevation() const
{
    return kMinSunElevationDeg;
}

void SceneView::setShadowsEnabled(bool enabled)
{
    if (enabled == m_shadowsEnabled) return;
    m_shadowsEnabled = enabled;
    emit shadowsEnabledChanged();
    update();
}

void SceneView::itemChange(ItemChange change, const ItemChangeData &value)
{
    QQuickFramebufferObject::itemChange(change, value);
    if (change != ItemSceneChange) return;

    disconnect(m_frameSwappedConnection);
    if (value.window) {
        // Emitted on the render thread; queued to this (GUI thread) object
        m_frameSwappedConnection = connect(value.window, &QQuickWindow::frameSwapped, this,
                                           &SceneView::onFrameSwapped, Qt::QueuedConnection);
    }
}

void SceneView::onFrameSwapped()
{
    // Keep animating: each presented frame asks for the next one
    if (m_dustEnabled && m_status == Ready) update();
}

qreal SceneView::minCameraPitch() const
{
    return kMinPitchDeg;
}

qreal SceneView::maxCameraPitch() const
{
    return kMaxPitchDeg;
}

} // namespace EvH::SimFy
