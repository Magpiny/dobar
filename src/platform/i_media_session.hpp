// /////////////////////////////////////////////////////////////////////////////
// Name:        src/platform/i_media_session.hpp
// Purpose:     Cross-platform OS media session interface (MPRIS2/SMTC/macOS)
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-15
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

#pragma once

// SPDX-License-Identifier: GPL-3.0-or-later

#include <QObject>
#include <QUrl>

#include <cstdint>

namespace dobar::platform {

class IMediaSession : public QObject {
    Q_OBJECT

public:
    explicit IMediaSession(QObject *parent = nullptr)
        : QObject(parent) {}
    ~IMediaSession() override = default;

    virtual void SetFullscreenState(bool fullscreen) = 0;

Q_SIGNALS:
    void raiseRequested();
    void quitRequested();
    void fullscreenToggled(bool fullscreen);
    void nextRequested();
    void previousRequested();
    void openUriRequested(const QUrl &validated_url);
};

} // namespace dobar::platform
