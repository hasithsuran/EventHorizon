// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

/**
 * @file SceneView.h
 * @brief Qt Quick item that renders the SimFy scene with OpenGL.
 */

#pragma once
#include <QElapsedTimer>
#include <QFutureWatcher>
#include <QQuickFramebufferObject>
#include <QUrl>
#include <QtQml/qqmlregistration.h>
#include <memory>

namespace EvH::SimFy {

namespace Rendering {
struct ModelData;
struct TerrainData;
} // namespace Rendering

/**
 * @class SceneView
 * @brief QML item that renders a single model with an orbit camera.
 *
 * The item owns only GUI-thread state: the model source, the loaded model
 * data and the camera angles. Rendering happens on the scene graph render
 * thread in Rendering::SceneRenderer, which copies this state in
 * synchronize() and draws into an OpenGL framebuffer object that Qt Quick
 * composites like any other texture. The window must therefore use the
 * OpenGL graphics API (see main()).
 *
 * Setting @ref source starts loading the model on the global thread pool
 * (Rendering::loadModelData()), so the window shows up immediately and the
 * model appears once it is decoded; @ref status reports progress. Only the
 * final GPU upload runs on the render thread. The decoded data is kept so the
 * renderer can re-upload it if Qt Quick recreates the scene graph.
 *
 * The model stands on procedural Mars terrain (Rendering::TerrainData), which
 * is generated on the thread pool, in parallel with the model, when the item
 * is created. The scene is shown only once both are ready, so the model never
 * appears without ground under it; @ref status stays Loading until then.
 *
 * A drifting dust haze (Rendering::DustParticles) is animated over time. While
 * @ref dustEnabled is true and the scene is Ready, the item requests a new
 * frame after every presented frame, so SimFy renders continuously (at the
 * display rate); with it off, frames are only rendered on changes.
 *
 * The scene is lit by a directional sun at @ref sunAzimuth / @ref sunElevation
 * that casts shadow-mapped shadows: the rover on itself and the ground, hills
 * on everything, and the dust haze as soft moving shade on the rover and
 * ground; the haze in turn darkens where the rover or a hill shades it.
 * @ref shadowsEnabled turns the shadows off.
 *
 * The camera always looks at the center of the model's bounding box from a
 * distance that fits the whole model in view. Its direction is set by
 * @ref cameraYaw and @ref cameraPitch; the item does no input handling itself,
 * so QML decides how they are driven (Main.qml orbits with a DragHandler).
 *
 * @code{.qml}
 * SceneView {
 *     anchors.fill: parent
 *     source: "file:///path/to/model.glb"
 *     cameraYaw: 40
 *     cameraPitch: 20
 * }
 * @endcode
 */
class SceneView : public QQuickFramebufferObject
{
    Q_OBJECT
    QML_ELEMENT

    /// Model file to render (glTF/GLB, OBJ, FBX, ...). Must be a local file:
    /// Assimp cannot read from Qt resources.
    Q_PROPERTY(QUrl source READ source WRITE setSource NOTIFY sourceChanged FINAL)

    /// Loading state of @ref source.
    Q_PROPERTY(Status status READ status NOTIFY statusChanged FINAL)

    /// Why loading failed when @ref status is Error; empty otherwise.
    Q_PROPERTY(QString errorString READ errorString NOTIFY statusChanged FINAL)

    /// Camera rotation around the world Y axis, in degrees. 0 looks along -Z
    /// (camera on the +Z side of the model). Wrapped into (-360, 360).
    Q_PROPERTY(qreal cameraYaw READ cameraYaw WRITE setCameraYaw NOTIFY cameraYawChanged FINAL)

    /// Camera elevation above the horizontal plane, in degrees. Clamped to
    /// [minCameraPitch, maxCameraPitch]: above the ground, and short of the
    /// pole so the view never flips.
    Q_PROPERTY(
        qreal cameraPitch READ cameraPitch WRITE setCameraPitch NOTIFY cameraPitchChanged FINAL)

    /// Animated dust haze on/off. On means continuous rendering.
    Q_PROPERTY(
        bool dustEnabled READ dustEnabled WRITE setDustEnabled NOTIFY dustEnabledChanged FINAL)

    /// Sun direction around the world Y axis, in degrees; same convention as
    /// cameraYaw (0 = sun on the +Z side). Wrapped into (-360, 360).
    Q_PROPERTY(qreal sunAzimuth READ sunAzimuth WRITE setSunAzimuth NOTIFY sunAzimuthChanged FINAL)

