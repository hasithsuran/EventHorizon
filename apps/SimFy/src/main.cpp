// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

/**
 * @file main.cpp
 * @brief SimFy application entry point.
 *
 * Forces Qt Quick onto an OpenGL 3.3 core context and loads the QML scene window.
 */

#include <EvH/Log.h>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QSurfaceFormat>
#include <QUrl>
#include <cstdlib>
#include <string_view>

namespace {

/// Application name: the tag on every log line and the log file name (<name>.log).
constexpr std::string_view APP_NAME = "SimFy";

} // namespace

/**
 * @brief Application entry point.
 *
 * SceneView renders with raw OpenGL, so Qt Quick must use the OpenGL graphics
 * API (not Vulkan/Metal/D3D) with a context that supports GLSL 330. Both are
 * set before the application object exists. The window then renders
 * @c assets/space_rover.glb located next to the executable.
 *
 * @note Do not set an organization domain or desktop file name: Qt derives the
 *       Wayland app_id from them, and the compositor tiles this window by the
 *       app_id "SimFy" (the executable name).
 *
 * @param argc  Argument count passed from the OS.
 * @param argv  Argument vector passed from the OS.
 * @return      Exit code returned by QGuiApplication::exec().
 */
int main(int argc, char *argv[])
{
    // First, so Qt's startup messages are logged too; lives until main() returns
    const EvH::Log::Session logSession(APP_NAME);

    QSurfaceFormat format;
    format.setRenderableType(QSurfaceFormat::OpenGL);
    format.setVersion(3, 3);
    format.setProfile(QSurfaceFormat::CoreProfile);
    format.setDepthBufferSize(24);
    format.setStencilBufferSize(8);
    QSurfaceFormat::setDefaultFormat(format);
    QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);

    QGuiApplication app(argc, argv);

    QQmlApplicationEngine engine;
    // Default import path for qt_add_qml_module resources from Qt 6.5; added for Qt 6.4
    engine.addImportPath(QStringLiteral("qrc:/qt/qml"));
    engine.setInitialProperties({
        {QStringLiteral("modelSource"),
         QUrl::fromLocalFile(QCoreApplication::applicationDirPath()
                             + QStringLiteral("/assets/space_rover.glb"))},
    });
    engine.load(QUrl(QStringLiteral("qrc:/qt/qml/EvH/SimFy/Main.qml")));
    if (engine.rootObjects().isEmpty()) return EXIT_FAILURE;

    return app.exec();
}
