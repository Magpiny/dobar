// /////////////////////////////////////////////////////////////////////////////
// Name:        src/main.cpp
// Purpose:     Dobar application entry point (100% Pure Qt6 + C++23)
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-15
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

// SPDX-License-Identifier: GPL-3.0-or-later

#include "core/app_info.hpp"
#include "core/media_url_validator.hpp"
#include "dobar_config.hpp"
#include "media/mpv_sw_video_item.hpp"
#include "media/mpv_video_item.hpp"
#include "ui/app_controller.hpp"

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QDir>
#include <QFont>
#include <QGuiApplication>
#include <QIcon>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>

#include <clocale>
#include <cstdlib>

namespace {

[[nodiscard]] bool probe_hardware_opengl() {
    QOffscreenSurface surface;
    surface.create();
    if (!surface.isValid()) {
        return false;
    }
    QOpenGLContext ctx;
    if (!ctx.create()) {
        return false;
    }
    if (!ctx.makeCurrent(&surface)) {
        return false;
    }
    const QSurfaceFormat fmt = ctx.format();
    bool ok = (fmt.majorVersion() >= 2);
    if (ok) {
        if (auto *funcs = ctx.functions()) {
            const auto *renderer_ptr = reinterpret_cast<const char *>(funcs->glGetString(GL_RENDERER));
            if (renderer_ptr != nullptr) {
                const QString renderer = QString::fromLatin1(renderer_ptr);
                // Windows' stock "GDI Generic" stub is OpenGL 1.1 and cannot drive Qt Quick / mpv OpenGL
                if (renderer.contains(QStringLiteral("GDI Generic"), Qt::CaseInsensitive)) {
                    ok = false;
                }
            }
        }
    }
    ctx.doneCurrent();
    return ok;
}

} // namespace

int main(int argc, char **argv) {
    // Prefer Qt6 FFmpeg media backend when QtMultimedia fallback is used
    if (qEnvironmentVariableIsEmpty("QT_MEDIA_BACKEND")) {
        qputenv("QT_MEDIA_BACKEND", "ffmpeg");
    }

    QQuickStyle::setStyle(QStringLiteral("Basic"));

    QGuiApplication app(argc, argv);
    // Required by libmpv (C locale for numeric parsing)
    std::setlocale(LC_NUMERIC, "C");

    QCoreApplication::setApplicationName(QString(dobar::core::APP_NAME));
    QCoreApplication::setApplicationVersion(QString(dobar::core::APP_VERSION));
    QCoreApplication::setOrganizationName(QString(dobar::core::APP_ORG_NAME));
    QCoreApplication::setOrganizationDomain(QString(dobar::core::APP_ORG_DOMAIN));
    QGuiApplication::setDesktopFileName(QString(dobar::core::APP_ID));
    QGuiApplication::setWindowIcon(QIcon(QStringLiteral(":/assets/dobar-icon.png")));
    app.setFont(QFont(QStringLiteral("Inter"), 10));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Dobar — Lightweight Cross-Platform Music Library & Video Player"));
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption software_render_opt(
        QStringLiteral("software-render"),
        QStringLiteral("Force CPU software rendering fallback (for GPU-less machines or VMs)."));
    parser.addOption(software_render_opt);
    parser.addPositionalArgument(QStringLiteral("urls"),
                                 QStringLiteral("Audio, video, folder, or playlist files/URLs to play."),
                                 QStringLiteral("[urls...]"));
    parser.process(app);

    const bool force_sw = parser.isSet(software_render_opt)
                          || qEnvironmentVariableIntValue("DOBAR_SOFTWARE_RENDER") != 0;
    bool use_software_video = force_sw;

#if DOBAR_HAS_MPV
    if (!force_sw && probe_hardware_opengl()) {
        // Hardware OpenGL 2.1+ available: use zero-copy QQuickFramebufferObject + mpv OpenGL
        QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);
        use_software_video = false;
    } else {
        // No usable hardware OpenGL (e.g. WinBoat / VM / headless): fall back cleanly to CPU video
        // On Windows, leave default Direct3D 11 so Qt automatically uses built-in D3D11 WARP.
        // On Linux/macOS, switch Qt Quick scene graph to its built-in Software rasterizer.
        use_software_video = true;
#ifndef Q_OS_WIN
        QQuickWindow::setGraphicsApi(QSGRendererInterface::Software);
#endif
        qInfo("Dobar: Using CPU software video fallback (no hardware OpenGL >= 2.1 detected or --software-render set)");
    }
#else
    if (force_sw) {
#ifndef Q_OS_WIN
        QQuickWindow::setGraphicsApi(QSGRendererInterface::Software);
#endif
    }
#endif

    qmlRegisterType<dobar::media::MpvVideoItem>("org.magpiny.dobar", 1, 0, "MpvVideoItem");
    qmlRegisterType<dobar::media::MpvSwVideoItem>("org.magpiny.dobar", 1, 0, "MpvSwVideoItem");

    dobar::ui::AppController controller;
    controller.SetUseSoftwareVideo(use_software_video);

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("Dobar"), &controller);
    engine.rootContext()->setContextProperty(QStringLiteral("MdlTheme"), controller.Theme());
    engine.rootContext()->setContextProperty(QStringLiteral("I18n"), controller.I18n());

    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        [] { QCoreApplication::exit(EXIT_FAILURE); },
        Qt::QueuedConnection);

    engine.loadFromModule(QStringLiteral("org.magpiny.dobar"), QStringLiteral("Main"));
    if (engine.rootObjects().isEmpty()) {
        qWarning("Dobar: Failed to load QML module org.magpiny.dobar/Main");
        return EXIT_FAILURE;
    }

    // Load validated CLI arguments (if provided); otherwise stays on MDL Welcome Hub
    const QStringList positional = parser.positionalArguments();
    if (!positional.isEmpty()) {
        QList<QUrl> valid_urls;
        valid_urls.reserve(positional.size());
        const QString cwd = QDir::currentPath();
        for (const QString &arg : positional) {
            if (const auto resolved = dobar::core::resolve_user_media_input(arg, cwd, false)) {
                valid_urls.append(*resolved);
            }
        }
        if (!valid_urls.isEmpty()) {
            controller.openUrls(valid_urls);
        }
    }

    const int exit_code = app.exec();

    // Ensure QQuickWindow tears down QSGRenderThread and MpvRenderer (mpv_render_context_free)
    // strictly BEFORE AppController::~AppController() destroys MpvEngine (mpv_terminate_destroy).
    for (QObject *obj : engine.rootObjects()) {
        if (auto *win = qobject_cast<QQuickWindow *>(obj)) {
            win->close();
            win->releaseResources();
        }
    }
    QCoreApplication::processEvents();
#if DOBAR_HAS_MPV
    dobar::media::MpvVideoItem::SetSharedMpvHandle(nullptr);
    dobar::media::MpvVideoItem::SetSharedMpvEngine(nullptr);
#endif
    return exit_code;
}
