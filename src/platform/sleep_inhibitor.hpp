// /////////////////////////////////////////////////////////////////////////////
// Name:        src/platform/sleep_inhibitor.hpp
// Purpose:     Cross-platform screen-sleep inhibitor for active video playback
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-15
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

#pragma once

// SPDX-License-Identifier: GPL-3.0-or-later

#include <QString>

#include <cstdint>

namespace dobar::platform {

class SleepInhibitor {
public:
    SleepInhibitor() = default;
    ~SleepInhibitor();

    SleepInhibitor(const SleepInhibitor &) = delete;
    SleepInhibitor &operator=(const SleepInhibitor &) = delete;

    void SetInhibited(bool inhibited, const QString &reason = QStringLiteral("Playing video"));
    [[nodiscard]] bool IsInhibited() const { return m_inhibited; }

private:
    bool m_inhibited {false};
    std::uint32_t m_cookie {0};
};

} // namespace dobar::platform
