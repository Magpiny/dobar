// /////////////////////////////////////////////////////////////////////////////
// Name:        src/media/playlist_io.hpp
// Purpose:     Secure M3U, M3U8, and PLS playlist parser and exporter
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-15
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

#pragma once

// SPDX-License-Identifier: GPL-3.0-or-later

#include "media/play_queue_model.hpp"

#include <QString>

#include <expected>
#include <vector>

namespace dobar::media {

struct ParsedM3uResult {
    bool is_hls_master {false};
    std::vector<QueueItem> items;
};

class PlaylistIo {
public:
    [[nodiscard]] static std::expected<std::vector<QueueItem>, QString> LoadFromFile(
        const QString &file_path);

    [[nodiscard]] static ParsedM3uResult ParseM3uContent(
        const QString &content,
        const QString &base_dir = {});

    [[nodiscard]] static std::vector<QueueItem> ParsePlsContent(
        const QString &content,
        const QString &base_dir = {});

    [[nodiscard]] static std::vector<QueueItem> ParseXspfContent(
        const QString &content,
        const QString &base_dir = {});

    [[nodiscard]] static std::expected<void, QString> SaveM3u8(
        const QString &file_path,
        const std::vector<QueueItem> &items);
};

} // namespace dobar::media
