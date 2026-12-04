// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

/**
 * @file main.cpp
 * @brief master-control-service entry point.
 *
 * Runs the master control unit headless: the register map and the subsystem
 * monitor on the CAN bus, and its IPC interface. Started in the background by
 * scripts/services.sh.
 */

#include <EvH/Log.h>
#include <MasterControl/Api.h>
#include <MasterControlService.h>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QSocketNotifier>
#include <csignal>
#include <cstdlib>
#include <fcntl.h>
#include <unistd.h>

namespace {

/// Application name: the tag on every log line and the log file name (<name>.log).
constexpr std::string_view APP_NAME = EvH::MasterControl::Api::SERVICE_NAME;

/// Self-pipe: the signal handler may only do async-signal-safe things, so it
/// writes one byte, and the event loop does the actual work when it reads it.
int g_signalPipe[2] = {-1, -1};

void onSignal(int /*signal*/)
{
    const char                     byte    = 1;
    [[maybe_unused]] const ssize_t written = ::write(g_signalPipe[1], &byte, 1);
}

/// On SIGTERM (scripts/services.sh stop) and SIGINT (Ctrl+C), leave the event
/// loop so the service shuts down cleanly and the log is flushed.
void quitOnTerminationSignals(QCoreApplication &app)
{
    if (::pipe2(g_signalPipe, O_CLOEXEC | O_NONBLOCK) != 0) {
        EvH::Log::warn("Cannot create the signal pipe; SIGTERM will not stop the service cleanly");
        return;
    }
    auto *notifier = new QSocketNotifier(g_signalPipe[0], QSocketNotifier::Read, &app);
    QObject::connect(notifier, &QSocketNotifier::activated, &app, [] {
        EvH::Log::info("Stopping on signal");
        QCoreApplication::quit();
    });

    struct sigaction action
    { };
    action.sa_handler = onSignal;
    sigemptyset(&action.sa_mask);
    action.sa_flags = SA_RESTART;
    sigaction(SIGTERM, &action, nullptr);
    sigaction(SIGINT, &action, nullptr);
}

} // namespace

/**
 * @brief Application entry point.
 *
 * Options:
 * - @c --can-interface @e name: SocketCAN interface to use (default: vcan0)
 *
 * @return EXIT_FAILURE if the IPC endpoints cannot be bound (e.g. the service
 *         is already running), otherwise the event loop's exit code.
 */
int main(int argc, char *argv[])
{
    // First, so Qt's startup messages are logged too; lives until main() returns
    const EvH::Log::Session logSession(APP_NAME);

    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QString::fromUtf8(APP_NAME.data(), APP_NAME.size()));
    QCoreApplication::setApplicationVersion(QStringLiteral(EVENTHORIZON_VERSION));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("EventHorizon master control ECU service"));
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption canOption(
        QStringLiteral("can-interface"),
        QStringLiteral("SocketCAN interface to use (default: vcan0)."), QStringLiteral("name"),
        QStringLiteral("vcan0"));
    parser.addOption(canOption);
    parser.process(app);

    EvH::MasterControl::MasterControlService service(parser.value(canOption));
    if (!service.start()) return EXIT_FAILURE;

    quitOnTerminationSignals(app);

    return QCoreApplication::exec();
}
