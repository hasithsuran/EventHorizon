# ADR 0010: Logging with spdlog, one tagged logger per module

- **Status:** Accepted
- **Date:** 2026-12-02

## Context

The modules logged with Qt's `qDebug()`/`qWarning()`/`qCritical()`, with the
module name typed into every message (`"SimFy: ..."`). master-control-module
used `QLoggingCategory` instead. Output went to the terminal only, in Qt's
default format: no timestamp, no level, no file. When the compositor runs, it
forwards the terminal output of SimFy and master-control-module, so the three
modules' messages mix with nothing reliable to tell them apart. Nothing was
kept after the program exited, which makes problems in a simulation run hard
to look into afterwards.

The project needs:

- the same, readable log line in every module, with a time, a level and the
  module name;
- a log file per module next to the terminal output;
- the usual level set (trace, debug, info, warning, error, critical), changed
  at runtime;
- Qt's own messages in the same place.

## Decision

- Use **spdlog** (Debian 12 package `libspdlog-dev`, 1.10, built against the
  system fmt 9) in a shared static library, `EvH::Logging` (`libs/logging`).
- **One logger per module (process), named after the module.** The name is
  the tag on every line. A module creates it with
  `EvH::Log::Session session("<module>")` at the start of `main()`, and logs
  with the functions `Log::trace()` ... `Log::critical()`. They take an fmt
  format string, checked at compile time, and record the caller's file and line
  through `std::source_location`.
- **Two sinks:** colored terminal output on stderr (short lines), and a
  rotating file `<module>.log` in the XDG state directory (10 MiB × 5 files,
  full lines with date, pid/tid and source location). Warnings and above are
  flushed immediately.
- **Levels:** spdlog's six levels, compiled in, with a runtime default of
  `info` (`debug` in debug builds). `SPDLOG_LEVEL` overrides it, for all
  modules or one.
- **Qt bridge:** a Qt message handler sends Qt and QML messages to the module
  logger. Application code uses the `Log::` functions only.

Details are in `libs/logging/docs/architecture.md`.

## Consequences

- Every line from every module is tagged and timestamped, and each run leaves
  a log file per module behind (at most 50 MiB each).
- Code formats messages with fmt instead of printf/`qPrintable`. Format
  strings are checked at compile time, and Qt strings are passed directly.
- master-control-module loses its two Qt categories (`evh.mcm.can`,
  `evh.mcm.panel`). CAN messages carry a `CAN:` prefix instead. Per-frame CAN
  receive logging moved from debug to trace.
- A new dependency, added to the dev container.
- Logging is synchronous. That is enough for the current message volume;
  the async logger can be switched in inside `Session` without changing call
  sites.
- A module killed by a signal can lose up to 2 seconds of info-and-below
  lines from its file.

## Alternatives considered

- **Logging macros (`EVH_LOG_WARN(...)` around `SPDLOG_WARN`).** The usual
  way to capture `__FILE__`/`__LINE__`, and the first version of this library.
  Replaced by namespaced functions: they read like the rest of the code, obey
  namespaces and cannot clash with other macros, and C++20
  `std::source_location` gives them the call site too. The only thing lost is
  compiling levels out entirely, which was not used.
- **Other call styles.** Stream style (`LOG(WARNING) << "..." << x`, glog,
  AUTOSAR `ara::log`) splits the message into pieces and is slower; Qt's
  `QString(...).arg().arg()` is not checked at compile time and builds the
  string even when the level is off. Upper-case names (`EVH_LOG::WARN`) read
  as macros and collide with common ones (`DEBUG`, Windows' `ERROR`).
- **Qt logging only (`QLoggingCategory` + `qSetMessagePattern` + a custom
  file handler).** No new dependency, but file output, rotation and flushing
  would have to be written by hand, and printf-style messages are not checked
  at compile time.
- **Sub-loggers per part of a module (`SimFy.renderer`, `mcm.can`).** More
  precise filtering, but the requirement is a single module tag, and the
  modules are small. Can be added later inside `EvH::Logging`.
- **One shared log file for all modules.** spdlog file sinks are not safe
  across processes, and per-module files are easier to read. The terminal
  already shows the combined view.
- **Async logging.** Keeps slow disk writes off the calling thread, but
  messages still in the queue are lost on a crash. Not needed at the current
  volume.
- **glog / Boost.Log.** Heavier, and less natural with fmt-style formatting.
  spdlog was the requested and most widely used choice.
