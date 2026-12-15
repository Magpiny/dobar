// /////////////////////////////////////////////////////////////////////////////
// Name:        src/platform/tray_controller.cpp
// Purpose:     Pure non-Widgets StatusNotifierItem / tray controller with IconPixmap
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-15
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

// SPDX-License-Identifier: GPL-3.0-or-later

#include "platform/tray_controller.hpp"

#include "core/app_info.hpp"

#if defined(Q_OS_UNIX) && !defined(Q_OS_DARWIN)

#include <QCoreApplication>
#include <QDBusAbstractAdaptor>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusMetaType>
#include <QImage>
#include <QList>
#include <QtEndian>

namespace dobar::platform {

struct SniIconPixmap {
    int width {0};
    int height {0};
    QByteArray data; // ARGB32 in network byte order (big-endian) per SNI spec
};

using SniIconPixmapList = QList<SniIconPixmap>;

struct SniToolTip {
    QString icon_name;
    SniIconPixmapList icon_pixmap;
    QString title;
    QString sub_title;
};

} // namespace dobar::platform

Q_DECLARE_METATYPE(dobar::platform::SniIconPixmap)
Q_DECLARE_METATYPE(dobar::platform::SniIconPixmapList)
Q_DECLARE_METATYPE(dobar::platform::SniToolTip)

namespace dobar::platform {

const QDBusArgument &operator>>(const QDBusArgument &arg, SniIconPixmap &pix) {
    arg.beginStructure();
    arg >> pix.width >> pix.height >> pix.data;
    arg.endStructure();
    return arg;
}

QDBusArgument &operator<<(QDBusArgument &arg, const SniIconPixmap &pix) {
    arg.beginStructure();
    arg << pix.width << pix.height << pix.data;
    arg.endStructure();
    return arg;
}

const QDBusArgument &operator>>(const QDBusArgument &arg, SniToolTip &tip) {
    arg.beginStructure();
    arg >> tip.icon_name >> tip.icon_pixmap >> tip.title >> tip.sub_title;
    arg.endStructure();
    return arg;
}

QDBusArgument &operator<<(QDBusArgument &arg, const SniToolTip &tip) {
    arg.beginStructure();
    arg << tip.icon_name << tip.icon_pixmap << tip.title << tip.sub_title;
    arg.endStructure();
    return arg;
}

namespace {

[[nodiscard]] SniIconPixmapList build_embedded_tray_pixmaps() {
    SniIconPixmapList list;
    QImage src(QStringLiteral(":/assets/dobar-icon.png"));
    if (src.isNull()) {
        return list;
    }

    for (const int sz : {24, 32, 48}) {
        const QImage scaled = src.scaled(sz, sz, Qt::KeepAspectRatio, Qt::SmoothTransformation)
                                  .convertToFormat(QImage::Format_ARGB32);
        QByteArray bytes;
        bytes.resize(scaled.width() * scaled.height() * 4);
        auto *dst = reinterpret_cast<quint32 *>(bytes.data());
        for (int y = 0; y < scaled.height(); ++y) {
            const auto *row = reinterpret_cast<const quint32 *>(scaled.constScanLine(y));
            for (int x = 0; x < scaled.width(); ++x) {
                dst[y * scaled.width() + x] = qToBigEndian(row[x]);
            }
        }
        list.append(SniIconPixmap {.width = scaled.width(), .height = scaled.height(), .data = std::move(bytes)});
    }
    return list;
}

class StatusNotifierAdaptor final : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.StatusNotifierItem")

    Q_PROPERTY(QString Category READ Category)
    Q_PROPERTY(QString Id READ Id)
    Q_PROPERTY(QString Title READ Title)
    Q_PROPERTY(QString Status READ Status)
    Q_PROPERTY(quint32 WindowId READ WindowId)
    Q_PROPERTY(QString IconName READ IconName)
    Q_PROPERTY(dobar::platform::SniIconPixmapList IconPixmap READ IconPixmap)
    Q_PROPERTY(dobar::platform::SniToolTip ToolTip READ ToolTip)
    Q_PROPERTY(bool ItemIsMenu READ ItemIsMenu)

public:
    explicit StatusNotifierAdaptor(TrayController *parent)
        : QDBusAbstractAdaptor(parent)
        , m_controller(parent)
        , m_pixmaps(build_embedded_tray_pixmaps()) {}

