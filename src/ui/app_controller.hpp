// /////////////////////////////////////////////////////////////////////////////
// Name:        src/ui/app_controller.hpp
// Purpose:     Central C++23 orchestrator for Tri-Shell UI, playback & library
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-15
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

#pragma once

// SPDX-License-Identifier: GPL-3.0-or-later

#include "core/i18n_manager.hpp"
#include "core/settings_store.hpp"
#include "library/library_database.hpp"
#include "library/library_models.hpp"
#include "library/library_scanner.hpp"
#include "media/audio_device_manager.hpp"
#include "media/i_playback_engine.hpp"
#include "media/lyrics_engine.hpp"
#include "media/play_queue_model.hpp"
#include "platform/i_media_session.hpp"
#include "platform/sleep_inhibitor.hpp"
#include "platform/tray_controller.hpp"
#include "ui/mdl_theme.hpp"

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QObject>
#include <QPointer>
#include <QRect>
#include <QSize>
#include <QStringList>
#include <QTimer>
#include <QUrl>
#include <QVariantList>

#include <memory>

class QVideoSink;

namespace dobar::ui {

class AppController : public QObject {
    Q_OBJECT

    // Exposed sub-controllers & models
    Q_PROPERTY(dobar::core::SettingsStore *settings READ Settings CONSTANT)
    Q_PROPERTY(dobar::core::I18nManager *i18n READ I18n CONSTANT)
    Q_PROPERTY(dobar::ui::MdlTheme *theme READ Theme CONSTANT)
    Q_PROPERTY(dobar::media::PlayQueueModel *queue READ Queue CONSTANT)
    Q_PROPERTY(dobar::media::AudioDeviceManager *audioDevices READ AudioDevices CONSTANT)
    Q_PROPERTY(dobar::media::LyricsEngine *lyrics READ Lyrics CONSTANT)
    Q_PROPERTY(dobar::library::LibraryScanner *scanner READ Scanner CONSTANT)
    Q_PROPERTY(dobar::library::TrackListModel *trackModel READ TrackModel CONSTANT)
    Q_PROPERTY(dobar::library::AlbumListModel *albumModel READ AlbumModel CONSTANT)
    Q_PROPERTY(dobar::library::ArtistListModel *artistModel READ ArtistModel CONSTANT)

    // Chameleon Tri-Shell state ("welcome" | "music" | "video")
    Q_PROPERTY(QString shellMode READ ShellMode NOTIFY shellModeChanged)
    Q_PROPERTY(bool trayAvailable READ TrayAvailable CONSTANT)
    Q_PROPERTY(bool usingMpv READ UsingMpv CONSTANT)
    Q_PROPERTY(bool useSoftwareVideo READ UseSoftwareVideo CONSTANT)
    Q_PROPERTY(QString appVersion READ AppVersion CONSTANT)
    Q_PROPERTY(QString engineName READ EngineName CONSTANT)
    Q_PROPERTY(bool miniPlayerOpen READ MiniPlayerOpen WRITE SetMiniPlayerOpen NOTIFY miniPlayerOpenChanged)
    Q_PROPERTY(bool quitting READ IsQuitting NOTIFY quittingChanged)

    // Playback state
    Q_PROPERTY(bool playing READ IsPlaying NOTIFY playbackStateChanged)
    Q_PROPERTY(bool paused READ IsPaused NOTIFY playbackStateChanged)
    Q_PROPERTY(bool stopped READ IsStopped NOTIFY playbackStateChanged)
    Q_PROPERTY(bool seekable READ IsSeekable NOTIFY seekableChanged)
    Q_PROPERTY(bool buffering READ IsBuffering NOTIFY bufferingChanged)
    Q_PROPERTY(QString bufferingMessage READ BufferingMessage NOTIFY bufferingMessageChanged)
    Q_PROPERTY(bool subtitlesEnabled READ SubtitlesEnabled WRITE SetSubtitlesEnabled NOTIFY subtitlesEnabledChanged)
    Q_PROPERTY(bool hasIptvChannels READ HasIptvChannels NOTIFY iptvChannelsChanged)
    Q_PROPERTY(bool iptvGuideOpen READ IptvGuideOpen WRITE SetIptvGuideOpen NOTIFY iptvGuideOpenChanged)
    Q_PROPERTY(QStringList iptvGroups READ IptvGroups NOTIFY iptvChannelsChanged)
    Q_PROPERTY(qint64 positionMs READ PositionMs NOTIFY positionMsChanged)
    Q_PROPERTY(qint64 durationMs READ DurationMs NOTIFY durationMsChanged)
    Q_PROPERTY(QString positionText READ PositionText NOTIFY positionSecondChanged)
    Q_PROPERTY(QString durationText READ DurationText NOTIFY durationMsChanged)
    Q_PROPERTY(double volume READ Volume WRITE SetVolume NOTIFY volumeChanged)
    Q_PROPERTY(bool muted READ IsMuted WRITE SetMuted NOTIFY mutedChanged)
    Q_PROPERTY(double playbackRate READ PlaybackRate WRITE SetPlaybackRate NOTIFY playbackRateChanged)

