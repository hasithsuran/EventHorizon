// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

// Built only with the CMake option SIMFY_GPU_PROFILER=ON (see GpuProfiler.h)

#include <renderer/GpuProfiler.h>

#include <EvH/Log.h>

#include <QOpenGLContext>
#include <iterator>
#include <string>

namespace EvH::SimFy::Rendering {

namespace {

/// GL_TIME_ELAPSED (OpenGL 3.3 / ARB_timer_query); not in the OpenGL ES 3 headers
constexpr GLenum TIME_ELAPSED = 0x88BF;

constexpr qint64 REPORT_INTERVAL_MS = 1000;

constexpr std::array<const char *, GpuProfiler::PASS_COUNT> PASS_NAMES
    = {"shadow depth", "dust shadow", "terrain", "rover", "dust"};

} // namespace

GpuProfiler::Scope::Scope(GpuProfiler *profiler, Pass pass)
    : m_profiler(profiler)
{
    if (m_profiler) m_profiler->begin(pass);
}

GpuProfiler::Scope::~Scope()
{
    if (m_profiler) m_profiler->end();
}

GpuProfiler::GpuProfiler() = default;

// The owner destroys it on the render thread with the context current.
GpuProfiler::~GpuProfiler()
{
    if (!m_created) return;
    for (Slot &slot : m_slots) glDeleteQueries(PASS_COUNT, slot.queries.data());
}

bool GpuProfiler::create()
{
    const QOpenGLContext *context         = QOpenGLContext::currentContext();
    const bool            hasTimerQueries = context && !context->isOpenGLES()
                                 && (context->format().version() >= qMakePair(3, 3)
                                     || context->hasExtension("GL_ARB_timer_query"));
    if (!hasTimerQueries) {
        Log::warn("GPU profiler: this OpenGL context has no timer queries; GPU timing is off");
        return false;
    }

    initializeOpenGLFunctions();
    for (Slot &slot : m_slots) glGenQueries(PASS_COUNT, slot.queries.data());
    m_created = true;
    m_clock.start();
    Log::info("GPU profiler: logging GPU time per pass once per second");
    return true;
}

void GpuProfiler::beginFrame()
{
    m_slot = (m_slot + 1) % FRAME_LAG;
    collect(m_slots[size_t(m_slot)]);
    m_slots[size_t(m_slot)].used = true;

    const qint64 elapsedMs = m_clock.elapsed();
    if (elapsedMs < REPORT_INTERVAL_MS) return;
    report(elapsedMs);
    m_totalMs.fill(0.0);
    m_runs.fill(0);
    m_frames = 0;
    m_clock.restart();
}

void GpuProfiler::begin(Pass pass)
{
    Slot &slot = m_slots[size_t(m_slot)];
    glBeginQuery(TIME_ELAPSED, slot.queries[size_t(pass)]);
    slot.issued[size_t(pass)] = true;
}

void GpuProfiler::end()
{
    glEndQuery(TIME_ELAPSED);
}

void GpuProfiler::collect(Slot &slot)
{
    if (!slot.used) return;
    for (size_t i = 0; i < size_t(PASS_COUNT); ++i) {
        if (!slot.issued[i]) continue;
        // Nanoseconds; 32 bits hold passes up to ~4 s
        GLuint ns = 0;
        glGetQueryObjectuiv(slot.queries[i], GL_QUERY_RESULT, &ns);
        m_totalMs[i] += double(ns) / 1.0e6;
        ++m_runs[i];
        slot.issued[i] = false;
    }
    ++m_frames;
}

void GpuProfiler::report(qint64 elapsedMs)
{
    if (m_frames == 0) return;

    std::string line;
    auto        out     = std::back_inserter(line);
    double      totalMs = 0.0;
    for (size_t i = 0; i < size_t(PASS_COUNT); ++i) {
        const double perFrame = m_totalMs[i] / m_frames;
        totalMs += perFrame;
        fmt::format_to(out, ", {} {:.2f}", PASS_NAMES[i], perFrame);
        if (m_runs[i] != m_frames) fmt::format_to(out, " (ran {}x)", m_runs[i]);
    }
    Log::info("GPU ms/frame over {} frames, {:.1f} fps: total {:.2f}{}", m_frames,
              m_frames * 1000.0 / double(elapsedMs), totalMs, line);
}

} // namespace EvH::SimFy::Rendering
