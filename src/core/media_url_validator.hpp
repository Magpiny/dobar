// /////////////////////////////////////////////////////////////////////////////
// Name:        src/core/media_url_validator.hpp
// Purpose:     Hardened URL/path validator preventing scheme and path injection
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-15
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

#pragma once

// SPDX-License-Identifier: GPL-3.0-or-later

#include <QString>
#include <QUrl>

#include <expected>

namespace dobar::core {

enum class UrlValidationError {
    EMPTY_INPUT,
    INVALID_URL,
    DISALLOWED_SCHEME,
    DISALLOWED_UNC_PATH,
    SPECIAL_DEVICE_NODE,
    FILE_NOT_FOUND
};

[[nodiscard]] QString validation_error_to_string(UrlValidationError error);

[[nodiscard]] std::expected<QUrl, UrlValidationError> validate_media_url(
    const QUrl &url,
    bool require_local_exists = false);

[[nodiscard]] std::expected<QUrl, UrlValidationError> resolve_user_media_input(
    const QString &raw_input,
    const QString &working_directory,
    bool require_local_exists = false);

} // namespace dobar::core
