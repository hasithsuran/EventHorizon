// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

/**
 * @file SceneRenderer.h
 * @brief Render-thread half of SceneView: owns the GL resources and draws the scene.
 */

#pragma once
#include <QMatrix4x4>
#include <QOpenGLExtraFunctions>
#include <QOpenGLShaderProgram>
#include <QQuickFramebufferObject>
#include <QVector3D>
#include <memory>
#include <renderer/Terrain.h>

namespace EvH::SimFy::Rendering {

class Model;
struct ModelData;
class DustParticles;
struct TerrainData;

/**
 * @class SceneRenderer
 * @brief Draws a SceneView's model into the item's framebuffer object.
 *
 * Created by SceneView::createRenderer() and only ever used on the scene
 * graph render thread with the OpenGL context current. In synchronize() it
 * picks up the item's loaded ModelData and camera angles; in render() it
 * uploads newly loaded model and terrain data, places the camera so the
 * model's bounding box fills the view, and draws the terrain under the model,
 * then the model, then the dust haze. Until both are ready it just clears.
 *
 * Shading (Shaders) is Blinn-Phong with a key light, a fill light and
 * hemisphere ambient; lights are fixed in world space. Requires an OpenGL 3.3
 * core context (GLSL 330).
 */
class SceneRenderer : public QQuickFramebufferObject::Renderer, protected QOpenGLExtraFunctions
{
public:
    SceneRenderer();
    ~SceneRenderer() override;

protected:
    /// Creates a 4x multisampled FBO with depth; Qt Quick resolves it for display.
    QOpenGLFramebufferObject *createFramebufferObject(const QSize &size) override;
    void                      synchronize(QQuickFramebufferObject *item) override;
    void                      render() override;

private:
    void               initializeGl();
    void               uploadModel();
    void               drawTerrain();
    void               drawModel();
    void               drawDust();
    Terrain::Placement terrainPlacement() const;
    void               updateCamera(const QSize &viewportSize);

    bool                               m_glInitialized        = false;
    bool                               m_modelProgramReady    = false;
    bool                               m_terrainProgramReady  = false;
    bool                               m_dustProgramReady     = false;
    bool                               m_uploadPending        = false;
    bool                               m_terrainUploadPending = false;
    std::shared_ptr<const ModelData>   m_modelData;   ///< last data seen in synchronize()
    std::shared_ptr<const TerrainData> m_terrainData; ///< last data seen in synchronize()
    std::unique_ptr<Model>             m_model;
    std::unique_ptr<Terrain>           m_terrain;
    QOpenGLShaderProgram               m_modelProgram;
    QOpenGLShaderProgram               m_terrainProgram;
    QOpenGLShaderProgram               m_dustProgram;
    std::unique_ptr<DustParticles>     m_dust;

    // Camera state (copied from SceneView in synchronize())
    float m_yawDeg   = 0.0F;
    float m_pitchDeg = 0.0F;

    // Dust state (copied from SceneView in synchronize())
    bool  m_dustEnabled = true;
    float m_time        = 0.0F; ///< seconds

    // Derived from the loaded model's bounds
    QVector3D m_target;
    float     m_groundY     = 0.0F; ///< the model's lowest point: terrain height 0
    float     m_sceneRadius = 1.0F;
    float     m_distance    = 1.0F;

    QVector3D  m_cameraPos;
    QMatrix4x4 m_view;
    QMatrix4x4 m_projection;
};

} // namespace EvH::SimFy::Rendering
