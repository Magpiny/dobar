// /////////////////////////////////////////////////////////////////////////////
// Name:        src/ui/app_controller.cpp
// Purpose:     Central C++23 orchestrator for Tri-Shell UI, playback & library
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-15
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

// SPDX-License-Identifier: GPL-3.0-or-later

#include "ui/app_controller.hpp"

#include "core/app_info.hpp"
#include "core/format_utils.hpp"
#include "core/media_classifier.hpp"
#include "core/media_url_validator.hpp"
#include "dobar_config.hpp"
#include "media/playlist_io.hpp"
#include "platform/mpris2_session.hpp"

#if DOBAR_HAS_MPV
#include "media/mpv_engine.hpp"
#include "media/mpv_video_item.hpp"
#else
#include "media/qt_multimedia_engine.hpp"
#include <QVideoSink>
#endif

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QUrlQuery>
#include <QVariantMap>

#include <algorithm>

namespace dobar::ui {

namespace {

// Zero-CPU-during-playback ambient backdrop: downscales cover art once on track change
// to a tiny 32x32 image and applies a fast 2-pass blur so GPU bilinear upscaling produces
// an ultra-smooth Elisa-style ambient wash at 0% CPU and ~4 KB VRAM.
[[nodiscard]] QString build_ambient_backdrop(const QString &cover_url, const QString &cache_dir) {
    if (cover_url.isEmpty() || cache_dir.isEmpty()) {
        return {};
    }
    const QUrl url(cover_url);
    const QString local_path = url.isLocalFile() ? url.toLocalFile() : cover_url;
    const QByteArray key = QCryptographicHash::hash(local_path.toUtf8(), QCryptographicHash::Sha256).toHex().left(16);
    const QString out_path = cache_dir + QStringLiteral("/amb_") + QString::fromLatin1(key) + QStringLiteral(".jpg");
    if (QFile::exists(out_path)) {
        return QUrl::fromLocalFile(out_path).toString();
    }

    QImage img(local_path);
    if (img.isNull()) {
        return {};
    }

    QImage tiny = img.scaled(24, 24, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                      .convertToFormat(QImage::Format_RGB32);
    // Single 3x3 box blur pass on 24x24 (576 pixels -> <0.05ms!)
    QImage blurred = tiny;
    for (int y = 1; y < tiny.height() - 1; ++y) {
        for (int x = 1; x < tiny.width() - 1; ++x) {
            int r = 0, g = 0, b = 0;
            for (int dy = -1; dy <= 1; ++dy) {
                for (int dx = -1; dx <= 1; ++dx) {
                    const QRgb p = tiny.pixel(x + dx, y + dy);
                    r += qRed(p);
                    g += qGreen(p);
                    b += qBlue(p);
                }
            }
            // Gently darken by 30% so foreground white/light lyrics always maintain high contrast
            blurred.setPixel(x, y, qRgb((r / 9) * 7 / 10, (g / 9) * 7 / 10, (b / 9) * 7 / 10));
        }
    }

    QDir().mkpath(cache_dir);
    if (blurred.save(out_path, "JPEG", 90)) {
        return QUrl::fromLocalFile(out_path).toString();
    }
    return {};
}

} // namespace

AppController::AppController(QObject *parent)
    : QObject(parent)
    , m_settings(std::make_unique<core::SettingsStore>(this))
    , m_i18n(std::make_unique<core::I18nManager>(this))
    , m_theme(std::make_unique<MdlTheme>(this))
    , m_queue(std::make_unique<media::PlayQueueModel>(this))
    , m_audio_devices(std::make_unique<media::AudioDeviceManager>(this))
    , m_lyrics(std::make_unique<media::LyricsEngine>(this))
    , m_database(std::make_unique<library::LibraryDatabase>())
    , m_sleep_inhibitor(std::make_unique<platform::SleepInhibitor>())
    , m_tray(std::make_unique<platform::TrayController>(this))
    , m_net_manager(std::make_unique<QNetworkAccessManager>(this)) {
    // Sync MDL v1.0 Theme & Live I18n with SettingsStore
    m_i18n->SetLanguage(m_settings->Language());
    connect(m_settings.get(), &core::SettingsStore::languageChanged, this, [this] {
        m_i18n->SetLanguage(m_settings->Language());
    });
    m_theme->SetThemeId(m_settings->ThemeId());
    m_theme->SetDarkMode(m_settings->DarkMode());
    connect(m_settings.get(), &core::SettingsStore::themeIdChanged, this, [this] {
        m_theme->SetThemeId(m_settings->ThemeId());
    });
    connect(m_settings.get(), &core::SettingsStore::darkModeChanged, this, [this] {
        m_theme->SetDarkMode(m_settings->DarkMode());
    });

    // Instantiate primary engine (libmpv when enabled, QtMultimedia fallback otherwise)
#if DOBAR_HAS_MPV
    auto mpv = std::make_unique<media::MpvEngine>(this);
    if (mpv->IsValid()) {
        media::MpvVideoItem::SetSharedMpvEngine(mpv.get());
        media::MpvVideoItem::SetSharedMpvHandle(mpv->Handle());
        m_engine = std::move(mpv);
        m_audio_devices->RefreshDevices();
    }
#else
    m_engine = std::make_unique<media::QtMultimediaEngine>(this);
#endif

    if (m_engine) {
        m_engine->SetVolume(m_settings->Volume());
        m_engine->SetReplayGainMode(m_settings->ReplayGainMode());
        m_engine->SetVideoEnabled(!m_settings->PinAudioOnly());
        ApplyEqBandsFromSettings();
    }

    // Open SQLite WAL Music Library
    const QString data_dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    const QString cache_dir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    m_cover_cache_dir = cache_dir + QStringLiteral("/covers");
    QDir().mkpath(data_dir);
    QDir().mkpath(m_cover_cache_dir);

    (void)m_database->Open(data_dir + QStringLiteral("/library.db"));
    m_scanner = std::make_unique<library::LibraryScanner>(m_database.get(), m_cover_cache_dir, this);
    m_track_model = std::make_unique<library::TrackListModel>(m_database.get(), this);
    m_album_model = std::make_unique<library::AlbumListModel>(m_database.get(), this);
    m_artist_model = std::make_unique<library::ArtistListModel>(m_database.get(), this);

    connect(m_scanner.get(), &library::LibraryScanner::scanCompleted, this, [this](int) {
        RefreshLibraryViews();
    });
    RefreshLibraryViews();
    RefreshRadioStations();
    const QStringList lib_folders = m_settings->LibraryFolders();
    browseDirectory(!lib_folders.isEmpty() ? lib_folders.first() : QDir::homePath());

    // Wire playback engine signals
    connect(m_engine.get(), &media::IPlaybackEngine::stateChanged, this, [this] {
        if (IsPlaying()) {
            m_network_error_grace_timer.stop();
            m_pending_network_error.clear();
        }
        Q_EMIT playbackStateChanged();
        UpdateSleepInhibition();
        m_tray->UpdateStatus(Title(), IsPlaying());
    });
    connect(m_engine.get(), &media::IPlaybackEngine::positionMsChanged, this, [this](std::int64_t ms) {
        Q_EMIT positionMsChanged();
        m_lyrics->UpdatePlaybackPosition(ms, m_engine->DurationMs());
    });
    connect(m_engine.get(), &media::IPlaybackEngine::positionSecondsChanged, this, [this](int sec) {
        m_position_text = core::format_duration_ms(static_cast<std::int64_t>(sec) * 1000);
        Q_EMIT positionSecondChanged();
    });
    connect(m_engine.get(), &media::IPlaybackEngine::durationMsChanged, this, [this](std::int64_t dur) {
        m_duration_text = core::format_duration_ms(dur);
        Q_EMIT durationMsChanged();
    });
    connect(m_engine.get(), &media::IPlaybackEngine::seekableChanged, this, &AppController::seekableChanged);
    connect(m_engine.get(), &media::IPlaybackEngine::bufferingChanged, this, &AppController::bufferingChanged);
    connect(m_engine.get(), &media::IPlaybackEngine::bufferingMessageChanged, this, &AppController::bufferingMessageChanged);
    connect(m_engine.get(), &media::IPlaybackEngine::nonFatalNotice, this, &AppController::nonFatalNotice);
    connect(m_queue.get(), &media::PlayQueueModel::countChanged, this, &AppController::iptvChannelsChanged);
    connect(m_engine.get(), &media::IPlaybackEngine::volumeChanged, this, [this](double v) {
        m_settings->SetVolume(v);
        Q_EMIT volumeChanged();
    });
    connect(m_engine.get(), &media::IPlaybackEngine::mutedChanged, this, &AppController::mutedChanged);
    connect(m_engine.get(), &media::IPlaybackEngine::playbackRateChanged, this, &AppController::playbackRateChanged);
    connect(m_engine.get(), &media::IPlaybackEngine::tracksChanged, this, &AppController::tracksChanged);
    connect(m_engine.get(), &media::IPlaybackEngine::audioDevicesChanged, m_audio_devices.get(), &media::AudioDeviceManager::RefreshDevices);

    // Network stream error grace timer (3.5s): prevents false error popups when slow IPTV streams connect shortly after
    m_network_error_grace_timer.setSingleShot(true);
    m_network_error_grace_timer.setInterval(3500);
    connect(&m_network_error_grace_timer, &QTimer::timeout, this, [this] {
        if (!m_pending_network_error.isEmpty() && !IsPlaying()) {
            m_last_error = m_pending_network_error;
            m_pending_network_error.clear();
            Q_EMIT lastErrorChanged();
        }
    });

    connect(m_engine.get(), &media::IPlaybackEngine::errorOccurred, this, [this](const QString &msg) {
        if (m_engine && !m_engine->Source().isLocalFile()) {
            m_pending_network_error = msg;
            m_network_error_grace_timer.start();
            return;
        }
        m_last_error = msg;
        Q_EMIT lastErrorChanged();
    });

    connect(m_engine.get(), &media::IPlaybackEngine::metadataChanged, this, [this] {
        const media::MediaMetadata meta = m_engine->Metadata();
        const core::MediaKind refined = core::MediaClassifier::RefineFromStreams(m_current_fast_kind, meta.streams);

        if (refined == core::MediaKind::VIDEO && !m_settings->PinAudioOnly()) {
            SetShellMode(QStringLiteral("video"));
        } else if (refined == core::MediaKind::AUDIO && m_shell_mode == QLatin1StringView("video")) {
            SetShellMode(QStringLiteral("music"));
        }

        m_queue->UpdateCurrentMetadata(meta.title,
                                       meta.artist,
                                       meta.album,
                                       m_cover_art_url,
                                       meta.duration_ms,
                                       refined);
        Q_EMIT metadataChanged();
        UpdateSleepInhibition();
        m_tray->UpdateStatus(Title(), IsPlaying());
    });

    connect(m_engine.get(), &media::IPlaybackEngine::mediaEnded, this, [this] {
        if (!m_queue->AdvanceNext(true)) {
            m_engine->Stop();
        }
    });

    connect(m_queue.get(), &media::PlayQueueModel::currentItemActivated, this, &AppController::ActivateQueueItem);

    // Cross-platform OS media session (Linux MPRIS2 / Windows / macOS)
    m_media_session = platform::create_platform_media_session(m_engine.get(), m_queue.get(), this);
    connect(m_media_session.get(), &platform::IMediaSession::raiseRequested, this, &AppController::raiseWindowRequested);
    connect(m_media_session.get(), &platform::IMediaSession::quitRequested, this, &AppController::quitWindowRequested);
    connect(m_media_session.get(), &platform::IMediaSession::fullscreenToggled, this, &AppController::toggleFullscreenRequested);
    connect(m_media_session.get(), &platform::IMediaSession::nextRequested, this, &AppController::nextTrack);
    connect(m_media_session.get(), &platform::IMediaSession::previousRequested, this, &AppController::previousTrack);
    connect(m_media_session.get(), &platform::IMediaSession::openUriRequested, this, [this](const QUrl &url) {
        openUrls({url});
    });

    connect(m_tray.get(), &platform::TrayController::activateRequested, this, &AppController::raiseWindowRequested);
    connect(m_tray.get(), &platform::TrayController::playPauseRequested, this, &AppController::togglePlayPause);
    connect(m_tray.get(), &platform::TrayController::miniPlayerRequested, this, [this] {
        SetMiniPlayerOpen(!m_mini_player_open);
    });
}

AppController::~AppController() {
    CancelPendingPlaylistFetch();
    if (m_active_radio_reply) {
        m_active_radio_reply->abort();
    }
    if (m_scanner) {
        m_scanner->Cancel();
    }
    if (m_sleep_inhibitor) {
        m_sleep_inhibitor->SetInhibited(false);
    }
}

void AppController::SetMiniPlayerOpen(bool open) {
    if (m_mini_player_open == open) {
        return;
    }
    m_mini_player_open = open;
    Q_EMIT miniPlayerOpenChanged();
}

QString AppController::AppVersion() const {
    return QString(core::APP_VERSION);
}

void AppController::SetUseSoftwareVideo(bool sw_video) {
    m_use_software_video = sw_video;
#if DOBAR_HAS_MPV
    if (auto *mpv = dynamic_cast<media::MpvEngine *>(m_engine.get())) {
        mpv->SetSoftwareDecodeOnly(sw_video);
    }
#endif
}

void AppController::SetSubtitlesEnabled(bool enabled) {
    if (m_subtitles_enabled == enabled) {
        return;
    }
    m_subtitles_enabled = enabled;
    if (m_engine) {
        m_engine->SetSubtitlesEnabled(enabled);
    }
    Q_EMIT subtitlesEnabledChanged();
}

void AppController::toggleSubtitles() {
    SetSubtitlesEnabled(!m_subtitles_enabled);
}

bool AppController::IsBuffering() const {
    return m_fetching_playlist || (m_engine && m_engine->IsBuffering());
}

QString AppController::BufferingMessage() const {
    if (m_fetching_playlist && !m_playlist_fetch_message.isEmpty()) {
        return m_playlist_fetch_message;
    }
    if (m_engine) {
        const QString msg = m_engine->BufferingMessage();
        if (!msg.isEmpty()) {
            return msg;
        }
    }
    return QStringLiteral("Buffering stream…");
}

bool AppController::HasIptvChannels() const {
    if (!m_queue || m_queue->Count() < 2) {
        return false;
    }
    int video_or_remote = 0;
    for (const auto &item : m_queue->Items()) {
        if (item.kind == core::MediaKind::VIDEO || !item.url.isLocalFile()) {
            ++video_or_remote;
            if (video_or_remote >= 2) {
                return true;
            }
        }
    }
    return false;
}

void AppController::SetIptvGuideOpen(bool open) {
    if (m_iptv_guide_open == open) {
        return;
    }
    m_iptv_guide_open = open;
    Q_EMIT iptvGuideOpenChanged();
}

QStringList AppController::IptvGroups() const {
    QStringList groups {QStringLiteral("All")};
    if (!m_queue) {
        return groups;
    }
    QSet<QString> seen_lower;
    QStringList extras;
    for (const auto &item : m_queue->Items()) {
        if (item.group_title.isEmpty()) {
            continue;
        }
        const QStringList parts = item.group_title.split(u';', Qt::SkipEmptyParts);
        for (const QString &raw_part : parts) {
            const QString part = raw_part.trimmed();
            const QString key = part.toLower();
            if (!part.isEmpty() && !seen_lower.contains(key)) {
                seen_lower.insert(key);
                extras.append(part);
            }
        }
    }
    extras.sort(Qt::CaseInsensitive);
    groups.append(extras);
    return groups;
}

QVariantList AppController::filteredIptvChannels(const QString &group, const QString &query) const {
    QVariantList result;
    if (!m_queue) {
        return result;
    }
    static const QRegularExpression quality_re(QStringLiteral(R"(\s*\((\d{3,4}p|4K|8K|HD|SD|FHD|UHD)\)\s*)"),
                                               QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression status_re(QStringLiteral(R"(\s*\[([^\]]+)\]\s*)"));

    const QString q = query.trimmed().toLower();
    const bool filter_group = !group.isEmpty() && group != QLatin1StringView("All");
    const auto &items = m_queue->Items();
    const int cur = m_queue->CurrentIndex();
    result.reserve(static_cast<qsizetype>(items.size()));

    for (std::size_t i = 0; i < items.size(); ++i) {
        const auto &item = items[i];
        if (filter_group) {
            bool matched = false;
            for (const QString &part : item.group_title.split(u';', Qt::SkipEmptyParts)) {
                if (part.trimmed().compare(group, Qt::CaseInsensitive) == 0) {
                    matched = true;
                    break;
                }
            }
            if (!matched) {
                continue;
            }
        }
        const QString raw_title = item.title.isEmpty()
            ? (item.url.fileName().isEmpty() ? item.url.host() : item.url.fileName())
            : item.title;
        if (!q.isEmpty()
            && !raw_title.toLower().contains(q)
            && !item.group_title.toLower().contains(q)) {
            continue;
        }

        // Extract inline quality "(1080p)" and status "[Not 24/7]" tags into clean badges
        QString clean_title = raw_title;
        QString quality_badge;
        QString status_badge;
        if (const auto m = quality_re.match(clean_title); m.hasMatch()) {
            quality_badge = m.captured(1);
            clean_title.remove(quality_re);
        }
        if (const auto m = status_re.match(clean_title); m.hasMatch()) {
            status_badge = m.captured(1).trimmed();
            clean_title.remove(status_re);
        }
        clean_title = clean_title.simplified();

        result.append(QVariantMap {
            {QStringLiteral("queueIndex"), static_cast<int>(i)},
            {QStringLiteral("title"), clean_title.isEmpty() ? raw_title : clean_title},
            {QStringLiteral("groupTitle"), item.group_title},
            {QStringLiteral("qualityBadge"), quality_badge},
            {QStringLiteral("statusBadge"), status_badge},
            {QStringLiteral("coverArt"), item.cover_art_url},
            {QStringLiteral("isCurrent"), static_cast<int>(i) == cur},
        });
    }
    return result;
}

void AppController::SetVolume(double vol) {
    if (m_engine) {
        m_engine->SetVolume(vol);
    }
}

void AppController::SetMuted(bool muted) {
    if (m_engine) {
        m_engine->SetMuted(muted);
    }
}

void AppController::SetPlaybackRate(double rate) {
    if (m_engine) {
        m_engine->SetPlaybackRate(rate);
    }
}

QString AppController::Title() const {
    if (m_engine) {
        const QString t = m_engine->Metadata().title;
        if (!t.isEmpty()) {
            return t;
        }
    }
    if (const auto item = m_queue->CurrentItem()) {
        if (!item->title.isEmpty()) {
            return item->title;
        }
        return QFileInfo(item->url.toLocalFile()).completeBaseName();
    }
    return {};
}

QString AppController::Artist() const {
    if (m_engine) {
        const QString a = m_engine->Metadata().artist;
        if (!a.isEmpty()) {
            return a;
        }
    }
    if (const auto item = m_queue->CurrentItem()) {
        return item->artist;
    }
    return {};
}

QString AppController::Album() const {
    if (m_engine) {
        const QString a = m_engine->Metadata().album;
        if (!a.isEmpty()) {
            return a;
        }
    }
    if (const auto item = m_queue->CurrentItem()) {
        return item->album;
    }
    return {};
}

QString AppController::AudioBadge() const {
    if (!m_engine) {
        return {};
    }
    const auto m = m_engine->Metadata();
    return core::format_audio_badge(m.codec, m.bitrate_kbps, m.sample_rate_hz, m.bit_depth);
}

QSize AppController::VideoSize() const {
    return m_engine ? m_engine->Metadata().video_size : QSize {};
}

QVariantList AppController::TracksToVariant(const QList<media::TrackStreamInfo> &tracks) {
    QVariantList list;
    list.reserve(tracks.size());
    for (const auto &t : tracks) {
        list.append(QVariantMap {
            {QStringLiteral("id"), t.id},
            {QStringLiteral("label"), t.label},
            {QStringLiteral("language"), t.language},
            {QStringLiteral("codec"), t.codec},
            {QStringLiteral("selected"), t.selected},
        });
    }
    return list;
}

QVariantList AppController::AudioTracksVariant() const {
    return m_engine ? TracksToVariant(m_engine->AudioTracks()) : QVariantList {};
}

QVariantList AppController::SubtitleTracksVariant() const {
    return m_engine ? TracksToVariant(m_engine->SubtitleTracks()) : QVariantList {};
}

QVariantList AppController::VideoTracksVariant() const {
    return m_engine ? TracksToVariant(m_engine->VideoTracks()) : QVariantList {};
}

void AppController::SetSearchQuery(const QString &query) {
    if (m_search_query == query) {
        return;
    }
    m_search_query = query;
    Q_EMIT searchQueryChanged();
    RefreshLibraryViews();
}

void AppController::openUrls(const QList<QUrl> &urls) {
    if (urls.isEmpty()) {
        return;
    }
    CancelPendingPlaylistFetch();

    // Single remote IPTV / Internet Radio playlist (.m3u, .m3u8, .pls, .xspf): inspect asynchronously
    if (urls.size() == 1) {
        const auto validated = core::validate_media_url(urls.first(), false);
        if (validated && !validated->isLocalFile()) {
            const QString lower_url = validated->toString().toLower();
            const QString path_lower = validated->path().toLower();
            const bool maybe_playlist = path_lower.endsWith(QLatin1StringView(".m3u"))
                || path_lower.endsWith(QLatin1StringView(".m3u8"))
                || path_lower.endsWith(QLatin1StringView(".pls"))
                || path_lower.endsWith(QLatin1StringView(".xspf"))
                || lower_url.contains(QLatin1StringView("type=m3u"))
                || lower_url.contains(QLatin1StringView("output=m3u"));
            if (maybe_playlist && (validated->scheme() == QLatin1StringView("http")
                                   || validated->scheme() == QLatin1StringView("https"))) {
                FetchRemoteIptvPlaylist(*validated);
                return;
            }
        }
    }

    std::vector<media::QueueItem> items;
    int start_index = 0;
    bool loaded_local_playlist = false;

    for (const QUrl &raw_url : urls) {
        const auto validated = core::validate_media_url(raw_url, false);
        if (!validated) {
            m_last_error = core::validation_error_to_string(validated.error());
            Q_EMIT lastErrorChanged();
            continue;
        }

        const QUrl &url = *validated;
        if (url.isLocalFile()) {
            const QFileInfo fi(url.toLocalFile());
            if (fi.isDir()) {
                QDir dir(fi.absoluteFilePath());
                const auto entries = dir.entryInfoList(QDir::Files | QDir::Readable, QDir::Name);
                for (const QFileInfo &entry : entries) {
                    if (core::MediaClassifier::IsSupportedMediaExtension(entry.suffix())) {
                        media::QueueItem q;
                        q.url = QUrl::fromLocalFile(entry.absoluteFilePath());
                        q.title = entry.completeBaseName();
                        q.kind = core::MediaClassifier::ClassifyUrlFast(q.url);
                        items.push_back(std::move(q));
                    }
                }
                continue;
            }

            m_settings->SetLastFolder(fi.absolutePath());
            if (core::MediaClassifier::IsPlaylistExtension(fi.suffix())) {
                const auto parsed = media::PlaylistIo::LoadFromFile(fi.absoluteFilePath());
                if (parsed) {
                    items.insert(items.end(), parsed->begin(), parsed->end());
                    loaded_local_playlist = true;
                } else {
                    m_last_error = parsed.error();
                    Q_EMIT lastErrorChanged();
                }
                continue;
            }

            // Auto-queue sibling audio files when opening a single audio file
            const core::MediaKind kind = core::MediaClassifier::ClassifyUrlFast(url);
            if (urls.size() == 1 && kind == core::MediaKind::AUDIO && m_settings->AutoQueueFolder()) {
                QDir dir(fi.absolutePath());
                const auto siblings = dir.entryInfoList(QDir::Files | QDir::Readable, QDir::Name);
                for (const QFileInfo &s : siblings) {
                    if (!core::MediaClassifier::IsAudioExtension(s.suffix())) {
                        continue;
                    }
                    if (s.absoluteFilePath() == fi.absoluteFilePath()) {
                        start_index = static_cast<int>(items.size());
                    }
                    media::QueueItem q;
                    q.url = QUrl::fromLocalFile(s.absoluteFilePath());
                    q.title = s.completeBaseName();
                    q.kind = core::MediaKind::AUDIO;
                    items.push_back(std::move(q));
                }
                if (!items.empty()) {
                    continue;
                }
            }
        }

        media::QueueItem item;
        item.url = url;
        item.title = url.isLocalFile() ? QFileInfo(url.toLocalFile()).completeBaseName() : url.fileName();
        item.kind = core::MediaClassifier::ClassifyUrlFast(url);
        items.push_back(std::move(item));
    }

    if (!items.empty()) {
        clearError();
        m_queue->SetItems(std::move(items), start_index);
        if (loaded_local_playlist && HasIptvChannels()) {
            SetIptvGuideOpen(true);
        } else {
            SetIptvGuideOpen(false);
        }
    }
}

void AppController::CancelPendingPlaylistFetch() {
    ++m_playlist_req_seq;
    if (m_active_playlist_reply) {
        m_active_playlist_reply->abort();
        m_active_playlist_reply.clear();
    }
    if (m_fetching_playlist) {
        m_fetching_playlist = false;
        m_playlist_fetch_message.clear();
        Q_EMIT bufferingChanged();
        Q_EMIT bufferingMessageChanged();
    }
}

void AppController::FetchRemoteIptvPlaylist(const QUrl &url) {
    CancelPendingPlaylistFetch();
    const std::uint64_t req_seq = m_playlist_req_seq;
    clearError();
    if (!m_settings->PinAudioOnly()) {
        SetShellMode(QStringLiteral("video"));
    }
    m_fetching_playlist = true;
    m_playlist_fetch_message = QStringLiteral("Loading IPTV channels…");
    Q_EMIT bufferingChanged();
    Q_EMIT bufferingMessageChanged();

    QNetworkRequest req(url);
    req.setTransferTimeout(12000);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Dobar/") + QString(core::APP_VERSION));

    QNetworkReply *reply = m_net_manager->get(req);
    m_active_playlist_reply = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply, url, req_seq] {
        reply->deleteLater();
        if (m_active_playlist_reply == reply) {
            m_active_playlist_reply.clear();
        }
        if (req_seq != m_playlist_req_seq) {
            return;
        }
        m_fetching_playlist = false;
        m_playlist_fetch_message.clear();
        Q_EMIT bufferingChanged();
        Q_EMIT bufferingMessageChanged();

        if (reply->error() != QNetworkReply::NoError) {
            // Fall back to libmpv's 5-retry network engine so user gets full retry + classified error
            PlaySingleRemoteUrl(url);
            return;
        }

        // Guard against oversized responses (cap at 12 MiB)
        constexpr qint64 MAX_PLAYLIST_BYTES = 12 * 1024 * 1024;
        const QByteArray raw = reply->read(MAX_PLAYLIST_BYTES);
        const QString text = QString::fromUtf8(raw);
        const QString path_lower = url.path().toLower();

        if (path_lower.endsWith(QLatin1StringView(".pls"))
            || text.trimmed().startsWith(QLatin1StringView("[playlist]"), Qt::CaseInsensitive)) {
            auto pls_items = media::PlaylistIo::ParsePlsContent(text);
            if (!pls_items.empty()) {
                m_queue->SetItems(std::move(pls_items), 0);
                SetIptvGuideOpen(HasIptvChannels());
                return;
            }
            PlaySingleRemoteUrl(url);
            return;
        }

        if (path_lower.endsWith(QLatin1StringView(".xspf"))
            || text.contains(QLatin1StringView("<playlist"), Qt::CaseInsensitive)) {
            auto xspf_items = media::PlaylistIo::ParseXspfContent(text);
            if (!xspf_items.empty()) {
                m_queue->SetItems(std::move(xspf_items), 0);
                SetIptvGuideOpen(HasIptvChannels());
                return;
            }
            PlaySingleRemoteUrl(url);
            return;
        }

        auto parsed = media::PlaylistIo::ParseM3uContent(text);
        if (parsed.is_hls_master || parsed.items.size() <= 1) {
            // Single adaptive-bitrate HLS stream: libmpv automatically picks the best quality stream
            PlaySingleRemoteUrl(url);
            return;
        }

        // Multi-channel IPTV playlist: populate queue with logos/groups and open clickable channel grid
        m_queue->SetItems(std::move(parsed.items), 0);
        SetIptvGuideOpen(true);
    });
}

void AppController::PlaySingleRemoteUrl(const QUrl &url) {
    media::QueueItem item;
    item.url = url;
    item.title = url.fileName().isEmpty() ? url.host() : url.fileName();
    item.kind = core::MediaClassifier::ClassifyUrlFast(url);
    SetIptvGuideOpen(false);
    m_queue->SetItems({std::move(item)}, 0);
}

void AppController::openUserInput(const QString &raw_input) {
    const auto resolved = core::resolve_user_media_input(raw_input, QDir::currentPath(), false);
    if (!resolved) {
        m_last_error = core::validation_error_to_string(resolved.error());
        Q_EMIT lastErrorChanged();
        return;
    }
    openUrls({*resolved});
}

void AppController::openMusicLibrary() {
    SetShellMode(QStringLiteral("music"));
    if (m_total_tracks == 0 && !m_scanner->IsScanning()) {
        rescanLibrary();
    }
}

void AppController::returnToWelcome() {
    SetShellMode(QStringLiteral("welcome"));
}

void AppController::togglePinAudioOnly() {
    const bool next = !m_settings->PinAudioOnly();
    m_settings->SetPinAudioOnly(next);
    if (m_engine) {
        m_engine->SetVideoEnabled(!next);
    }
    if (next && m_shell_mode == QLatin1StringView("video")) {
        SetShellMode(QStringLiteral("music"));
    } else if (!next && m_current_fast_kind == core::MediaKind::VIDEO) {
        SetShellMode(QStringLiteral("video"));
    }
}

void AppController::togglePlayPause() {
    if (!m_engine) {
        return;
    }
    if (IsPlaying()) {
        m_engine->Pause();
    } else if (IsStopped()) {
        // Replay from beginning when stopped or after reaching end of video/track
        if (const auto item = m_queue->CurrentItem()) {
            ActivateQueueItem(*item);
        }
    } else {
        m_engine->Play();
    }
}

void AppController::play() {
    if (!m_engine) {
        return;
    }
    if (IsStopped()) {
        if (const auto item = m_queue->CurrentItem()) {
            ActivateQueueItem(*item);
            return;
        }
    }
    m_engine->Play();
}

void AppController::pause() {
    if (m_engine) {
        m_engine->Pause();
    }
}

void AppController::stop() {
    if (m_engine) {
        m_engine->Stop();
    }
}

void AppController::nextTrack() {
    (void)m_queue->AdvanceNext(false);
}

void AppController::previousTrack() {
    if (m_engine && m_engine->PositionMs() > 3000) {
        m_engine->Seek(0);
        return;
    }
    (void)m_queue->GoPrevious();
}

void AppController::seekMs(qint64 position_ms) {
    if (m_engine) {
        m_engine->Seek(position_ms);
    }
}

void AppController::seekRelativeMs(qint64 delta_ms) {
    if (m_engine) {
        m_engine->Seek(m_engine->PositionMs() + delta_ms);
    }
}

void AppController::playQueueIndex(int index) {
    (void)m_queue->SelectIndex(index);
}

void AppController::selectAudioTrack(int track_id) {
    if (m_engine) {
        m_engine->SelectAudioTrack(track_id);
    }
}

void AppController::selectSubtitleTrack(int track_id) {
    if (m_engine) {
        m_engine->SelectSubtitleTrack(track_id);
    }
}

void AppController::selectVideoTrack(int track_id) {
    if (m_engine) {
        m_engine->SelectVideoTrack(track_id);
    }
}

void AppController::setVideoSink(QObject *sink_obj) {
#if !DOBAR_HAS_MPV
    if (m_engine) {
        m_engine->SetVideoSink(qobject_cast<QVideoSink *>(sink_obj));
    }
#else
    Q_UNUSED(sink_obj)
#endif
}

void AppController::setReplayGainMode(const QString &mode) {
    m_settings->SetReplayGainMode(mode);
    if (m_engine) {
        m_engine->SetReplayGainMode(mode);
    }
}

void AppController::applyEqPreset(const QString &preset_name) {
    m_settings->SetEqPreset(preset_name);
    const auto bands = media::AudioDeviceManager::PresetBands(preset_name);
    QVariantList list;
    list.reserve(10);
    for (double b : bands) {
        list.append(b);
    }
    m_settings->SetEqBands(list);
    if (m_engine) {
        m_engine->SetEqualizerBands(bands);
    }
}

void AppController::setEqBand(int band_index, double gain_db) {
    if (band_index < 0 || band_index >= 10) {
        return;
    }
    QVariantList list = m_settings->EqBands();
    if (list.size() != 10) {
        return;
    }
    list[band_index] = std::clamp(gain_db, -12.0, 12.0);
    m_settings->SetEqPreset(QStringLiteral("Custom"));
    m_settings->SetEqBands(list);
    ApplyEqBandsFromSettings();
}

void AppController::setAudioDevice(const QString &device_id) {
    m_audio_devices->SetCurrentDeviceId(device_id);
    if (m_engine) {
        m_engine->SetAudioDevice(device_id);
    }
}

void AppController::rescanLibrary() {
    if (m_scanner) {
        m_scanner->StartScan(m_settings->LibraryFolders());
    }
}

void AppController::setTrackListMode(const QString &mode) {
    if (m_track_list_mode == mode && m_genre_filter.isEmpty() && m_artist_filter.isEmpty() && m_album_filter.isEmpty()) {
        RefreshLibraryViews();
        return;
    }
    m_track_list_mode = mode;
    m_artist_filter.clear();
    m_album_filter.clear();
    if (!m_genre_filter.isEmpty()) {
        m_genre_filter.clear();
        Q_EMIT activeGenreChanged();
    }
    RefreshLibraryViews();
}

void AppController::filterByArtist(const QString &artist) {
    m_track_list_mode = QStringLiteral("all");
    m_artist_filter = artist;
    m_album_filter.clear();
    if (!m_genre_filter.isEmpty()) {
        m_genre_filter.clear();
        Q_EMIT activeGenreChanged();
    }
    RefreshLibraryViews();
}

void AppController::filterByAlbum(const QString &album) {
    m_track_list_mode = QStringLiteral("all");
    m_album_filter = album;
    if (!m_genre_filter.isEmpty()) {
        m_genre_filter.clear();
        Q_EMIT activeGenreChanged();
    }
    RefreshLibraryViews();
}

void AppController::filterByGenre(const QString &genre) {
    m_track_list_mode = QStringLiteral("all");
    m_artist_filter.clear();
    m_album_filter.clear();
    m_genre_filter = genre;
    Q_EMIT activeGenreChanged();
    RefreshLibraryViews();
}

void AppController::clearLibraryFilters() {
    m_track_list_mode = QStringLiteral("all");
    m_artist_filter.clear();
    m_album_filter.clear();
    if (!m_genre_filter.isEmpty()) {
        m_genre_filter.clear();
        Q_EMIT activeGenreChanged();
    }
    m_search_query.clear();
    Q_EMIT searchQueryChanged();
    RefreshLibraryViews();
}

QVariantList AppController::FileRoots() const {
    QVariantList roots;
    QSet<QString> seen;

    auto add_root = [&](const QString &label, const QString &path, const QString &kind) {
        const QString clean = QDir::cleanPath(path);
        if (clean.isEmpty() || seen.contains(clean) || !QDir(clean).exists()) {
            return;
        }
        seen.insert(clean);
        roots.append(QVariantMap {
            {QStringLiteral("label"), label},
            {QStringLiteral("path"), clean},
            {QStringLiteral("kind"), kind},
        });
    };

    for (const QString &folder : m_settings->LibraryFolders()) {
        const QString name = QFileInfo(folder).fileName();
        add_root(name.isEmpty() ? QStringLiteral("Music") : name, folder, QStringLiteral("music"));
    }
    add_root(QStringLiteral("Home"), QDir::homePath(), QStringLiteral("home"));

    // Mounted external USB / HDD / removable volumes (Linux /run/media & /media, macOS /Volumes, Windows drives)
    for (const QStorageInfo &vol : QStorageInfo::mountedVolumes()) {
        if (!vol.isValid() || !vol.isReady() || vol.isRoot()) {
            continue;
        }
        const QString root_path = vol.rootPath();
#if defined(Q_OS_LINUX)
        if (!root_path.startsWith(QLatin1StringView("/run/media/"))
            && !root_path.startsWith(QLatin1StringView("/media/"))
            && !root_path.startsWith(QLatin1StringView("/mnt/"))) {
            continue;
        }
#elif defined(Q_OS_MACOS)
        if (!root_path.startsWith(QLatin1StringView("/Volumes/"))) {
            continue;
        }
#endif
        QString label = vol.displayName();
        if (label.isEmpty() || label == root_path) {
            label = QFileInfo(root_path).fileName();
        }
        if (label.isEmpty()) {
            label = root_path;
        }
        add_root(label, root_path, QStringLiteral("drive"));
    }

    return roots;
}

void AppController::browseDirectory(const QString &dir_path) {
    const QString target = dir_path.isEmpty() ? QDir::homePath() : QDir::cleanPath(dir_path);
    QDir dir(target);
    if (!dir.exists()) {
        return;
    }

    m_current_browse_dir = dir.absolutePath();
    m_file_entries.clear();

    const auto entries = dir.entryInfoList(
        QDir::Dirs | QDir::Files | QDir::NoDotAndDotDot | QDir::Readable,
        QDir::DirsFirst | QDir::Name | QDir::IgnoreCase);

    for (const QFileInfo &fi : entries) {
        if (fi.isDir()) {
            m_file_entries.append(QVariantMap {
                {QStringLiteral("name"), fi.fileName()},
                {QStringLiteral("path"), fi.absoluteFilePath()},
                {QStringLiteral("isDir"), true},
                {QStringLiteral("isAudio"), false},
                {QStringLiteral("isVideo"), false},
                {QStringLiteral("sizeText"), QStringLiteral("Folder")},
            });
            continue;
        }
        const QString ext = fi.suffix().toLower();
        const bool is_audio = core::MediaClassifier::IsAudioExtension(ext);
        const bool is_video = core::MediaClassifier::IsVideoExtension(ext);
        const bool is_playlist = core::MediaClassifier::IsPlaylistExtension(ext);
        if (!is_audio && !is_video && !is_playlist) {
            continue;
        }
        const qint64 bytes = fi.size();
        QString size_text;
        if (bytes >= 1024 * 1024 * 1024) {
            size_text = QStringLiteral("%1 GiB").arg(static_cast<double>(bytes) / (1024.0 * 1024.0 * 1024.0), 0, 'f', 1);
        } else if (bytes >= 1024 * 1024) {
            size_text = QStringLiteral("%1 MiB").arg(static_cast<double>(bytes) / (1024.0 * 1024.0), 0, 'f', 1);
        } else {
            size_text = QStringLiteral("%1 KiB").arg(std::max<qint64>(1, bytes / 1024));
        }

        m_file_entries.append(QVariantMap {
            {QStringLiteral("name"), fi.fileName()},
            {QStringLiteral("path"), fi.absoluteFilePath()},
            {QStringLiteral("isDir"), false},
            {QStringLiteral("isAudio"), is_audio},
            {QStringLiteral("isVideo"), is_video},
            {QStringLiteral("sizeText"), size_text},
        });
    }

    Q_EMIT filesBrowserChanged();
}

void AppController::browseParentDirectory() {
    QDir dir(m_current_browse_dir);
    if (dir.cdUp()) {
        browseDirectory(dir.absolutePath());
    }
}

void AppController::playFolder(const QString &dir_path) {
    const QString target = dir_path.isEmpty() ? m_current_browse_dir : dir_path;
    if (target.isEmpty()) {
        return;
    }
    openUrls({QUrl::fromLocalFile(target)});
}

bool AppController::addRadioStation(const QString &name,
                                    const QString &url,
                                    const QString &genre,
                                    const QString &country,
                                    const QString &logo_url) {
    const auto validated = core::resolve_user_media_input(url, QDir::currentPath(), false);
    if (!validated || validated->isLocalFile()) {
        m_last_error = QStringLiteral("Please enter a valid internet radio stream URL (http/https/rtsp/etc.).");
        Q_EMIT lastErrorChanged();
        return false;
    }
    library::RadioStationRecord rec {
        .id = 0,
        .name = name.trimmed().isEmpty() ? validated->host() : name.trimmed(),
        .url = validated->toString(),
        .genre = genre.trimmed(),
        .country = country.trimmed(),
        .logo_url = logo_url.trimmed(),
    };
    const bool ok = m_database && m_database->UpsertRadioStation(rec);
    if (ok) {
        RefreshRadioStations();
    }
    return ok;
}

bool AppController::updateRadioStation(qint64 id,
                                       const QString &name,
                                       const QString &url,
                                       const QString &genre,
                                       const QString &country,
                                       const QString &logo_url) {
    const auto validated = core::resolve_user_media_input(url, QDir::currentPath(), false);
    if (!validated || validated->isLocalFile()) {
        m_last_error = QStringLiteral("Please enter a valid internet radio stream URL.");
        Q_EMIT lastErrorChanged();
        return false;
    }
    library::RadioStationRecord rec {
        .id = id,
        .name = name.trimmed().isEmpty() ? validated->host() : name.trimmed(),
        .url = validated->toString(),
        .genre = genre.trimmed(),
        .country = country.trimmed(),
        .logo_url = logo_url.trimmed(),
    };
    const bool ok = m_database && m_database->UpdateRadioStation(rec);
    if (ok) {
        RefreshRadioStations();
    }
    return ok;
}

bool AppController::deleteRadioStation(qint64 id) {
    const bool ok = m_database && m_database->DeleteRadioStation(id);
    if (ok) {
        RefreshRadioStations();
    }
    return ok;
}

void AppController::playRadioStation(const QString &url, const QString &name, const QString &logo_url) {
    CancelPendingPlaylistFetch();
    const auto validated = core::resolve_user_media_input(url, QDir::currentPath(), false);
    if (!validated) {
        m_last_error = core::validation_error_to_string(validated.error());
        Q_EMIT lastErrorChanged();
        return;
    }
    clearError();
    media::QueueItem item;
    item.url = *validated;
    item.title = name.trimmed().isEmpty() ? validated->host() : name.trimmed();
    item.artist = QStringLiteral("Internet Radio");
    item.cover_art_url = logo_url.trimmed();
    item.kind = core::MediaKind::AUDIO;
    SetIptvGuideOpen(false);
    m_queue->SetItems({std::move(item)}, 0);
}

int AppController::importRadioPlaylist(const QUrl &file_url) {
    const QString local = file_url.isLocalFile() ? file_url.toLocalFile() : file_url.toString();
    const auto parsed = media::PlaylistIo::LoadFromFile(local);
    if (!parsed) {
        m_last_error = parsed.error();
        Q_EMIT lastErrorChanged();
        return 0;
    }
    int added = 0;
    for (const auto &item : *parsed) {
        if (item.url.isLocalFile()) {
            continue;
        }
        library::RadioStationRecord rec {
            .id = 0,
            .name = item.title.isEmpty() ? item.url.host() : item.title,
            .url = item.url.toString(),
            .genre = item.group_title,
            .country = {},
            .logo_url = item.cover_art_url,
        };
        if (m_database && m_database->UpsertRadioStation(rec)) {
            ++added;
        }
    }
    RefreshRadioStations();
    return added;
}

void AppController::searchOnlineRadio(const QString &query) {
    ++m_radio_req_seq;
    const std::uint64_t req_seq = m_radio_req_seq;
    if (m_active_radio_reply) {
        m_active_radio_reply->abort();
        m_active_radio_reply.clear();
    }

    const QString q = query.trimmed();
    if (q.isEmpty()) {
        m_online_radio_results.clear();
        m_radio_searching = false;
        Q_EMIT onlineRadioChanged();
        return;
    }

    m_radio_searching = true;
    Q_EMIT onlineRadioChanged();

    QUrl api_url(QStringLiteral("https://de1.api.radio-browser.info/json/stations/search"));
    QUrlQuery params;
    params.addQueryItem(QStringLiteral("name"), q);
    params.addQueryItem(QStringLiteral("limit"), QStringLiteral("30"));
    params.addQueryItem(QStringLiteral("hidebroken"), QStringLiteral("true"));
    params.addQueryItem(QStringLiteral("order"), QStringLiteral("clickcount"));
    params.addQueryItem(QStringLiteral("reverse"), QStringLiteral("true"));
    api_url.setQuery(params);

    QNetworkRequest req(api_url);
    req.setTransferTimeout(10000);
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Dobar/") + QString(core::APP_VERSION));

    QNetworkReply *reply = m_net_manager->get(req);
    m_active_radio_reply = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply, req_seq] {
        reply->deleteLater();
        if (m_active_radio_reply == reply) {
            m_active_radio_reply.clear();
        }
        if (req_seq != m_radio_req_seq) {
            return;
        }
        m_radio_searching = false;
        m_online_radio_results.clear();

        if (reply->error() == QNetworkReply::NoError) {
            const QJsonDocument doc = QJsonDocument::fromJson(reply->read(2 * 1024 * 1024));
            if (doc.isArray()) {
                for (const QJsonValue &val : doc.array()) {
                    const QJsonObject obj = val.toObject();
                    const QString stream_url = obj.value(QStringLiteral("url_resolved")).toString().trimmed();
                    const QString fallback_url = obj.value(QStringLiteral("url")).toString().trimmed();
                    const QString final_url = stream_url.isEmpty() ? fallback_url : stream_url;
                    if (final_url.isEmpty()) {
                        continue;
                    }
                    const QUrl parsed_url(final_url);
                    if (!parsed_url.isValid() || (parsed_url.scheme() != QLatin1StringView("http")
                                                  && parsed_url.scheme() != QLatin1StringView("https"))) {
                        continue;
                    }
                    m_online_radio_results.append(QVariantMap {
                        {QStringLiteral("name"), obj.value(QStringLiteral("name")).toString().trimmed()},
                        {QStringLiteral("url"), final_url},
                        {QStringLiteral("genre"), obj.value(QStringLiteral("tags")).toString().section(u',', 0, 1).trimmed()},
                        {QStringLiteral("country"), obj.value(QStringLiteral("country")).toString().trimmed()},
                        {QStringLiteral("bitrate"), obj.value(QStringLiteral("bitrate")).toInt()},
                        {QStringLiteral("logoUrl"), obj.value(QStringLiteral("favicon")).toString().trimmed()},
                    });
                }
            }
        }
        Q_EMIT onlineRadioChanged();
    });
}