    // Current track metadata
    Q_PROPERTY(QString title READ Title NOTIFY metadataChanged)
    Q_PROPERTY(QString artist READ Artist NOTIFY metadataChanged)
    Q_PROPERTY(QString album READ Album NOTIFY metadataChanged)
    Q_PROPERTY(QString coverArtUrl READ CoverArtUrl NOTIFY metadataChanged)
    Q_PROPERTY(QString ambientBackdropUrl READ AmbientBackdropUrl NOTIFY metadataChanged)
    Q_PROPERTY(QString audioBadge READ AudioBadge NOTIFY metadataChanged)
    Q_PROPERTY(QSize videoSize READ VideoSize NOTIFY metadataChanged)
    Q_PROPERTY(QVariantList audioTracks READ AudioTracksVariant NOTIFY tracksChanged)
    Q_PROPERTY(QVariantList subtitleTracks READ SubtitleTracksVariant NOTIFY tracksChanged)
    Q_PROPERTY(QVariantList videoTracks READ VideoTracksVariant NOTIFY tracksChanged)
    Q_PROPERTY(QString lastError READ LastError NOTIFY lastErrorChanged)

    // Library stats & filters
    Q_PROPERTY(QString searchQuery READ SearchQuery WRITE SetSearchQuery NOTIFY searchQueryChanged)
    Q_PROPERTY(int totalTracks READ TotalTracks NOTIFY libraryStatsChanged)
    Q_PROPERTY(int totalAlbums READ TotalAlbums NOTIFY libraryStatsChanged)
    Q_PROPERTY(int totalArtists READ TotalArtists NOTIFY libraryStatsChanged)
    Q_PROPERTY(QVariantList genres READ Genres NOTIFY libraryStatsChanged)
    Q_PROPERTY(QString activeGenre READ ActiveGenre NOTIFY activeGenreChanged)

    // Files browser (Music folders, Home, External USB/HDD drives)
    Q_PROPERTY(QString currentBrowseDir READ CurrentBrowseDir NOTIFY filesBrowserChanged)
    Q_PROPERTY(QVariantList fileRoots READ FileRoots NOTIFY filesBrowserChanged)
    Q_PROPERTY(QVariantList fileEntries READ FileEntries NOTIFY filesBrowserChanged)

    // Radio Stations Manager + live Radio Browser search
    Q_PROPERTY(QVariantList radioStations READ RadioStations NOTIFY radioStationsChanged)
    Q_PROPERTY(QVariantList onlineRadioResults READ OnlineRadioResults NOTIFY onlineRadioChanged)
    Q_PROPERTY(bool radioSearching READ RadioSearching NOTIFY onlineRadioChanged)

public:
    explicit AppController(QObject *parent = nullptr);
    ~AppController() override;

    [[nodiscard]] core::SettingsStore *Settings() const { return m_settings.get(); }
    [[nodiscard]] core::I18nManager *I18n() const { return m_i18n.get(); }
    [[nodiscard]] MdlTheme *Theme() const { return m_theme.get(); }
    [[nodiscard]] media::PlayQueueModel *Queue() const { return m_queue.get(); }
    [[nodiscard]] media::AudioDeviceManager *AudioDevices() const { return m_audio_devices.get(); }
    [[nodiscard]] media::LyricsEngine *Lyrics() const { return m_lyrics.get(); }
    [[nodiscard]] library::LibraryScanner *Scanner() const { return m_scanner.get(); }
    [[nodiscard]] library::TrackListModel *TrackModel() const { return m_track_model.get(); }
    [[nodiscard]] library::AlbumListModel *AlbumModel() const { return m_album_model.get(); }
    [[nodiscard]] library::ArtistListModel *ArtistModel() const { return m_artist_model.get(); }

