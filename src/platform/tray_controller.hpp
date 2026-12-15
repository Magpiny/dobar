// /////////////////////////////////////////////////////////////////////////////
// Name:        src/platform/tray_controller.hpp
// Purpose:     Pure non-Widgets StatusNotifierItem / tray controller
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-15
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

#pragma once

// SPDX-License-Identifier: GPL-3.0-or-later

#include <QObject>
#include <QString>

#include <memory>

namespace dobar::platform {

class TrayController : public QObject {
    Q_OBJECT

    Q_PROPERTY(bool available READ IsAvailable CONSTANT)

public:
    explicit TrayController(QObject *parent = nullptr);
    ~TrayController() override;

    [[nodiscard]] bool IsAvailable() const { return m_available; }
    void UpdateStatus(const QString &title, bool playing);

Q_SIGNALS:
    void activateRequested();
    void playPauseRequested();
    void miniPlayerRequested();

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
    bool m_available {false};
};

} // namespace dobar::platform
