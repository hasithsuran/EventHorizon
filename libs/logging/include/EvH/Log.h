// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

/**
 * @file Log.h
 * @brief EventHorizon logging: one spdlog logger per module, tagged with the
 *        module name, writing to the terminal and to a rotating log file.
 *
 * Usage:
 * @code
 * #include <EvH/Log.h>
 *
 * constexpr std::string_view APP_NAME = "SimFy"; // declared in the app's main.cpp
 *
 * int main(int argc, char *argv[])
 * {
 *     const EvH::Log::Session logSession(APP_NAME); // first line of main()
 *     QGuiApplication app(argc, argv);
 *     ...
 * }
 *
 * namespace EvH::SimFy {
 * void load() { Log::info("Loaded '{}' ({} meshes)", path, meshCount); } // anywhere in the module
 * }
 * @endcode
 *
 * Messages use fmt syntax (`{}` placeholders, checked at compile time) and
 * record the file and line they were written at. QString, QStringView and
 * QByteArray can be passed directly.
 */

#pragma once

#include <QByteArray>
#include <QString>
#include <QStringView>
#include <QtGlobal>
#include <source_location>
#include <spdlog/spdlog.h>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

/// @cond INTERNAL
// fmt support for Qt string types, so they can be passed to the log functions directly.
// QByteArray is formatted as UTF-8 text; use toHex() for binary data.
template <> struct fmt::formatter<QStringView> : fmt::formatter<std::string_view>
{
    template <typename FormatContext> auto format(QStringView text, FormatContext &ctx) const
    {
        const QByteArray utf8 = text.toUtf8();
        return fmt::formatter<std::string_view>::format(
            std::string_view(utf8.constData(), static_cast<std::size_t>(utf8.size())), ctx);
    }
};

template <> struct fmt::formatter<QString> : fmt::formatter<QStringView>
{
    template <typename FormatContext> auto format(const QString &text, FormatContext &ctx) const
    {
        return fmt::formatter<QStringView>::format(QStringView(text), ctx);
    }
};

template <> struct fmt::formatter<QByteArray> : fmt::formatter<std::string_view>
{
    template <typename FormatContext> auto format(const QByteArray &text, FormatContext &ctx) const
    {
        return fmt::formatter<std::string_view>::format(
            std::string_view(text.constData(), static_cast<std::size_t>(text.size())), ctx);
    }
};
/// @endcond

namespace EvH::Log {

/**
 * @class Session
 * @brief Sets up logging for one module (process) for as long as it exists.
 *
 * Create one at the very start of main(), before the Qt application object,
 * and keep it alive until main() returns. It:
 * - creates the module's logger, named (tagged) @p module, and makes it the
 *   default logger that trace() ... critical() write to;
 * - adds a colored terminal sink (stderr) and a rotating file sink,
 *   `<log dir>/<module>.log` (10 MiB, 5 files kept);
 * - sets the level: `info`, or `debug` in debug builds, overridable with the
 *   `SPDLOG_LEVEL` environment variable (e.g. `SPDLOG_LEVEL=debug` or
 *   `SPDLOG_LEVEL=SimFy=trace`);
 * - routes Qt's own messages (qDebug() ... qFatal(), QML console.log()) into
 *   the same logger, with their Qt category as a prefix.
 *
 * The log directory is `$EVH_LOG_DIR` if set, otherwise
 * `$XDG_STATE_HOME/EventHorizon/logs` (default
 * `~/.local/state/EventHorizon/logs`). If the file cannot be opened, the
 * module logs to the terminal only and says why.
 *
 * Warnings and above are flushed to the file immediately, everything else at
 * least every 2 seconds. The destructor flushes and shuts spdlog down, so do
 * not log after it has run (e.g. from static destructors).
 */
class Session
{
public:
    /// @param module  Module name used as the log tag and the log file name.
    explicit Session(std::string_view module);
    ~Session();

    Session(const Session &)            = delete;
    Session &operator=(const Session &) = delete;

    /// Path of the log file, or empty if the module logs to the terminal only.
    [[nodiscard]] const std::string &logFile() const { return m_logFile; }

private:
    std::string      m_module;
    std::string      m_logFile;
    QtMessageHandler m_previousQtHandler = nullptr;
};

/// @cond INTERNAL
namespace Detail {

/// A format string checked against its arguments at compile time, plus the
/// place it was written: the default argument is evaluated at the call site.
template <typename... Args> struct Format
{
    template <typename Text>
    consteval Format(const Text &text, std::source_location where = std::source_location::current())
        : text(text)
        , where(where)
    { }

    fmt::format_string<Args...> text;
    std::source_location        where;
};

/// The parameter type of the log functions; type_identity keeps Args deduced
/// from the arguments only, not from the format string.
template <typename... Args> using FormatFor = Format<std::type_identity_t<Args>...>;

template <typename... Args>
void write(spdlog::level::level_enum level, const FormatFor<Args...> &format, Args &&...args)
{
    spdlog::logger *logger = spdlog::default_logger_raw();
    if (!logger) return; // after the Session has shut spdlog down
    const spdlog::source_loc where{format.where.file_name(), static_cast<int>(format.where.line()),
                                   format.where.function_name()};
    logger->log(where, level, format.text, std::forward<Args>(args)...);
}

} // namespace Detail
/// @endcond

/// @name Log functions
/// Log a message to the module's logger, tagged with the module name and the
/// file and line of the call. The format string must be a literal; log a
/// runtime string with `Log::info("{}", text)`.
///
/// Levels, from most to least verbose:
/// - trace: very detailed flow, high volume, e.g. every CAN frame received.
/// - debug: information for developers diagnosing a problem.
/// - info: normal milestones: startup, connections, files loaded.
/// - warn: something unexpected that the module recovered from.
/// - error: an operation or feature failed; the module keeps running.
/// - critical: the module cannot continue.
/// @{
template <typename... Args> void trace(Detail::FormatFor<Args...> format, Args &&...args)
{
    Detail::write(spdlog::level::trace, format, std::forward<Args>(args)...);
}

template <typename... Args> void debug(Detail::FormatFor<Args...> format, Args &&...args)
{
    Detail::write(spdlog::level::debug, format, std::forward<Args>(args)...);
}

template <typename... Args> void info(Detail::FormatFor<Args...> format, Args &&...args)
{
    Detail::write(spdlog::level::info, format, std::forward<Args>(args)...);
}

template <typename... Args> void warn(Detail::FormatFor<Args...> format, Args &&...args)
{
    Detail::write(spdlog::level::warn, format, std::forward<Args>(args)...);
}

template <typename... Args> void error(Detail::FormatFor<Args...> format, Args &&...args)
{
    Detail::write(spdlog::level::err, format, std::forward<Args>(args)...);
}

template <typename... Args> void critical(Detail::FormatFor<Args...> format, Args &&...args)
{
    Detail::write(spdlog::level::critical, format, std::forward<Args>(args)...);
}
/// @}

} // namespace EvH::Log