    [[nodiscard]] QString ShellMode() const { return m_shell_mode; }
    [[nodiscard]] bool TrayAvailable() const { return m_tray && m_tray->IsAvailable(); }
    [[nodiscard]] bool UsingMpv() const { return m_engine && m_engine->SupportsNativeMpvRender(); }
    [[nodiscard]] bool UseSoftwareVideo() const { return m_use_software_video; }
    void SetUseSoftwareVideo(bool sw_video);
    [[nodiscard]] QString AppVersion() const;
    [[nodiscard]] QString EngineName() const { return m_engine ? m_engine->EngineName() : QString {}; }
    [[nodiscard]] bool MiniPlayerOpen() const { return m_mini_player_open; }
    void SetMiniPlayerOpen(bool open);
    [[nodiscard]] bool IsQuitting() const { return m_quitting; }

    [[nodiscard]] bool IsPlaying() const { return m_engine && m_engine->State() == media::PlaybackState::PLAYING; }
    [[nodiscard]] bool IsPaused() const { return m_engine && m_engine->State() == media::PlaybackState::PAUSED; }
    [[nodiscard]] bool IsStopped() const { return !m_engine || m_engine->State() == media::PlaybackState::STOPPED; }
    [[nodiscard]] bool IsSeekable() const { return m_engine && m_engine->IsSeekable(); }
    [[nodiscard]] bool IsBuffering() const;
    [[nodiscard]] QString BufferingMessage() const;
    [[nodiscard]] bool SubtitlesEnabled() const { return m_subtitles_enabled; }
    void SetSubtitlesEnabled(bool enabled);
    Q_INVOKABLE void toggleSubtitles();
    [[nodiscard]] bool HasIptvChannels() const;
    [[nodiscard]] bool IptvGuideOpen() const { return m_iptv_guide_open; }
    void SetIptvGuideOpen(bool open);
    [[nodiscard]] QStringList IptvGroups() const;
    Q_INVOKABLE QVariantList filteredIptvChannels(const QString &group, const QString &query) const;
    [[nodiscard]] qint64 PositionMs() const { return m_engine ? static_cast<qint64>(m_engine->PositionMs()) : 0; }
    [[nodiscard]] qint64 DurationMs() const { return m_engine ? static_cast<qint64>(m_engine->DurationMs()) : 0; }
    [[nodiscard]] QString PositionText() const { return m_position_text; }
    [[nodiscard]] QString DurationText() const { return m_duration_text; }
    [[nodiscard]] double Volume() const { return m_engine ? m_engine->Volume() : 0.85; }
    void SetVolume(double vol);
    [[nodiscard]] bool IsMuted() const { return m_engine && m_engine->IsMuted(); }
    void SetMuted(bool muted);
    [[nodiscard]] double PlaybackRate() const { return m_engine ? m_engine->PlaybackRate() : 1.0; }
    void SetPlaybackRate(double rate);

    [[nodiscard]] QString Title() const;
    [[nodiscard]] QString Artist() const;
    [[nodiscard]] QString Album() const;
    [[nodiscard]] QString CoverArtUrl() const { return m_cover_art_url; }
    [[nodiscard]] QString AmbientBackdropUrl() const { return m_ambient_backdrop_url; }
    [[nodiscard]] QString AudioBadge() const;
    [[nodiscard]] QSize VideoSize() const;
    [[nodiscard]] QVariantList AudioTracksVariant() const;
    [[nodiscard]] QVariantList SubtitleTracksVariant() const;
    [[nodiscard]] QVariantList VideoTracksVariant() const;
    [[nodiscard]] QString LastError() const { return m_last_error; }

