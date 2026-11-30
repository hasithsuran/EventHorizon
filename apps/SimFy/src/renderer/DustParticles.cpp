// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

#include <renderer/DustParticles.h>

#include <cstdint>
#include <vector>

namespace EvH::SimFy::Rendering {

namespace {

/// Deterministic uniform [0, 1) sequence (xorshift32), so the dust is the same every launch.
class Random
{
public:
    explicit Random(std::uint32_t seed)
        : m_state(seed)
    { }

    float next()
    {
        m_state ^= m_state << 13;
        m_state ^= m_state >> 17;
        m_state ^= m_state << 5;
        return float(m_state & 0xFFFFFFU) / float(0x1000000);
    }

private:
    std::uint32_t m_state;
};

constexpr int kFloatsPerParticle = 8; // aSeed (vec4) + aMotion (vec4)

} // namespace

DustParticles::DustParticles() = default;

// Members release their GL objects; the owner must make the context current.
DustParticles::~DustParticles() = default;

void DustParticles::create()
{
    initializeOpenGLFunctions();

    // Quad as a triangle strip, corners in [-1, 1]^2
    const float quad[] = {-1.0F, -1.0F, 1.0F, -1.0F, -1.0F, 1.0F, 1.0F, 1.0F};

    std::vector<float> seeds;
    seeds.reserve(size_t(kCount) * kFloatsPerParticle);
    Random random(0x44555354U); // "DUST"
    for (int i = 0; i < kCount * kFloatsPerParticle; ++i) seeds.push_back(random.next());

    m_vao.create();
    m_vao.bind();

    m_quad.create();
    m_quad.bind();
    m_quad.allocate(quad, int(sizeof(quad)));
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), nullptr);

    // Per-instance attributes: advance once per particle, not per vertex
    m_seeds.create();
    m_seeds.bind();
    m_seeds.allocate(seeds.data(), int(seeds.size() * sizeof(float)));
    constexpr auto stride = GLsizei(kFloatsPerParticle * sizeof(float));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, stride, nullptr);
    glVertexAttribDivisor(1, 1);
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, stride,
                          reinterpret_cast<void *>(4 * sizeof(float)));
    glVertexAttribDivisor(2, 1);

    m_vao.release();
}

void DustParticles::draw()
{
    m_vao.bind();
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, kCount);
    m_vao.release();
}

} // namespace EvH::SimFy::Rendering
