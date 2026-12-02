// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

#include <EvH/Log.h>

#include <spdlog/cfg/env.h>
#include <spdlog/details/os.h>
#include <spdlog/pattern_formatter.h>
#include <spdlog/sinks/rotating_file_sink.h>
#include <spdlog/sinks/stdout_color_sinks.h>

#include <array>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <iterator>
#include <memory>
#include <vector>

namespace EvH::Log {

namespace {

constexpr std::size_t MAX_FILE_SIZE  = 10 * 1024 * 1024; // bytes per file before rotating
constexpr std::size_t MAX_FILES      = 5;                // <module>.log + .1.log ... .4.log
constexpr auto        FLUSH_INTERVAL = std::chrono::seconds(2);

#ifdef NDEBUG
constexpr auto DEFAULT_LEVEL = spdlog::level::info;
#else
constexpr auto DEFAULT_LEVEL = spdlog::level::debug;
#endif

// Terminal: short and readable, source location only for warnings and above.
//   14:03:07.123 INFO     [SimFy] Loaded 'space_rover.glb'
//   14:03:07.125 WARNING  [SimFy] Could not load texture 'x.png'  (ModelData.cpp:102)
constexpr const char *CONSOLE_PATTERN = "%H:%M:%S.%e %^%*%$ [%n] %v%&";
// File: ISO 8601 local time with UTC offset, process and thread id, always the source location.
//   2026-12-02T14:03:07.123+01:00 INFO     [SimFy] [4711:4712] Loaded 'space_rover.glb'
//   (SceneView.cpp:96)
constexpr const char *FILE_PATTERN = "%Y-%m-%dT%H:%M:%S.%e%z %* [%n] [%P:%t] %v%&";

// %* : the level in capitals, padded to 8 columns so messages line up
class LevelFlag : public spdlog::custom_flag_formatter
{
public:
    void format(const spdlog::details::log_msg &msg,
                const std::tm &,
                spdlog::memory_buf_t &dest) override
    {
        static constexpr std::array<std::string_view, 7> LEVEL_NAMES
            = {"TRACE   ", "DEBUG   ", "INFO    ", "WARNING ", "ERROR   ", "CRITICAL", "OFF     "};
        const std::string_view name = LEVEL_NAMES.at(static_cast<std::size_t>(msg.level));
        dest.append(name.data(), name.data() + name.size());
    }

    [[nodiscard]] std::unique_ptr<custom_flag_formatter> clone() const override
    {
        return std::make_unique<LevelFlag>();
    }
};

// %& : "  (file.cpp:42)" for messages at or above minLevel that carry a source location
class SourceFlag : public spdlog::custom_flag_formatter
{
public:
    explicit SourceFlag(spdlog::level::level_enum minLevel)
        : m_minLevel(minLevel)
    { }

    void format(const spdlog::details::log_msg &msg,
                const std::tm &,
                spdlog::memory_buf_t &dest) override
    {
        if (msg.source.empty() || msg.level < m_minLevel) return;
        std::string_view file = msg.source.filename;
        if (const auto slash = file.find_last_of('/'); slash != std::string_view::npos)
            file.remove_prefix(slash + 1);
        fmt::format_to(std::back_inserter(dest), "  ({}:{})", file, msg.source.line);
    }