    [[nodiscard]] QString SearchQuery() const { return m_search_query; }
    void SetSearchQuery(const QString &query);
    [[nodiscard]] int TotalTracks() const { return m_total_tracks; }
    [[nodiscard]] int TotalAlbums() const { return m_total_albums; }
    [[nodiscard]] int TotalArtists() const { return m_total_artists; }
    [[nodiscard]] QVariantList Genres() const { return m_genres; }
    [[nodiscard]] QString ActiveGenre() const { return m_genre_filter; }

    [[nodiscard]] QString CurrentBrowseDir() const { return m_current_browse_dir; }
    [[nodiscard]] QVariantList FileRoots() const;
    [[nodiscard]] QVariantList FileEntries() const { return m_file_entries; }

    [[nodiscard]] QVariantList RadioStations() const { return m_radio_stations; }
    [[nodiscard]] QVariantList OnlineRadioResults() const { return m_online_radio_results; }
    [[nodiscard]] bool RadioSearching() const { return m_radio_searching; }

    // QML Actions
    Q_INVOKABLE void openUrls(const QList<QUrl> &urls);
    Q_INVOKABLE void openUserInput(const QString &raw_input);
    Q_INVOKABLE void openMusicLibrary();
    Q_INVOKABLE void returnToWelcome();
    Q_INVOKABLE void togglePinAudioOnly();
    Q_INVOKABLE void togglePlayPause();
    Q_INVOKABLE void play();
    Q_INVOKABLE void pause();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void nextTrack();
    Q_INVOKABLE void previousTrack();
    Q_INVOKABLE void seekMs(qint64 position_ms);
    Q_INVOKABLE void seekRelativeMs(qint64 delta_ms);
    Q_INVOKABLE void playQueueIndex(int index);

    Q_INVOKABLE void selectAudioTrack(int track_id);
    Q_INVOKABLE void selectSubtitleTrack(int track_id);
    Q_INVOKABLE void selectVideoTrack(int track_id);
    Q_INVOKABLE void setVideoSink(QObject *sink_obj);
    Q_INVOKABLE void setReplayGainMode(const QString &mode);
    Q_INVOKABLE void applyEqPreset(const QString &preset_name);
    Q_INVOKABLE void setEqBand(int band_index, double gain_db);
    Q_INVOKABLE void setAudioDevice(const QString &device_id);

    // Library actions
    Q_INVOKABLE void rescanLibrary();
    Q_INVOKABLE void setTrackListMode(const QString &mode);
    Q_INVOKABLE void filterByArtist(const QString &artist);
    Q_INVOKABLE void filterByAlbum(const QString &album);
    Q_INVOKABLE void filterByGenre(const QString &genre);
    Q_INVOKABLE void clearLibraryFilters();
    Q_INVOKABLE void playTrackAt(int row);
    Q_INVOKABLE void playAlbum(const QString &album_name);
    Q_INVOKABLE void playArtist(const QString &artist_name);

    // Files browser actions
    Q_INVOKABLE void browseDirectory(const QString &dir_path);
    Q_INVOKABLE void browseParentDirectory();
    Q_INVOKABLE void playFolder(const QString &dir_path);

    // Radio Stations actions
    Q_INVOKABLE bool addRadioStation(const QString &name,
                                     const QString &url,
                                     const QString &genre = {},
                                     const QString &country = {},
                                     const QString &logo_url = {});
    Q_INVOKABLE bool updateRadioStation(qint64 id,
                                        const QString &name,
                                        const QString &url,
                                        const QString &genre = {},
                                        const QString &country = {},
                                        const QString &logo_url = {});
    Q_INVOKABLE bool deleteRadioStation(qint64 id);
    Q_INVOKABLE void playRadioStation(const QString &url,
                                      const QString &name,
                                      const QString &logo_url = {});
    Q_INVOKABLE int importRadioPlaylist(const QUrl &file_url);
    Q_INVOKABLE void searchOnlineRadio(const QString &query);
    Q_INVOKABLE bool saveQueueToM3u8(const QUrl &file_url);
    Q_INVOKABLE void clearError();
    Q_INVOKABLE void quitApplication();

