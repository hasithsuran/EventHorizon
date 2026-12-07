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
 * @brief Render targets and lookup state for the sun's shadows.
 *
 * Two layers seen from the sun through the same orthographic box, each in its
 * own framebuffer:
 *
 * - **Depth** (kSize², DEPTH_COMPONENT24, hardware compare): nearest opaque
 *   caster, i.e. the rover and the terrain. Rendered by an opaque pass, which
 *   the owner repeats only when casters or the sun change.
 * - **Dust** (DUST_SIZE², R16F, cleared to 1): fraction of sunlight that gets
 *   through the dust puffs in front of the nearest opaque caster. Rendered each
 *   frame by a dust pass (puffs move): depth-tested without depth writes,
 *   multiplicatively blended (GL_ZERO, GL_ONE_MINUS_SRC_COLOR). Its depth
 *   buffer is a DUST_SIZE² copy of the depth layer, made once per opaque pass
 *   (endOpaquePass()).
 *
 * The dust layer is soft and receivers take a single bilinear sample of it, so
 * it is kept at a lower resolution than the depth layer: at 1024² the dust pass
 * fills 16× fewer texels than at 4096², and it runs every frame.
 *
 * Receivers sample both through the shared GLSL shadow chunk (see Shaders),
 * after bindTextures(). Texture units: 3 = depth, 4 = dust.
 *
 * @note All methods require a current OpenGL context.
 */
class ShadowMap : protected QOpenGLExtraFunctions
{
public:
    static constexpr int kSize      = 4096; ///< depth layer texels per side
    static constexpr int DUST_SIZE  = 1024; ///< dust layer texels per side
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

    /// Creates the textures and framebuffers. Returns false if either is incomplete.
    bool create();

    /**
     * @brief Binds the depth framebuffer and clears the depth layer for the casters.
     *
     * Depth test and writes on, slope-scaled polygon offset (against shadow
     * acne). Draw opaque casters, then call endOpaquePass().
     */
    void beginOpaquePass();

    /// Copies the depth layer into the dust pass's depth buffer and restores the GL state.
    /// The caller rebinds its framebuffer and viewport.
    void endOpaquePass();

    /**
     * @brief Binds the dust framebuffer, clears the dust layer to 1, sets up its blending.
     *
     * Draw the dust casters (or nothing, to just clear the layer), then call
     * endDustPass().
     */
    void beginDustPass();

    /// Restores the GL state changed by beginDustPass(). The caller rebinds its framebuffer and
    /// viewport.
    void endDustPass();

    /**
     * @brief Makes the shadows samplable by an (already bound) receiver program.
     *
     * Sets uShadowsEnabled, uShadowMap, uDustShadowMap, uLightViewProj and
     * uShadowTexel, and binds the layers to units 3 and 4. With
     * @p enabled false it only does bindDisabled(). Pair with releaseTextures().
     *
     * @param lightViewProj  World to the light's clip space (as drawn).
     * @param texelWorld     World size of one depth layer texel, for the normal offset.
     */
    void bindTextures(QOpenGLShaderProgram &program,
                      bool                  enabled,
                      const QMatrix4x4     &lightViewProj,
                      float                 texelWorld);
    void releaseTextures();

private:
    void restoreState();

    GLuint m_depthFbo  = 0; ///< depth layer only
    GLuint m_depthTex  = 0;
    GLuint m_dustFbo   = 0; ///< dust layer + its depth copy
    GLuint m_dustTex   = 0;
    GLuint m_dustDepth = 0; ///< renderbuffer: the depth layer at DUST_SIZE²
};

} // namespace EvH::SimFy::Rendering
