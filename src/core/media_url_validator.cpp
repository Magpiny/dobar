// /////////////////////////////////////////////////////////////////////////////
// Name:        src/core/media_url_validator.cpp
// Purpose:     Hardened URL/path validator preventing scheme and path injection
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-15
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

// SPDX-License-Identifier: GPL-3.0-or-later

#include "core/media_url_validator.hpp"

#include <QDir>
#include <QFileInfo>

#include <array>
#include <filesystem>

namespace dobar::core {

namespace {

constexpr std::array<QLatin1StringView, 10> ALLOWED_SCHEMES = {
    QLatin1StringView("file"),
    QLatin1StringView("http"),
    QLatin1StringView("https"),
    QLatin1StringView("rtsp"),
    QLatin1StringView("rtsps"),
    QLatin1StringView("rtmp"),
    QLatin1StringView("mms"),
    QLatin1StringView("srt"),
    QLatin1StringView("rtp"),
    QLatin1StringView("udp"),
};

[[nodiscard]] bool is_allowed_scheme(const QString &scheme) {
    const QString lower = scheme.toLower();
    for (const auto allowed : ALLOWED_SCHEMES) {
        if (lower == allowed) {
            return true;
        }
    }
    return false;
}

} // namespace

QString validation_error_to_string(UrlValidationError error) {
    switch (error) {
    case UrlValidationError::EMPTY_INPUT:
        return QStringLiteral("Media path or URL is empty.");
    case UrlValidationError::INVALID_URL:
        return QStringLiteral("Media URL is malformed.");
    case UrlValidationError::DISALLOWED_SCHEME:
        return QStringLiteral("Unsupported or blocked URI scheme (allowed: file, http, https, rtsp, rtsps, rtmp, mms, srt, rtp, udp).");
    case UrlValidationError::DISALLOWED_UNC_PATH:
        return QStringLiteral("Remote UNC network shares are blocked by default for security.");
    case UrlValidationError::SPECIAL_DEVICE_NODE:
        return QStringLiteral("Special device or FIFO nodes cannot be opened as media.");
    case UrlValidationError::FILE_NOT_FOUND:
        return QStringLiteral("Media file does not exist.");
    }
    return QStringLiteral("Unknown media URL validation error.");
}

std::expected<QUrl, UrlValidationError> validate_media_url(const QUrl &url,
                                                           bool require_local_exists) {
    if (url.isEmpty()) {
        return std::unexpected(UrlValidationError::EMPTY_INPUT);
    }
    if (!url.isValid()) {
        return std::unexpected(UrlValidationError::INVALID_URL);
    }

    const QString scheme = url.scheme().toLower();
    if (!is_allowed_scheme(scheme)) {
        return std::unexpected(UrlValidationError::DISALLOWED_SCHEME);
    }

    if (scheme == QLatin1StringView("file")) {
        // Block Windows/SMB UNC leaks such as file://attacker/share or //attacker/share
        if (!url.host().isEmpty() && url.host().compare(QLatin1StringView("localhost"), Qt::CaseInsensitive) != 0) {
            return std::unexpected(UrlValidationError::DISALLOWED_UNC_PATH);
        }

        const QString local_path = url.toLocalFile();
        if (local_path.isEmpty() || local_path.startsWith(QLatin1StringView("//"))
            || local_path.startsWith(QLatin1StringView("\\\\"))) {
            return std::unexpected(UrlValidationError::DISALLOWED_UNC_PATH);
        }

        std::error_code ec;
#ifdef Q_OS_WIN
        const std::filesystem::path fs_path(local_path.toStdWString());
#else
        const std::filesystem::path fs_path(local_path.toStdString());
#endif
        const auto status = std::filesystem::status(fs_path, ec);

        if (!ec && std::filesystem::exists(status)) {
            if (std::filesystem::is_character_file(status)
                || std::filesystem::is_block_file(status)
                || std::filesystem::is_fifo(status)
                || std::filesystem::is_socket(status)) {
                return std::unexpected(UrlValidationError::SPECIAL_DEVICE_NODE);
            }
            const auto canonical = std::filesystem::weakly_canonical(fs_path, ec);
            if (!ec) {
#ifdef Q_OS_WIN
                return QUrl::fromLocalFile(QString::fromStdWString(canonical.wstring()));
#else
                return QUrl::fromLocalFile(QString::fromStdString(canonical.string()));
#endif
            }
        } else if (require_local_exists) {
            return std::unexpected(UrlValidationError::FILE_NOT_FOUND);
        }

        return QUrl::fromLocalFile(QDir::cleanPath(local_path));
    }

    // Network stream validation (udp/rtp allow multicast listen URLs like udp://@:5000 with port only)
    const bool is_datagram_stream = (scheme == QLatin1StringView("udp") || scheme == QLatin1StringView("rtp"));
    if (url.host().isEmpty() && !(is_datagram_stream && url.port() > 0)) {
        return std::unexpected(UrlValidationError::INVALID_URL);
    }

    return url;
}

std::expected<QUrl, UrlValidationError> resolve_user_media_input(const QString &raw_input,
                                                                 const QString &working_directory,
                                                                 bool require_local_exists) {
    const QString trimmed = raw_input.trimmed();
    if (trimmed.isEmpty()) {
        return std::unexpected(UrlValidationError::EMPTY_INPUT);
    }

    // Reject Windows UNC raw paths before QUrl::fromUserInput converts them
    if (trimmed.startsWith(QLatin1StringView("\\\\")) || trimmed.startsWith(QLatin1StringView("//"))) {
        return std::unexpected(UrlValidationError::DISALLOWED_UNC_PATH);
    }

    const QUrl resolved = QUrl::fromUserInput(trimmed, working_directory, QUrl::AssumeLocalFile);
    return validate_media_url(resolved, require_local_exists);
}

} // namespace dobar::core