    // Dual independent saved window geometries
    Q_INVOKABLE QRect geometryForShell(const QString &shell) const;
    Q_INVOKABLE void saveGeometryForShell(const QString &shell, int x, int y, int width, int height);
    Q_INVOKABLE void notifyWindowFullscreen(bool fullscreen);

Q_SIGNALS:
    void shellModeChanged(const QString &new_mode);
    void miniPlayerOpenChanged();
    void quittingChanged();
    void playbackStateChanged();
    void seekableChanged();
    void bufferingChanged();
    void bufferingMessageChanged();
    void nonFatalNotice(const QString &message);
    void subtitlesEnabledChanged();
    void iptvChannelsChanged();
    void iptvGuideOpenChanged();
    void positionMsChanged();
    void positionSecondChanged();
    void durationMsChanged();
    void volumeChanged();
    void mutedChanged();
    void playbackRateChanged();
    void metadataChanged();
    void tracksChanged();
    void lastErrorChanged();
    void searchQueryChanged();
    void libraryStatsChanged();
    void activeGenreChanged();
    void filesBrowserChanged();
    void radioStationsChanged();
    void onlineRadioChanged();
    void raiseWindowRequested();
    void quitWindowRequested();
    void toggleFullscreenRequested(bool fullscreen);

private:
    void SetShellMode(const QString &mode);
    void CancelPendingPlaylistFetch();
    void FetchRemoteIptvPlaylist(const QUrl &url);
    void PlaySingleRemoteUrl(const QUrl &url);
    void ActivateQueueItem(const media::QueueItem &item);
    void ApplyEqBandsFromSettings();
    void RefreshLibraryViews();
    void RefreshRadioStations();
    void UpdateSleepInhibition();
    [[nodiscard]] static QVariantList TracksToVariant(const QList<media::TrackStreamInfo> &tracks);

    std::unique_ptr<core::SettingsStore> m_settings;
    std::unique_ptr<core::I18nManager> m_i18n;
    std::unique_ptr<MdlTheme> m_theme;
    std::unique_ptr<media::IPlaybackEngine> m_engine;
    std::unique_ptr<media::PlayQueueModel> m_queue;
    std::unique_ptr<media::AudioDeviceManager> m_audio_devices;
    std::unique_ptr<media::LyricsEngine> m_lyrics;
    std::unique_ptr<library::LibraryDatabase> m_database;
    std::unique_ptr<library::LibraryScanner> m_scanner;
    std::unique_ptr<library::TrackListModel> m_track_model;
    std::unique_ptr<library::AlbumListModel> m_album_model;
    std::unique_ptr<library::ArtistListModel> m_artist_model;
    std::unique_ptr<platform::IMediaSession> m_media_session;
    std::unique_ptr<platform::SleepInhibitor> m_sleep_inhibitor;
    std::unique_ptr<platform::TrayController> m_tray;
    std::unique_ptr<QNetworkAccessManager> m_net_manager;
    QPointer<QNetworkReply> m_active_playlist_reply;
    QPointer<QNetworkReply> m_active_radio_reply;
    std::uint64_t m_playlist_req_seq {0};
    std::uint64_t m_radio_req_seq {0};

    QString m_shell_mode {QStringLiteral("welcome")};
    QString m_cover_cache_dir;
    QString m_cover_art_url;
    QString m_ambient_backdrop_url;
    QString m_position_text {QStringLiteral("0:00")};
    QString m_duration_text {QStringLiteral("0:00")};
    QString m_last_error;
    QString m_pending_network_error;
    QString m_playlist_fetch_message;
    QTimer m_network_error_grace_timer;
    QString m_search_query;
    QString m_artist_filter;
    QString m_album_filter;
    QString m_genre_filter;
    QString m_track_list_mode {QStringLiteral("all")};
    QVariantList m_genres;
    QString m_current_browse_dir;
    QVariantList m_file_entries;
    QVariantList m_radio_stations;
    QVariantList m_online_radio_results;
    bool m_radio_searching {false};
    core::MediaKind m_current_fast_kind {core::MediaKind::UNKNOWN};
    int m_total_tracks {0};
    int m_total_albums {0};
    int m_total_artists {0};
    bool m_mini_player_open {false};
    bool m_use_software_video {false};
    bool m_quitting {false};
    bool m_subtitles_enabled {true};
    bool m_fetching_playlist {false};
    bool m_iptv_guide_open {false};
};

} // namespace dobar::ui
