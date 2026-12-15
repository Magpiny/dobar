// /////////////////////////////////////////////////////////////////////////////
// Name:        src/platform/sleep_inhibitor.cpp
// Purpose:     Cross-platform screen-sleep inhibitor for active video playback
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-15
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

// SPDX-License-Identifier: GPL-3.0-or-later

#include "platform/sleep_inhibitor.hpp"

#include "core/app_info.hpp"

#include <QtGlobal>

#if defined(Q_OS_UNIX) && !defined(Q_OS_DARWIN)
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusReply>
#elif defined(Q_OS_WIN)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace dobar::platform {

SleepInhibitor::~SleepInhibitor() {
    SetInhibited(false);
}

void SleepInhibitor::SetInhibited(bool inhibited, const QString &reason) {
    if (m_inhibited == inhibited) {
        return;
    }

#if defined(Q_OS_UNIX) && !defined(Q_OS_DARWIN)
    QDBusInterface iface(QStringLiteral("org.freedesktop.ScreenSaver"),
                         QStringLiteral("/ScreenSaver"),
                         QStringLiteral("org.freedesktop.ScreenSaver"),
                         QDBusConnection::sessionBus());
    if (iface.isValid()) {
        if (inhibited) {
            const QDBusReply<quint32> reply = iface.call(QStringLiteral("Inhibit"),
                                                         QString(core::APP_NAME),
                                                         reason);
            if (reply.isValid()) {
                m_cookie = reply.value();
                m_inhibited = true;
            }
        } else {
            if (m_cookie != 0) {
                iface.asyncCall(QStringLiteral("UnInhibit"), m_cookie);
                m_cookie = 0;
            }
            m_inhibited = false;
        }
        return;
    }
#elif defined(Q_OS_WIN)
    Q_UNUSED(reason)
    if (inhibited) {
        SetThreadExecutionState(ES_CONTINUOUS | ES_DISPLAY_REQUIRED | ES_SYSTEM_REQUIRED);
    } else {
        SetThreadExecutionState(ES_CONTINUOUS);
    }
    m_inhibited = inhibited;
    return;
#else
    Q_UNUSED(reason)
#endif

    m_inhibited = inhibited;
}

} // namespace dobar::platform