    [[nodiscard]] QString Category() const { return QStringLiteral("ApplicationStatus"); }
    [[nodiscard]] QString Id() const { return QString(core::APP_ID); }
    [[nodiscard]] QString Title() const { return m_title; }
    // Keep Status "Active" so KDE Plasma always displays the tray icon on the taskbar
    [[nodiscard]] QString Status() const { return QStringLiteral("Active"); }
    [[nodiscard]] quint32 WindowId() const { return 0; }
    [[nodiscard]] QString IconName() const { return m_pixmaps.isEmpty() ? QStringLiteral("org.magpiny.dobar") : QString {}; }
    [[nodiscard]] SniIconPixmapList IconPixmap() const { return m_pixmaps; }
    [[nodiscard]] SniToolTip ToolTip() const {
        return SniToolTip {
            .icon_name = {},
            .icon_pixmap = m_pixmaps,
            .title = QStringLiteral("Dobar"),
            .sub_title = m_playing ? (QStringLiteral("Playing: ") + m_title) : m_title,
        };
    }
    [[nodiscard]] bool ItemIsMenu() const { return false; }

    void SetInfo(const QString &title, bool playing) {
        m_title = title.isEmpty() ? QString(core::APP_NAME) : title;
        m_playing = playing;
        Q_EMIT NewTitle();
        Q_EMIT NewToolTip();
        Q_EMIT NewStatus(Status());
    }

public Q_SLOTS:
    void ProvideXdgActivationToken(const QString &token) {
        if (!token.isEmpty()) {
            qputenv("XDG_ACTIVATION_TOKEN", token.toUtf8());
        }
    }
    void Activate(int /*x*/, int /*y*/) { Q_EMIT m_controller->activateRequested(); }
    void SecondaryActivate(int /*x*/, int /*y*/) { Q_EMIT m_controller->playPauseRequested(); }
    void ContextMenu(int /*x*/, int /*y*/) { Q_EMIT m_controller->activateRequested(); }
    void Scroll(int /*delta*/, const QString & /*orientation*/) {}

Q_SIGNALS:
    void NewTitle();
    void NewIcon();
    void NewToolTip();
    void NewStatus(const QString &status);

private:
    TrayController *m_controller {nullptr};
    SniIconPixmapList m_pixmaps;
    QString m_title {QString(core::APP_NAME)};
    bool m_playing {false};
};

} // namespace

struct TrayController::Impl {
    StatusNotifierAdaptor *adaptor {nullptr};
    QString service_name;
};

TrayController::TrayController(QObject *parent)
    : QObject(parent)
    , m_impl(std::make_unique<Impl>()) {
    qDBusRegisterMetaType<SniIconPixmap>();
    qDBusRegisterMetaType<SniIconPixmapList>();
    qDBusRegisterMetaType<SniToolTip>();

    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        return;
    }

    m_impl->service_name = QStringLiteral("org.kde.StatusNotifierItem-%1-1")
                               .arg(QCoreApplication::applicationPid());
    if (!bus.registerService(m_impl->service_name)) {
        return;
    }

    m_impl->adaptor = new StatusNotifierAdaptor(this);
    if (!bus.registerObject(QStringLiteral("/StatusNotifierItem"), this, QDBusConnection::ExportAdaptors)) {
        return;
    }

    QDBusInterface watcher(QStringLiteral("org.kde.StatusNotifierWatcher"),
                           QStringLiteral("/StatusNotifierWatcher"),
                           QStringLiteral("org.kde.StatusNotifierWatcher"),
                           bus);
    if (watcher.isValid()) {
        watcher.asyncCall(QStringLiteral("RegisterStatusNotifierItem"), m_impl->service_name);
        m_available = true;
    }
}

TrayController::~TrayController() {
    if (m_impl && !m_impl->service_name.isEmpty()) {
        QDBusConnection bus = QDBusConnection::sessionBus();
        bus.unregisterObject(QStringLiteral("/StatusNotifierItem"));
        bus.unregisterService(m_impl->service_name);
    }
}

void TrayController::UpdateStatus(const QString &title, bool playing) {
    if (m_impl && m_impl->adaptor) {
        m_impl->adaptor->SetInfo(title, playing);
    }
}

} // namespace dobar::platform

#include "tray_controller.moc"

#else

namespace dobar::platform {

struct TrayController::Impl {};

TrayController::TrayController(QObject *parent)
    : QObject(parent)
    , m_impl(std::make_unique<Impl>()) {}

TrayController::~TrayController() = default;

void TrayController::UpdateStatus(const QString & /*title*/, bool /*playing*/) {}

} // namespace dobar::platform

#endif
