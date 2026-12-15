// /////////////////////////////////////////////////////////////////////////////
// Name:        src/core/media_classifier.cpp
// Purpose:     Two-stage Audio vs Video vs Playlist media classifier
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-15
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

// SPDX-License-Identifier: GPL-3.0-or-later

#include "core/media_classifier.hpp"

#include <QFileInfo>
#include <QMimeDatabase>

#include <algorithm>
#include <array>

namespace dobar::core {

namespace {

constexpr std::array<QLatin1StringView, 16> AUDIO_EXTENSIONS = {
    QLatin1StringView("flac"), QLatin1StringView("mp3"),  QLatin1StringView("opus"),
    QLatin1StringView("ogg"),  QLatin1StringView("oga"),  QLatin1StringView("m4a"),
    QLatin1StringView("aac"),  QLatin1StringView("wav"),  QLatin1StringView("wv"),
    QLatin1StringView("ape"),  QLatin1StringView("alac"), QLatin1StringView("aiff"),
    QLatin1StringView("aif"),  QLatin1StringView("wma"),  QLatin1StringView("mka"),
    QLatin1StringView("dsf"),
};

constexpr std::array<QLatin1StringView, 15> VIDEO_EXTENSIONS = {
    QLatin1StringView("mkv"),  QLatin1StringView("mp4"),  QLatin1StringView("m4v"),
    QLatin1StringView("webm"), QLatin1StringView("avi"),  QLatin1StringView("mov"),
    QLatin1StringView("mpg"),  QLatin1StringView("mpeg"), QLatin1StringView("ts"),
    QLatin1StringView("m2ts"), QLatin1StringView("ogv"),  QLatin1StringView("wmv"),
    QLatin1StringView("flv"),  QLatin1StringView("3gp"),  QLatin1StringView("vob"),
};

constexpr std::array<QLatin1StringView, 4> PLAYLIST_EXTENSIONS = {
    QLatin1StringView("m3u"),
    QLatin1StringView("m3u8"),
    QLatin1StringView("pls"),
    QLatin1StringView("xspf"),
};

template <std::size_t N>
[[nodiscard]] bool contains_ext(const std::array<QLatin1StringView, N> &list,
                                const QString &suffix) {
    const QString lower = suffix.toLower();
    return std::ranges::any_of(list, [&](QLatin1StringView ext) { return lower == ext; });
}

} // namespace

bool MediaClassifier::IsAudioExtension(const QString &suffix) {
    return contains_ext(AUDIO_EXTENSIONS, suffix);
}

bool MediaClassifier::IsVideoExtension(const QString &suffix) {
    return contains_ext(VIDEO_EXTENSIONS, suffix);
}

bool MediaClassifier::IsPlaylistExtension(const QString &suffix) {
    return contains_ext(PLAYLIST_EXTENSIONS, suffix);
}

bool MediaClassifier::IsSupportedMediaExtension(const QString &suffix) {
    return IsAudioExtension(suffix) || IsVideoExtension(suffix);
}

MediaKind MediaClassifier::ClassifyUrlFast(const QUrl &url) {
    if (!url.isValid() || url.isEmpty()) {
        return MediaKind::UNKNOWN;
    }

    const QString path = url.isLocalFile() ? url.toLocalFile() : url.path();
    const QString suffix = QFileInfo(path).suffix().toLower();

    // Remote network / IPTV streams (.m3u8 HLS, .m3u IPTV, rtsp, rtmp, or generic stream URLs)
    // default to VIDEO so the hardware video surface mounts BEFORE playback begins.
    // Audio-only radio streams refine cleanly back to AUDIO once stream metadata arrives.
    if (!url.isLocalFile()) {
        if (IsAudioExtension(suffix)) {
            return MediaKind::AUDIO;
        }
        return MediaKind::VIDEO;
    }

    if (IsPlaylistExtension(suffix)) {
        return MediaKind::PLAYLIST;
    }
    if (IsAudioExtension(suffix)) {
        return MediaKind::AUDIO;
    }
    if (IsVideoExtension(suffix)) {
        return MediaKind::VIDEO;
    }

    if (url.isLocalFile()) {
        static const QMimeDatabase mime_db;
        const QString mime = mime_db.mimeTypeForFile(path, QMimeDatabase::MatchExtension).name();
        if (mime.startsWith(QLatin1StringView("audio/"))) {
            return MediaKind::AUDIO;
        }
        if (mime.startsWith(QLatin1StringView("video/"))) {
            return MediaKind::VIDEO;
        }
    }

    return MediaKind::UNKNOWN;
}

MediaKind MediaClassifier::RefineFromStreams(MediaKind fast_kind, const StreamProbeSummary &probe) {
    if (probe.has_moving_video && !probe.has_attached_picture_only) {
        return MediaKind::VIDEO;
    }
    if (probe.has_audio) {
        return MediaKind::AUDIO;
    }
    return fast_kind;
}

} // namespace dobar::core