void AppController::playTrackAt(int row) {
    CancelPendingPlaylistFetch();
    const auto &records = m_track_model->Records();
    if (row < 0 || row >= static_cast<int>(records.size())) {
        return;
    }
    std::vector<media::QueueItem> items;
    items.reserve(records.size());
    for (const auto &r : records) {
        items.push_back(media::QueueItem {
            .url = QUrl::fromLocalFile(r.path),
            .title = r.title,
            .artist = r.artist,
            .album = r.album,
            .group_title = {},
            .cover_art_url = r.cover_art_path.isEmpty() ? QString {} : QUrl::fromLocalFile(r.cover_art_path).toString(),
            .duration_ms = r.duration_ms,
            .kind = core::MediaKind::AUDIO,
        });
    }
    m_queue->SetItems(std::move(items), row);
}

void AppController::playAlbum(const QString &album_name) {
    CancelPendingPlaylistFetch();
    const auto records = m_database->QueryTracks({}, {}, album_name, {});
    if (records.empty()) {
        return;
    }
    std::vector<media::QueueItem> items;
    items.reserve(records.size());
    for (const auto &r : records) {
        items.push_back(media::QueueItem {
            .url = QUrl::fromLocalFile(r.path),
            .title = r.title,
            .artist = r.artist,
            .album = r.album,
            .group_title = {},
            .cover_art_url = r.cover_art_path.isEmpty() ? QString {} : QUrl::fromLocalFile(r.cover_art_path).toString(),
            .duration_ms = r.duration_ms,
            .kind = core::MediaKind::AUDIO,
        });
    }
    m_queue->SetItems(std::move(items), 0);
}

