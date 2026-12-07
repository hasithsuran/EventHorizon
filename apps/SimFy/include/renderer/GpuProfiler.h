// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

/**
 * @file GpuProfiler.h
 * @brief Optional GPU timing of SceneRenderer's passes, logged once per second.
 *
 * Compiled in only with the CMake option `SIMFY_GPU_PROFILER=ON`, which
 * defines `SIMFY_GPU_PROFILER`. Otherwise GpuProfiler is an empty inline
 * stand-in, so its calls in SceneRenderer compile to nothing.
 */

#pragma once

namespace EvH::SimFy::Rendering {

/// Render passes the GPU profiler times, in drawing order
enum class GpuPass { ShadowDepth, ShadowDust, Terrain, Model, Dust };

} // namespace EvH::SimFy::Rendering

#ifdef SIMFY_GPU_PROFILER

#include <QElapsedTimer>
#include <QOpenGLExtraFunctions>
#include <array>

namespace EvH::SimFy::Rendering {

/**
 * @class GpuProfiler
 * @brief Measures how long the GPU spends in each render pass.
 *
 * Each pass is wrapped in a `GL_TIME_ELAPSED` query (OpenGL 3.3 or
 * ARB_timer_query). A frame's queries are read FRAME_LAG frames later, when
 * the GPU has long finished them, so measuring does not stall the pipeline.
 * Once per second the averages are logged at info level: per frame for each
 * pass, plus how many frames ran the pass when not all did (the shadow depth
 * pass runs only when the sun or the casters change).
 *
 * Use one Scope per pass; passes must not overlap (timer queries cannot nest).
 *
 * @note All methods require a current OpenGL context.
 */
class GpuProfiler : protected QOpenGLExtraFunctions
{
public:
    using Pass = GpuPass;

    /// This build measures (see the file description)
    static constexpr bool ENABLED    = true;
    static constexpr int  PASS_COUNT = 5;

    /// Times one pass for its lifetime; does nothing with a null profiler.
    class Scope
    {
    public:
        Scope(GpuProfiler *profiler, Pass pass);
        ~Scope();

        Scope(const Scope &)            = delete;
        Scope &operator=(const Scope &) = delete;

    private:
        GpuProfiler *m_profiler;
    };

    GpuProfiler();
    ~GpuProfiler();

    GpuProfiler(const GpuProfiler &)            = delete;
    GpuProfiler &operator=(const GpuProfiler &) = delete;

    /// Creates the queries. Returns false, and logs why, if the context has no timer queries.
    bool create();

    /// Starts a frame: reads back the frame that last used this slot and logs once per second.
    void beginFrame();

private:
    /// Queries far enough back that the GPU has finished them when they are read
    static constexpr int FRAME_LAG = 4;

    struct Slot
    {
        std::array<GLuint, PASS_COUNT> queries{};
        std::array<bool, PASS_COUNT>   issued{}; ///< pass ran in this slot's frame
        bool                           used = false;
    };

    void begin(Pass pass);
    void end();
    void collect(Slot &slot);
    void report(qint64 elapsedMs);

    bool                           m_created = false;
    std::array<Slot, FRAME_LAG>    m_slots;
    int                            m_slot = 0;
    std::array<double, PASS_COUNT> m_totalMs{}; ///< GPU time per pass since the last report
    std::array<int, PASS_COUNT>    m_runs{};    ///< frames that ran each pass since the last report
    int                            m_frames = 0;
    QElapsedTimer                  m_clock;
};

} // namespace EvH::SimFy::Rendering

#else // !SIMFY_GPU_PROFILER

namespace EvH::SimFy::Rendering {

/// Stand-in for builds without the GPU profiler: never created, all calls are empty.
class GpuProfiler
{
public:
    using Pass = GpuPass;

    static constexpr bool ENABLED = false;

    class Scope
    {
    public:
        Scope(GpuProfiler * /*profiler*/, Pass /*pass*/) { }
    };

    bool create() { return false; }
    void beginFrame() { }
};

} // namespace EvH::SimFy::Rendering

#endif // SIMFY_GPU_PROFILER
