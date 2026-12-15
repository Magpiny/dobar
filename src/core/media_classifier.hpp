// /////////////////////////////////////////////////////////////////////////////
// Name:        src/core/media_classifier.hpp
// Purpose:     Two-stage Audio vs Video vs Playlist media classifier
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-15
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

#pragma once

// SPDX-License-Identifier: GPL-3.0-or-later

#include <QString>
#include <QUrl>

namespace dobar::core {

enum class MediaKind {
    UNKNOWN,
    AUDIO,
    VIDEO,
    PLAYLIST
};

struct StreamProbeSummary {
    bool has_audio {false};
    bool has_moving_video {false};
    bool has_attached_picture_only {false};
};

class MediaClassifier {
public:
    [[nodiscard]] static MediaKind ClassifyUrlFast(const QUrl &url);
    [[nodiscard]] static MediaKind RefineFromStreams(MediaKind fast_kind,
                                                     const StreamProbeSummary &probe);
    [[nodiscard]] static bool IsSupportedMediaExtension(const QString &suffix);
    [[nodiscard]] static bool IsAudioExtension(const QString &suffix);
    [[nodiscard]] static bool IsVideoExtension(const QString &suffix);
    [[nodiscard]] static bool IsPlaylistExtension(const QString &suffix);
};

} // namespace dobar::core
