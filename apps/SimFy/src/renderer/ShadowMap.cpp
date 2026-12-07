// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

#include <renderer/ShadowMap.h>

#include <EvH/Log.h>

#include <QOpenGLShaderProgram>

namespace EvH::SimFy::Rendering {

ShadowMap::ShadowMap() = default;

// The owner destroys it on the render thread with the context current.
ShadowMap::~ShadowMap()
{
    if (m_depthFbo) glDeleteFramebuffers(1, &m_depthFbo);
    if (m_dustFbo) glDeleteFramebuffers(1, &m_dustFbo);
    if (m_depthTex) glDeleteTextures(1, &m_depthTex);
    if (m_dustTex) glDeleteTextures(1, &m_dustTex);
    if (m_dustDepth) glDeleteRenderbuffers(1, &m_dustDepth);
}

bool ShadowMap::create()
{
    initializeOpenGLFunctions();

    // Depth with hardware compare: texture() on a sampler2DShadow returns the
    // bilinearly filtered lit fraction of the four nearest texels
    glGenTextures(1, &m_depthTex);
    glBindTexture(GL_TEXTURE_2D, m_depthTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, kSize, kSize, 0, GL_DEPTH_COMPONENT,
                 GL_UNSIGNED_INT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);

    // Dust transmittance: half float, since thousands of faint puffs multiply
    // into it (8-bit would round small opacities away)
    glGenTextures(1, &m_dustTex);
    glBindTexture(GL_TEXTURE_2D, m_dustTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R16F, DUST_SIZE, DUST_SIZE, 0, GL_RED, GL_HALF_FLOAT,
                 nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);

    // The dust pass's depth test: the depth layer copied down to DUST_SIZE²
    // (same format, so it can be blitted)
    glGenRenderbuffers(1, &m_dustDepth);
    glBindRenderbuffer(GL_RENDERBUFFER, m_dustDepth);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, DUST_SIZE, DUST_SIZE);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);

    GLint previousFbo = 0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &previousFbo);

    // Depth only: no color buffer to draw into or read from
    glGenFramebuffers(1, &m_depthFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, m_depthFbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, m_depthTex, 0);
    const GLenum noColor = GL_NONE;
    glDrawBuffers(1, &noColor);
    glReadBuffer(GL_NONE);
    const bool depthComplete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;

    glGenFramebuffers(1, &m_dustFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, m_dustFbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_dustTex, 0);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, m_dustDepth);
    const bool dustComplete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    if (dustComplete) {
        // No puffs and no casters yet: all sunlight gets through
        glClearColor(1.0F, 1.0F, 1.0F, 1.0F);
        glClearDepth(1.0);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, GLuint(previousFbo));

    if (!depthComplete || !dustComplete)
        Log::error("Shadow map framebuffer is incomplete (depth {}, dust {}); shadows disabled",
                   depthComplete ? "ok" : "incomplete", dustComplete ? "ok" : "incomplete");
    return depthComplete && dustComplete;
}

void ShadowMap::beginOpaquePass()
{
    glBindFramebuffer(GL_FRAMEBUFFER, m_depthFbo);
    glViewport(0, 0, kSize, kSize);
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);
    glClearDepth(1.0);
    glClear(GL_DEPTH_BUFFER_BIT);

    // Both faces cast (the terrain is open, the rover may be too); push the
    // stored depth back along the slope against self-shadowing acne
    glDisable(GL_CULL_FACE);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(2.0F, 4.0F);
}

void ShadowMap::endOpaquePass()
{
    // Nearest sample per DUST_SIZE² texel (depth cannot be filtered). Only
    // decides which puffs lie behind a caster, and the dust shadow is soft.
    glBindFramebuffer(GL_READ_FRAMEBUFFER, m_depthFbo);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, m_dustFbo);
    glBlitFramebuffer(0, 0, kSize, kSize, 0, 0, DUST_SIZE, DUST_SIZE, GL_DEPTH_BUFFER_BIT,
                      GL_NEAREST);
    restoreState();
}

void ShadowMap::beginDustPass()
{
    glBindFramebuffer(GL_FRAMEBUFFER, m_dustFbo);
    glViewport(0, 0, DUST_SIZE, DUST_SIZE);
    glClearColor(1.0F, 1.0F, 1.0F, 1.0F);
    glClear(GL_COLOR_BUFFER_BIT);

    // Only puffs in front of the nearest opaque caster block light it receives
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ZERO, GL_ONE_MINUS_SRC_COLOR); // dst *= 1 - opacity
}

void ShadowMap::endDustPass()
{
    restoreState();
}

void ShadowMap::restoreState()
{
    glDisable(GL_POLYGON_OFFSET_FILL);
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
}

void ShadowMap::bindDisabled(QOpenGLShaderProgram &program)
{
    program.setUniformValue("uShadowsEnabled", false);
    program.setUniformValue("uShadowMap", kDepthUnit);
    program.setUniformValue("uDustShadowMap", kDustUnit);
}

void ShadowMap::bindTextures(QOpenGLShaderProgram &program,
                             bool                  enabled,
                             const QMatrix4x4     &lightViewProj,
                             float                 texelWorld)
{
    // Samplers always point at their own units: a sampler2DShadow and a
    // sampler2D must never share one, even when unused
    bindDisabled(program);
    if (!enabled) return;

    program.setUniformValue("uShadowsEnabled", true);
    program.setUniformValue("uLightViewProj", lightViewProj);
    program.setUniformValue("uShadowTexel", texelWorld);
    glActiveTexture(GL_TEXTURE0 + kDepthUnit);
    glBindTexture(GL_TEXTURE_2D, m_depthTex);
    glActiveTexture(GL_TEXTURE0 + kDustUnit);
    glBindTexture(GL_TEXTURE_2D, m_dustTex);
    glActiveTexture(GL_TEXTURE0);
}

void ShadowMap::releaseTextures()
{
    glActiveTexture(GL_TEXTURE0 + kDustUnit);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0 + kDepthUnit);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0);
}

} // namespace EvH::SimFy::Rendering
