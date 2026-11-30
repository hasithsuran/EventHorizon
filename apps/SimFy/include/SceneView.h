// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

/**
 * @file SceneView.h
 * @brief Qt Quick item that renders the SimFy scene with OpenGL.
 */

#pragma once
#include <QQuickFramebufferObject>
#include <QUrl>
#include <QtQml/qqmlregistration.h>

namespace EvH::SimFy {

/**
 * @class SceneView
 * @brief QML item that renders a single model with an orbit camera.
 *
 * The item owns only GUI-thread state: the model source and the camera
 * angles. Rendering happens on the scene graph render thread in
 * Rendering::SceneRenderer, which copies this state in synchronize() and
 * draws into an OpenGL framebuffer object that Qt Quick composites like any
 * other texture. The window must therefore use the OpenGL graphics API (see
 * main()).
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

    /// Camera rotation around the world Y axis, in degrees. 0 looks along -Z
    /// (camera on the +Z side of the model). Wrapped into (-360, 360).
    Q_PROPERTY(qreal cameraYaw READ cameraYaw WRITE setCameraYaw NOTIFY cameraYawChanged FINAL)

    /// Camera elevation above the horizontal plane, in degrees. Clamped to
    /// ±maxCameraPitch so the view never flips over the poles.
    Q_PROPERTY(
        qreal cameraPitch READ cameraPitch WRITE setCameraPitch NOTIFY cameraPitchChanged FINAL)

    /// Upper bound for |cameraPitch|, in degrees.
    Q_PROPERTY(qreal maxCameraPitch READ maxCameraPitch CONSTANT FINAL)

public:
    /**
     * @brief Constructs the view with a three-quarter camera angle from the
     *        front right, slightly above the model.
     */
    explicit SceneView(QQuickItem *parent = nullptr);

    /// Called by Qt Quick on the render thread.
    Renderer *createRenderer() const override;

    QUrl  source() const { return m_source; }
    void  setSource(const QUrl &source);
    qreal cameraYaw() const { return m_yawDeg; }
    void  setCameraYaw(qreal degrees);
    qreal cameraPitch() const { return m_pitchDeg; }
    void  setCameraPitch(qreal degrees);
    qreal maxCameraPitch() const;

signals:
    void sourceChanged();
    void cameraYawChanged();
    void cameraPitchChanged();

private:
    QUrl  m_source;
    qreal m_yawDeg   = 0.0;
    qreal m_pitchDeg = 0.0;
};

} // namespace EvH::SimFy
