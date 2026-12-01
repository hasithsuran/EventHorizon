// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

/**
 * @file ShadowMap.h
 * @brief The sun's shadow map: opaque depth plus a dust transmittance layer.
 */

#pragma once
#include <QMatrix4x4>
#include <QOpenGLExtraFunctions>

class QOpenGLShaderProgram;

namespace EvH::SimFy::Rendering {

/**
 * @class ShadowMap
 * @brief Render target and lookup state for the sun's shadows.
 *
 * One kSize^2 framebuffer seen from the sun (orthographic) with two layers:
 *
 * - **Depth** (DEPTH_COMPONENT24, hardware compare): nearest opaque caster,
 *   i.e. the rover and the terrain. Rendered by an opaque pass, which the
 *   owner repeats only when casters or the sun change.
 * - **Dust** (R16F, cleared to 1): fraction of sunlight that gets through the
 *   dust puffs in front of the nearest opaque caster. Rendered each frame by a
 *   dust pass (puffs move): depth-tested against the depth layer without depth
 *   writes, multiplicatively blended (GL_ZERO, GL_ONE_MINUS_SRC_COLOR).
 *
 * Receivers sample both through the shared GLSL shadow chunk (see Shaders),
 * after bindTextures(). Texture units: 3 = depth, 4 = dust.
 *
 * @note All methods require a current OpenGL context.
 */
class ShadowMap : protected QOpenGLExtraFunctions
{
public:
    static constexpr int kSize      = 4096; ///< texels per side
    static constexpr int kDepthUnit = 3;    ///< texture unit of the depth layer
    static constexpr int kDustUnit  = 4;    ///< texture unit of the dust layer

    /**
     * @brief Points a receiver's shadow samplers at their units and disables shadows.
     *
     * For when no ShadowMap exists: a sampler2DShadow left on unit 0 next to a
     * sampler2D there would make every draw fail, even with shadows off.
     */
    static void bindDisabled(QOpenGLShaderProgram &program);

    ShadowMap();
    ~ShadowMap();

    ShadowMap(const ShadowMap &)            = delete;
    ShadowMap &operator=(const ShadowMap &) = delete;

    /// Creates the textures and framebuffer. Returns false if it is incomplete.
    bool create();

    /**
     * @brief Binds the framebuffer and clears both layers for the casters.
     *
     * Color writes off, depth test and writes on, slope-scaled polygon offset
     * (against shadow acne). Draw opaque casters, then call end().
     */
    void beginOpaquePass();

    /**
     * @brief Binds the framebuffer, clears the dust layer to 1, sets up its blending.
     *
     * Draw the dust casters (or nothing, to just clear the layer), then call end().
     */
    void beginDustPass();

    /// Restores the GL state changed by the begin calls. The caller rebinds its framebuffer and
    /// viewport.
    void end();

    /**
     * @brief Makes the shadows samplable by an (already bound) receiver program.
     *
     * Sets uShadowsEnabled, uShadowMap, uDustShadowMap, uLightViewProj and
     * uShadowTexel, and binds the layers to units 3 and 4. With
     * @p enabled false it only does bindDisabled(). Pair with releaseTextures().
     *
     * @param lightViewProj  World to the light's clip space (as drawn).
     * @param texelWorld     World size of one texel, for the normal offset.
     */
    void bindTextures(QOpenGLShaderProgram &program,
                      bool                  enabled,
                      const QMatrix4x4     &lightViewProj,
                      float                 texelWorld);
    void releaseTextures();

private:
    GLuint m_fbo      = 0;
    GLuint m_depthTex = 0;
    GLuint m_dustTex  = 0;
};

} // namespace EvH::SimFy::Rendering
