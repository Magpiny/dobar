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
#include "media/mpv_video_item.hpp"
#include "ui/app_controller.hpp"

#include <QCommandLineParser>
#include <QDir>
#include <QFont>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>

#include <clocale>
#include <cstdlib>

int main(int argc, char **argv) {
    // Prefer Qt6 FFmpeg media backend when QtMultimedia fallback is used
    if (qEnvironmentVariableIsEmpty("QT_MEDIA_BACKEND")) {
        qputenv("QT_MEDIA_BACKEND", "ffmpeg");
    }

#if DOBAR_HAS_MPV
    // QQuickFramebufferObject requires OpenGL graphics API for mpv_render_context
    QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);
#endif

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
    parser.addPositionalArgument(QStringLiteral("urls"),
                                 QStringLiteral("Audio, video, folder, or playlist files/URLs to play."),
                                 QStringLiteral("[urls...]"));
    parser.process(app);

    qmlRegisterType<dobar::media::MpvVideoItem>("org.magpiny.dobar", 1, 0, "MpvVideoItem");

    dobar::ui::AppController controller;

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
