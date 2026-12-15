// /////////////////////////////////////////////////////////////////////////////
// Name:        src/media/qt_multimedia_engine.hpp
// Purpose:     Pure-Qt6 QMediaPlayer universal fallback playback engine
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-15
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

#pragma once

// SPDX-License-Identifier: GPL-3.0-or-later

#include "media/i_playback_engine.hpp"

#include <QAudioOutput>
#include <QMediaPlayer>
#include <QPointer>

#include <memory>

namespace dobar::media {

class QtMultimediaEngine final : public IPlaybackEngine {
    Q_OBJECT

public:
    explicit QtMultimediaEngine(QObject *parent = nullptr);
    ~QtMultimediaEngine() override = default;

    [[nodiscard]] QString EngineName() const override;

    void Load(const QUrl &url) override;
    void PreloadNext(const QUrl &url) override;
    void Play() override;
    void Pause() override;
    void Stop() override;
    void Seek(std::int64_t position_ms) override;

    void SetVolume(double linear_volume) override;
    void SetMuted(bool muted) override;
    void SetPlaybackRate(double rate) override;
    void SetAudioDevice(const QString &device_id) override;
    void SetReplayGainMode(const QString &mode) override;
    void SetEqualizerBands(const std::array<double, 10> &db_gains) override;
    void SetVideoEnabled(bool enabled) override;
    void SetSubtitlesEnabled(bool enabled) override;
    void SetVideoSink(QVideoSink *sink) override;

    void SelectAudioTrack(int track_id) override;
    void SelectSubtitleTrack(int track_id) override;
    void SelectVideoTrack(int track_id) override;

    [[nodiscard]] PlaybackState State() const override;
    [[nodiscard]] QUrl Source() const override;
    [[nodiscard]] std::int64_t PositionMs() const override;
    [[nodiscard]] std::int64_t DurationMs() const override;
    [[nodiscard]] bool IsSeekable() const override;
    [[nodiscard]] double Volume() const override;
    [[nodiscard]] bool IsMuted() const override;
    [[nodiscard]] double PlaybackRate() const override;
    [[nodiscard]] MediaMetadata Metadata() const override;
    [[nodiscard]] QList<TrackStreamInfo> AudioTracks() const override;
    [[nodiscard]] QList<TrackStreamInfo> SubtitleTracks() const override;
    [[nodiscard]] QList<TrackStreamInfo> VideoTracks() const override;

private:
    void RefreshMetadata();
    void ApplyEffectiveVolume();
    static PlaybackState MapState(QMediaPlayer::PlaybackState state);

    std::unique_ptr<QMediaPlayer> m_player;
    std::unique_ptr<QAudioOutput> m_audio_output;
    QPointer<QVideoSink> m_video_sink;
    QUrl m_preloaded_url;
    MediaMetadata m_metadata;
    QString m_replay_gain_mode {QStringLiteral("track")};
    double m_user_volume {0.85};
    int m_last_emitted_second {-1};
    bool m_video_enabled {true};
};

} // namespace dobar::media