void AppController::playArtist(const QString &artist_name) {
    CancelPendingPlaylistFetch();
    const auto records = m_database->QueryTracks({}, artist_name, {}, {});
    if (records.empty()) {
        return;
    }
    std::vector<media::QueueItem> items;
    items.reserve(records.size());
    for (const auto &r : records) {
        items.push_back(media::QueueItem {
            .url = QUrl::fromLocalFile(r.path),
            .title = r.title,
            .artist = r.artist,
            .album = r.album,
            .group_title = {},
            .cover_art_url = r.cover_art_path.isEmpty() ? QString {} : QUrl::fromLocalFile(r.cover_art_path).toString(),
            .duration_ms = r.duration_ms,
            .kind = core::MediaKind::AUDIO,
        });
    }
    m_queue->SetItems(std::move(items), 0);
}

bool AppController::saveQueueToM3u8(const QUrl &file_url) {
    const QString path = file_url.isLocalFile() ? file_url.toLocalFile() : file_url.toString();
    const auto res = media::PlaylistIo::SaveM3u8(path, m_queue->Items());
    if (!res) {
        m_last_error = res.error();
        Q_EMIT lastErrorChanged();
        return false;
    }
    return true;
}

void AppController::clearError() {
    if (!m_last_error.isEmpty()) {
        m_last_error.clear();
        Q_EMIT lastErrorChanged();
    }
}

