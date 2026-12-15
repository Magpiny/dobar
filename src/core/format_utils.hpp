// /////////////////////////////////////////////////////////////////////////////
// Name:        src/core/format_utils.hpp
// Purpose:     Zero-overhead duration and audio metadata formatting helpers
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-15
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

#pragma once

// SPDX-License-Identifier: GPL-3.0-or-later

#include <QString>
#include <QStringList>

#include <algorithm>
#include <cstdint>
#include <cstdio>

namespace dobar::core {

[[nodiscard]] inline QString format_duration_ms(std::int64_t duration_ms) {
    if (duration_ms <= 0) {
        return QStringLiteral("0:00");
    }

    const std::int64_t total_seconds = duration_ms / 1000;
    const std::int64_t hours = total_seconds / 3600;
    const std::int64_t minutes = (total_seconds % 3600) / 60;
    const std::int64_t seconds = total_seconds % 60;

    char buffer[32] {};
    int written = 0;
    if (hours > 0) {
        written = std::snprintf(buffer,
                                sizeof(buffer),
                                "%lld:%02lld:%02lld",
                                static_cast<long long>(hours),
                                static_cast<long long>(minutes),
                                static_cast<long long>(seconds));
    } else {
        written = std::snprintf(buffer,
                                sizeof(buffer),
                                "%lld:%02lld",
                                static_cast<long long>(minutes),
                                static_cast<long long>(seconds));
    }

    return QString::fromLatin1(buffer, std::max(0, written));
}

[[nodiscard]] inline QString format_audio_badge(const QString &codec,
                                                int bitrate_kbps,
                                                int sample_rate_hz,
                                                int bit_depth) {
    QStringList parts;
    if (!codec.isEmpty()) {
        parts.append(codec.toUpper());
    }
    if (bit_depth > 0) {
        parts.append(QStringLiteral("%1-bit").arg(bit_depth));
    }
    if (sample_rate_hz > 0) {
        const double khz = static_cast<double>(sample_rate_hz) / 1000.0;
        const bool is_whole = (sample_rate_hz % 1000) == 0;
        parts.append(is_whole ? QStringLiteral("%1 kHz").arg(sample_rate_hz / 1000)
                              : QStringLiteral("%1 kHz").arg(khz, 0, 'f', 1));
    }
    if (bitrate_kbps > 0) {
        parts.append(QStringLiteral("%1 kbps").arg(bitrate_kbps));
    }
    return parts.join(QStringLiteral(" · "));
}

} // namespace dobar::core