    [[nodiscard]] std::unique_ptr<custom_flag_formatter> clone() const override
    {
        return std::make_unique<SourceFlag>(m_minLevel);
    }

private:
    spdlog::level::level_enum m_minLevel;
};

std::unique_ptr<spdlog::formatter> makeFormatter(const char               *pattern,
                                                 spdlog::level::level_enum sourceMinLevel)
{
    auto formatter = std::make_unique<spdlog::pattern_formatter>();
    formatter->add_flag<LevelFlag>('*').add_flag<SourceFlag>('&', sourceMinLevel);
    formatter->set_pattern(pattern);
    return formatter;
}

std::string environment(const char *name)
{
    const char *value = std::getenv(name);
    return value ? std::string(value) : std::string();
}

// $EVH_LOG_DIR, else $XDG_STATE_HOME/EventHorizon/logs (XDG: logs are state data)
std::filesystem::path logDirectory()
{
    if (auto dir = environment("EVH_LOG_DIR"); !dir.empty()) return dir;

    std::filesystem::path state = environment("XDG_STATE_HOME");
    if (state.empty() || state.is_relative()) {
        const std::string home = environment("HOME");
        if (home.empty()) throw std::runtime_error("neither EVH_LOG_DIR nor HOME is set");
        state = std::filesystem::path(home) / ".local" / "state";
    }
    return state / "EventHorizon" / "logs";
}

spdlog::level::level_enum toSpdlog(QtMsgType type)
{
    switch (type) {
    case QtDebugMsg:
        return spdlog::level::debug;
    case QtInfoMsg:
        return spdlog::level::info;
    case QtWarningMsg:
        return spdlog::level::warn;
    case QtCriticalMsg:
        return spdlog::level::err;
    case QtFatalMsg:
        return spdlog::level::critical;
    }
    return spdlog::level::info;
}

// Qt's messages (its own warnings, qDebug() etc., QML console.log()) into the module's logger
void qtMessageHandler(QtMsgType type, const QMessageLogContext &context, const QString &message)
{
    spdlog::logger *logger = spdlog::default_logger_raw();
    if (!logger) return;

    const spdlog::level::level_enum level = toSpdlog(type);
    if (logger->should_log(level)) {
        spdlog::source_loc where;
        if (context.file) where = {context.file, context.line, context.function};

        QByteArray text = message.toUtf8();
        while (text.endsWith('\n')) text.chop(1);

        // "default" is the category of plain qDebug()/qWarning(): no prefix needed
        if (context.category && std::strcmp(context.category, "default") != 0)
            logger->log(where, level, "[{}] {}", context.category, text);
        else
            logger->log(where, level, std::string_view(text.constData(), text.size()));
    }

    // Qt aborts right after a fatal message: get it onto the disk first
    if (type == QtFatalMsg) logger->flush();
}

} // namespace

Session::Session(std::string_view module)
    : m_module(module)
{
    std::vector<spdlog::sink_ptr> sinks;

    auto console = std::make_shared<spdlog::sinks::stderr_color_sink_mt>();
    console->set_formatter(makeFormatter(CONSOLE_PATTERN, spdlog::level::warn));
    sinks.push_back(std::move(console));

    std::string fileError;
    try {
        const std::filesystem::path dir = logDirectory();
        std::filesystem::create_directories(dir);
        const std::string path = (dir / (m_module + ".log")).string();
        auto file = std::make_shared<spdlog::sinks::rotating_file_sink_mt>(path, MAX_FILE_SIZE,
                                                                           MAX_FILES);
        file->set_formatter(makeFormatter(FILE_PATTERN, spdlog::level::trace));
        sinks.push_back(std::move(file));
        m_logFile = path;
    } catch (const std::exception &e) {
        fileError = e.what();
    }

    auto logger = std::make_shared<spdlog::logger>(m_module, sinks.begin(), sinks.end());
    logger->set_level(DEFAULT_LEVEL);
    logger->flush_on(spdlog::level::warn);
    spdlog::set_default_logger(logger); // also registers it under the module name
    spdlog::cfg::load_env_levels();     // SPDLOG_LEVEL overrides the default level
    spdlog::flush_every(FLUSH_INTERVAL);

    m_previousQtHandler = qInstallMessageHandler(qtMessageHandler);

    info("{} started (EventHorizon {}, pid {}, log level {})", m_module, EVENTHORIZON_VERSION,
         spdlog::details::os::pid(), spdlog::level::to_string_view(logger->level()));
    if (m_logFile.empty())
        warn("Logging to the terminal only; cannot open log file: {}", fileError);
    else
        info("Log file: {}", m_logFile);
}

Session::~Session()
{
    info("{} stopped", m_module);
    qInstallMessageHandler(m_previousQtHandler);
    spdlog::shutdown(); // flushes and stops the periodic flusher
}

} // namespace EvH::Log