void AppController::quitApplication() {
    if (m_quitting) {
        return;
    }
    m_quitting = true;
    Q_EMIT quittingChanged();

    if (m_scanner) {
        m_scanner->Cancel();
    }
    if (m_sleep_inhibitor) {
        m_sleep_inhibitor->SetInhibited(false);
    }
    if (m_engine) {
        m_engine->Stop();
    }
    QCoreApplication::quit();
}

QRect AppController::geometryForShell(const QString &shell) const {
    if (shell == QLatin1StringView("video")) {
        return m_settings->VideoWindowGeometry();
    }
    return m_settings->MusicWindowGeometry();
}

void AppController::saveGeometryForShell(const QString &shell, int x, int y, int width, int height) {
    const QRect rect(x, y, width, height);
    if (shell == QLatin1StringView("video")) {
        m_settings->SaveVideoWindowGeometry(rect);
    } else if (shell == QLatin1StringView("music")) {
        m_settings->SaveMusicWindowGeometry(rect);
    }
}

void AppController::notifyWindowFullscreen(bool fullscreen) {
    if (m_media_session) {
        m_media_session->SetFullscreenState(fullscreen);
    }
}

void AppController::SetShellMode(const QString &mode) {
    if (m_shell_mode == mode) {
        return;
    }
    m_shell_mode = mode;
    Q_EMIT shellModeChanged(m_shell_mode);
    UpdateSleepInhibition();
}