    /// Sun height above the horizon, in degrees. Clamped to
    /// [minSunElevation, 90]; low suns cast long shadows.
    Q_PROPERTY(
        qreal sunElevation READ sunElevation WRITE setSunElevation NOTIFY sunElevationChanged FINAL)

    /// Sun shadows on/off.
    Q_PROPERTY(bool shadowsEnabled READ shadowsEnabled WRITE setShadowsEnabled NOTIFY
                   shadowsEnabledChanged FINAL)

    /// Lower bound for sunElevation, in degrees.
    Q_PROPERTY(qreal minSunElevation READ minSunElevation CONSTANT FINAL)

    /// Lower bound for cameraPitch, in degrees.
    Q_PROPERTY(qreal minCameraPitch READ minCameraPitch CONSTANT FINAL)

    /// Upper bound for cameraPitch, in degrees.
    Q_PROPERTY(qreal maxCameraPitch READ maxCameraPitch CONSTANT FINAL)

public:
    /// Loading state, as for QML's Image.
    enum Status {
        Null,    ///< no source set
        Loading, ///< source is being loaded in the background
        Ready,   ///< model loaded and terrain generated; both handed to the renderer
        Error    ///< loading failed, see errorString
    };
    Q_ENUM(Status)

    /**
     * @brief Constructs the view with a three-quarter camera angle from the
     *        front right, slightly above the model.
     */
    explicit SceneView(QQuickItem *parent = nullptr);
    ~SceneView() override;

    /// Called by Qt Quick on the render thread.
    Renderer *createRenderer() const override;

    QUrl    source() const { return m_source; }
    void    setSource(const QUrl &source);
    Status  status() const { return m_status; }
    QString errorString() const { return m_errorString; }
    qreal   cameraYaw() const { return m_yawDeg; }
    void    setCameraYaw(qreal degrees);
    qreal   cameraPitch() const { return m_pitchDeg; }
    void    setCameraPitch(qreal degrees);
    qreal   minCameraPitch() const;
    qreal   maxCameraPitch() const;
    bool    dustEnabled() const { return m_dustEnabled; }
    void    setDustEnabled(bool enabled);
    qreal   sunAzimuth() const { return m_sunAzimuthDeg; }
    void    setSunAzimuth(qreal degrees);
    qreal   sunElevation() const { return m_sunElevationDeg; }
    void    setSunElevation(qreal degrees);
    qreal   minSunElevation() const;
    bool    shadowsEnabled() const { return m_shadowsEnabled; }
    void    setShadowsEnabled(bool enabled);

    /// Seconds since the item was created; drives the dust animation.
    /// Read by the renderer in synchronize().
    float sceneTime() const { return float(double(m_clock.elapsed()) / 1000.0); }

    /// Loaded model, or null. Read by the renderer in synchronize().
    std::shared_ptr<const Rendering::ModelData> modelData() const { return m_modelData; }

    /// Generated terrain, or null while generating. Read by the renderer in synchronize().
    std::shared_ptr<const Rendering::TerrainData> terrainData() const { return m_terrainData; }

signals:
    void sourceChanged();
    void statusChanged();
    void cameraYawChanged();
    void cameraPitchChanged();
    void dustEnabledChanged();
    void sunAzimuthChanged();
    void sunElevationChanged();
    void shadowsEnabledChanged();

protected:
    void itemChange(ItemChange change, const ItemChangeData &value) override;

private:
    using ModelDataPtr   = std::shared_ptr<const Rendering::ModelData>;
    using TerrainDataPtr = std::shared_ptr<const Rendering::TerrainData>;

    void onLoadFinished();
    void updateReadyStatus();
    void setStatus(Status status, const QString &errorString = {});
    void onFrameSwapped();

    QUrl                           m_source;
    Status                         m_status = Null;
    QString                        m_errorString;
    ModelDataPtr                   m_modelData;
    QFutureWatcher<ModelDataPtr>   m_loader;
    TerrainDataPtr                 m_terrainData;
    QFutureWatcher<TerrainDataPtr> m_terrainLoader;
    qreal                          m_yawDeg          = 0.0;
    qreal                          m_pitchDeg        = 0.0;
    bool                           m_dustEnabled     = true;
    qreal                          m_sunAzimuthDeg   = 0.0;
    qreal                          m_sunElevationDeg = 0.0;
    bool                           m_shadowsEnabled  = true;
    QElapsedTimer                  m_clock;
    QMetaObject::Connection        m_frameSwappedConnection;
};

} // namespace EvH::SimFy
