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
class ShadowMap;
class GpuProfiler;
struct TerrainData;

/**
 * @class SceneRenderer
 * @brief Draws a SceneView's model into the item's framebuffer object.
 *
 * Created by SceneView::createRenderer() and only ever used on the scene
 * graph render thread with the OpenGL context current. In synchronize() it
 * picks up the item's loaded ModelData and camera angles; in render() it
 * uploads newly loaded model and terrain data, places the camera so the
 * model's bounding box fills the view, renders the sun's shadow map, and draws
 * the terrain under the model, then the model, then the dust haze. Until both
 * are ready it just clears.
 *
 * Shading (Shaders) is Blinn-Phong with a directional sun (direction from
 * SceneView's sun angles), a fill light fixed in world space and hemisphere
 * ambient.
 *
 * Sun shadows (ShadowMap): an orthographic depth map of the rover and terrain
 * fitted around the model, plus a dust layer holding the sunlight let through
 * by the dust puffs. The depth map is redrawn only when the model, terrain,
 * sun or shadow setting changes; the dust layer every frame while the dust is
 * on. The rover and terrain receive both layers, the dust only the depth map.
 *
 * Requires an OpenGL 3.3 core context (GLSL 330).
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
    void               renderShadowMap();
    void               bindShadows(QOpenGLShaderProgram &program);
    void               releaseShadows();
    Terrain::Placement terrainPlacement() const;
    void               updateCamera(const QSize &viewportSize);
    void               updateSun();

    bool                               m_glInitialized        = false;
    bool                               m_modelProgramReady    = false;
    bool                               m_terrainProgramReady  = false;
    bool                               m_dustProgramReady     = false;
    bool                               m_shadowProgramsReady  = false; ///< model + terrain casters
    bool                               m_dustShadowReady      = false; ///< dust caster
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
    QOpenGLShaderProgram               m_modelShadowProgram;
    QOpenGLShaderProgram               m_terrainShadowProgram;
    QOpenGLShaderProgram               m_dustShadowProgram;
    std::unique_ptr<ShadowMap>         m_shadowMap; ///< null if it could not be created
    std::unique_ptr<GpuProfiler>       m_profiler;  ///< null unless built with SIMFY_GPU_PROFILER
    bool m_shadowDepthValid = false; ///< depth layer matches the current casters and sun
    bool m_shadowDustDrawn  = false; ///< dust layer holds puffs (needs clearing when dust stops)

    // Camera state (copied from SceneView in synchronize())
    float m_yawDeg   = 0.0F;
    float m_pitchDeg = 0.0F;

    // Dust state (copied from SceneView in synchronize())
    bool  m_dustEnabled = true;
    float m_time        = 0.0F; ///< seconds

    // Sun state (copied from SceneView in synchronize())
    float m_sunAzimuthDeg   = 0.0F;
    float m_sunElevationDeg = 45.0F;
    bool  m_shadowsEnabled  = true;

    // Derived from the loaded model's bounds
    QVector3D m_target;
    float     m_groundY     = 0.0F; ///< the model's lowest point: terrain height 0
    float     m_sceneRadius = 1.0F;
    float     m_distance    = 1.0F;

    QVector3D  m_cameraPos;
    QMatrix4x4 m_view;
    QMatrix4x4 m_projection;

    // Derived from the sun angles and the model's bounds (updateSun())
    QVector3D  m_sunDir{0.0F, -1.0F, 0.0F}; ///< direction the sunlight travels
    QVector3D  m_sunPos;                    ///< shadow camera position
    QMatrix4x4 m_lightView;
    QMatrix4x4 m_lightProjection;
    QMatrix4x4 m_lightViewProj;
    float      m_shadowTexel = 0.0F; ///< world size of one shadow map texel
};

} // namespace EvH::SimFy::Rendering