void AppController::ActivateQueueItem(const media::QueueItem &item) {
    m_current_fast_kind = item.kind != core::MediaKind::UNKNOWN
        ? item.kind
        : core::MediaClassifier::ClassifyUrlFast(item.url);

    // Chameleon Shell Morphing: Audio -> MusicShell (Elisa UI), Video -> VideoShell (Dragon UI)
    if (m_current_fast_kind == core::MediaKind::VIDEO && !m_settings->PinAudioOnly()) {
        SetShellMode(QStringLiteral("video"));
    } else {
        SetShellMode(QStringLiteral("music"));
    }

    // Resolve cached cover art and zero-CPU pre-blurred ambient backdrop
    m_cover_art_url = item.cover_art_url;
    if (m_cover_art_url.isEmpty() && item.url.isLocalFile() && m_current_fast_kind == core::MediaKind::AUDIO) {
        const auto rec = library::LibraryScanner::ReadTrackMetadata(item.url.toLocalFile(), m_cover_cache_dir);
        if (!rec.cover_art_path.isEmpty()) {
            m_cover_art_url = QUrl::fromLocalFile(rec.cover_art_path).toString();
        }
    }
    m_ambient_backdrop_url = build_ambient_backdrop(m_cover_art_url, m_cover_cache_dir);

    m_lyrics->LoadForMedia(item.url);
    m_settings->recordRecentFile(item.url.toString());
    if (item.url.isLocalFile() && m_database && m_database->IsOpen()) {
        m_database->RecordPlay(item.url.toLocalFile());
        if (m_track_list_mode == QLatin1StringView("recent")
            || m_track_list_mode == QLatin1StringView("frequent")) {
            RefreshLibraryViews();
        }
    }

    if (m_engine) {
        m_engine->SetVideoEnabled(!m_settings->PinAudioOnly());
        m_engine->Load(item.url);
        m_engine->Play();
        if (const auto next = m_queue->PeekNextItem()) {
            m_engine->PreloadNext(next->url);
        }
    }

    Q_EMIT metadataChanged();
}

