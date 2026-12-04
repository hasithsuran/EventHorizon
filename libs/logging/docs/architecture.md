# logging

<a href="../../html/index.html">&larr; Back to EventHorizon overview</a>

## Overview

`EvH::Logging` (`libs/logging`) is the logging library every EventHorizon
module links. It wraps [spdlog](https://github.com/gabime/spdlog). Each
module (process) gets one logger whose name is the module name, so every line
says where it came from. The logger writes to the terminal and to a rotating
log file. Qt's own messages are routed into the same logger.

The reasons for spdlog and this setup are in
<a href="../../html/md_docs_adr_0010_logging_with_spdlog.html">ADR 0010</a>.

## Usage

Link `EvH::Logging`, create a `EvH::Log::Session` as the first line of
`main()`, and log with `Log::trace()` ... `Log::critical()` anywhere in the
module:

```cpp
#include <EvH/Log.h>

namespace {
/// Application name: the tag on every log line and the log file name (<name>.log).
constexpr std::string_view APP_NAME = "SimFy";
} // namespace

int main(int argc, char *argv[])
{
    const EvH::Log::Session logSession(APP_NAME); // before the Qt application object
    QGuiApplication app(argc, argv);
    ...
}

namespace EvH::SimFy {               // all module code is inside EvH::, so Log:: is enough
void load()
{
    Log::info("Loaded '{}' ({} meshes)", path, meshCount);
    Log::warn("Could not load texture '{}'", filePath);
    Log::trace("RX  ID: 0x{:03X}  Data: {}", id, payload.toHex(' '));
}
}

EvH::Log::error("Client '{}' crashed", name); // outside namespace EvH
```

Messages use [fmt](https://fmt.dev) syntax (`{}`, `{:03X}`, ...), and the
format strings are checked at compile time: a wrong placeholder or argument
count does not build. The format string must therefore be a literal; log a
runtime string as `Log::info("{}", text)`. `QString`, `QStringView` and
`QByteArray` can be passed directly. `QByteArray` is printed as text, so
convert binary data with `toHex()` first.

The functions are ordinary functions, not macros. They record the caller's
file and line through C++20 `std::source_location`: the format string is
wrapped in a small type (`Log::Detail::Format`) whose constructor takes
`std::source_location::current()` as a default argument, which is evaluated
at the call site.

Each app declares its name once, as `APP_NAME` in its `main.cpp`:

| Module | Tag (`APP_NAME`) |
|---|---|
| SimFy | `SimFy` |
| master-control-module | `master-control-module` |
| master-control-service | `master-control-service` |
| compositor | `compositor` |

## Levels

| Function | Use for | Example |
|---|---|---|
| `Log::trace` | Very detailed flow, high volume | every CAN frame received |
| `Log::debug` | Information for diagnosing a problem | read request for an unknown register |
| `Log::info` | Normal milestones | started, CAN interface opened, client launched |
| `Log::warn` | Something unexpected that the module recovered from | a texture is missing, the model loads without it |
| `Log::error` | An operation or feature failed; the module keeps running | shader failed to build, CAN interface not found |
| `Log::critical` | The module cannot continue | |

The default level is `info` (`debug` in debug builds): messages below it are
dropped before they are formatted. Every level is compiled in, so the level
can be changed at runtime without rebuilding, through the standard spdlog
variable `SPDLOG_LEVEL`:

```bash
SPDLOG_LEVEL=debug ./build/apps/SimFy/SimFy        # this module
SPDLOG_LEVEL=master-control-module=trace ./build/apps/compositor/compositor
```

The compositor passes its environment on to the clients it launches, so a
level set for the compositor applies to all three modules. The
`<module>=<level>` form targets a single module.

## Output

Both sinks share the same tag and level, but use different line layouts.

**Terminal** (stderr, colored by level when stderr is a color terminal): time
only, and the source location only for warnings and above.

```
14:03:07.001 INFO     [SimFy] SimFy started (EventHorizon 0.1.0, pid 4711, log level info)
14:03:07.001 INFO     [SimFy] Log file: /home/user/.local/state/EventHorizon/logs/SimFy.log
14:03:07.420 WARNING  [SimFy] Could not load texture 'wheel.png'  (ModelData.cpp:108)
14:03:07.530 ERROR    [master-control-module] CAN interface not found (vcan0): No such device  (ControlPanel.cpp:47)
```

**File:** ISO 8601 local time with the UTC offset, process and thread id, and
the source location on every line. Thread ids tell SimFy's GUI, render and
loader threads apart.

```
2026-12-02T14:03:07.420+01:00 WARNING  [SimFy] [4711:4718] Could not load texture 'wheel.png'  (ModelData.cpp:108)
```

Line format: `<time> <LEVEL> [<module>] [<pid>:<tid>] <message>  (<file>:<line>)`.

## Log Files

- **Location:** `$EVH_LOG_DIR/<module>.log` if `EVH_LOG_DIR` is set,
  otherwise `$XDG_STATE_HOME/EventHorizon/logs/<module>.log` (by default
  `~/.local/state/EventHorizon/logs/`). XDG puts logs in the state directory.
  Each process writes its own file, because spdlog file sinks are not safe to
  share between processes.
- **Rotation:** at 10 MiB the file is renamed to `<module>.1.log` (older ones
  move to `.2` ... `.4`), and a new file is started. At most 5 files are kept
  per module.
- **Flushing:** warnings and above are written to the file immediately, so
  they survive a crash. Other messages are flushed at least every 2 seconds,
  and when the Session ends.
- **No file:** if the directory cannot be created or the file cannot be
  opened, the module logs to the terminal only and warns why at startup.

## Qt Messages

The Session installs a Qt message handler, so Qt's own warnings, any
remaining `qDebug()` ... `qFatal()`, and QML `console.log()` go to the same
sinks. Levels map as debug→DEBUG, info→INFO, warning→WARNING,
critical→ERROR, fatal→CRITICAL. Messages from a named Qt category keep it as a
prefix, for example `[qt.qpa.wayland] ...`. Before Qt aborts on a fatal
message, the log is flushed.

Qt drops the file and line of its messages in release builds, so those lines
have no source location.

## Threading

The sinks are the thread-safe (`_mt`) variants, and logging is synchronous.
Any thread can log, including SimFy's render thread and its thread-pool
loaders. Each message costs one formatted write per sink. That is fine at
the current volumes, but per-frame logging in the render loop should stay at
TRACE.

## Known Limitations

- When a module is killed by a signal (Ctrl+C, or the compositor closing its
  clients), the Session destructor does not run. Up to 2 seconds of
  INFO/DEBUG/TRACE lines can be missing from the file, and the
  `<module> stopped` line is not written. Warnings and errors are always
  written immediately.
- Do not log after the Session is destroyed (for example from static
  destructors): spdlog has been shut down by then.
- One logger per module: there are no sub-tags for parts of a module (such as
  SimFy's renderer). Where it helps, the message names the part (`CAN: ...`).
- The compositor forwards its clients' terminal output to its own, so the
  three modules' lines interleave there. The tag tells them apart; each log
  file holds one module only.
