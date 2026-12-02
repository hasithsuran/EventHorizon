// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

/**
 * @file main.cpp
 * @brief EventHorizon compositor entry point.
 *
 * Starts a nested Wayland compositor (a window on the current X11/Wayland
 * desktop) and launches master-control-module and SimFy as its clients,
 * tiled side by side in the Simulation view. The window opens on the home
 * screen (new project / recent projects).
 * TODO: More individual apps to be added later so the tiling could change in the future.
 */

#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QScreen>
#include <QStandardPaths>
#include <string_view>
#include <unistd.h>

#include <AppLauncher.h>
#include <EvH/Log.h>
#include <ProjectManager.h>

namespace {

/// Application name: the tag on every log line and the log file name (<name>.log).
constexpr std::string_view APP_NAME = "compositor";

/// Wayland socket the compositor listens on; clients receive it via WAYLAND_DISPLAY.
constexpr auto kSocketName = "eventhorizon-wayland-0";

/**
 * Makes the Adwaita icon theme (the navigation bar's placeholder icons)
 * available. Without a desktop environment (dev container, offscreen) Qt has
 * no icon theme and only searches ":/icons", so add the standard XDG icon
 * directories (e.g. /usr/share/icons) and select the theme explicitly.
 */
void setupIconTheme()
{
    QStringList       paths = QIcon::themeSearchPaths();
    const QStringList xdgIconDirs
        = QStandardPaths::locateAll(QStandardPaths::GenericDataLocation, QStringLiteral("icons"),
                                    QStandardPaths::LocateDirectory);
    for (const QString &dir : xdgIconDirs)
        if (!paths.contains(dir)) paths << dir;
    QIcon::setThemeSearchPaths(paths);
    QIcon::setThemeName(QStringLiteral("Adwaita"));
}

/// Wayland sockets live in XDG_RUNTIME_DIR, which containers often leave unset.
void ensureRuntimeDir()
{
    if (qEnvironmentVariableIsSet("XDG_RUNTIME_DIR")) return;

    const QString dir = QDir::tempPath() + "/eventhorizon-runtime-" + QString::number(getuid());
    QDir().mkpath(dir);
    QFile::setPermissions(dir, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    qputenv("XDG_RUNTIME_DIR", dir.toLocal8Bit());
}

} // namespace

/**
 * @brief Application entry point.
 *
 * Loads the QML compositor scene, which creates the Wayland socket, then
 * launches the client applications against that socket.
 *
 * @param argc  Argument count passed from the OS.
 * @param argv  Argument vector passed from the OS.
 * @return      Exit code returned by QGuiApplication::exec().
 */
int main(int argc, char *argv[])
{
    // First, so Qt's startup messages are logged too; lives until main() returns
    const EvH::Log::Session logSession(APP_NAME);

    ensureRuntimeDir();

    QGuiApplication app(argc, argv);
    // QSettings location (recent projects): ~/.config/EventHorizon/compositor.conf on Linux
    QCoreApplication::setOrganizationName(QStringLiteral("EventHorizon"));

    setupIconTheme();
    // Qt Quick Controls in the compositor's own UI (dialogs, text fields, ...)
    QQuickStyle::setStyle(QStringLiteral("Material"));

    ProjectManager projectManager(ProjectManager::defaultProjectsRoot());

    // Scale of the desktop the compositor window lives on (Xft.dpi,
    // QT_SCALE_FACTOR, ...). Clients render at this scale, and the QML scene
    // uses it to send window sizes in device pixels.
    const qreal scaleFactor = app.primaryScreen()->devicePixelRatio();

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("compositorSocket", QString(kSocketName));
    engine.rootContext()->setContextProperty("clientScaleFactor", scaleFactor);
    engine.rootContext()->setContextProperty("projectManager", &projectManager);
    engine.load(QUrl(QStringLiteral("qrc:/qml/main.qml")));
    if (engine.rootObjects().isEmpty()) return 1;

    AppLauncher launcher(kSocketName, scaleFactor);

#ifndef EVENTHORIZON_MCM_EXECUTABLE
    static_assert(false, "EVENTHORIZON_MCM_EXECUTABLE not defined — Please check "
                         "compile definitions in CMakeLists.txt");
#endif

    launcher.launch(EVENTHORIZON_MCM_EXECUTABLE);
#ifndef EVENTHORIZON_SIMFY_EXECUTABLE
    static_assert(false, "EVENTHORIZON_SIMFY_EXECUTABLE not defined — Please check "
                         "compile definitions in CMakeLists.txt");
#endif

    launcher.launch(EVENTHORIZON_SIMFY_EXECUTABLE);

    return app.exec();
}