void AppController::ApplyEqBandsFromSettings() {
    if (!m_engine) {
        return;
    }
    const QVariantList list = m_settings->EqBands();
    std::array<double, 10> bands {};
    for (int i = 0; i < 10 && i < list.size(); ++i) {
        bands[static_cast<std::size_t>(i)] = list[i].toDouble();
    }
    m_engine->SetEqualizerBands(bands);
}

void AppController::RefreshLibraryViews() {
    if (!m_database || !m_database->IsOpen()) {
        return;
    }
    m_track_model->Refresh(m_search_query, m_artist_filter, m_album_filter, m_genre_filter, m_track_list_mode);
    m_album_model->Refresh(m_search_query, m_artist_filter);
    m_artist_model->Refresh(m_search_query);

    m_genres.clear();
    const auto genre_rows = m_database->QueryGenres();
    m_genres.reserve(static_cast<qsizetype>(genre_rows.size()));
    for (const auto &g : genre_rows) {
        m_genres.append(QVariantMap {
            {QStringLiteral("name"), g.name},
            {QStringLiteral("trackCount"), g.track_count},
        });
    }

    m_total_tracks = m_database->TrackCount();
    m_total_albums = m_database->AlbumCount();
    m_total_artists = m_database->ArtistCount();
    Q_EMIT libraryStatsChanged();
}

void AppController::RefreshRadioStations() {
    m_radio_stations.clear();
    if (!m_database || !m_database->IsOpen()) {
        Q_EMIT radioStationsChanged();
        return;
    }
    const auto rows = m_database->QueryRadioStations();
    m_radio_stations.reserve(static_cast<qsizetype>(rows.size()));
    for (const auto &s : rows) {
        m_radio_stations.append(QVariantMap {
            {QStringLiteral("id"), static_cast<qint64>(s.id)},
            {QStringLiteral("name"), s.name},
            {QStringLiteral("url"), s.url},
            {QStringLiteral("genre"), s.genre},
            {QStringLiteral("country"), s.country},
            {QStringLiteral("logoUrl"), s.logo_url},
        });
    }
    Q_EMIT radioStationsChanged();
}

void AppController::UpdateSleepInhibition() {
    if (!m_sleep_inhibitor) {
        return;
    }
    const bool inhibit = (m_shell_mode == QLatin1StringView("video")) && IsPlaying();
    m_sleep_inhibitor->SetInhibited(inhibit, QStringLiteral("Playing video in Dobar"));
}

} // namespace dobar::ui
