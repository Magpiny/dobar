// /////////////////////////////////////////////////////////////////////////////
// Name:        src/media/i_playback_engine.hpp
// Purpose:     Abstract C++23 playback engine interface (libmpv / QtMultimedia)
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-15
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

#pragma once

// SPDX-License-Identifier: GPL-3.0-or-later

#include "core/media_classifier.hpp"

#include <QList>
#include <QObject>
#include <QSize>
#include <QString>
#include <QUrl>

#include <array>
#include <cstdint>

class QVideoSink;

namespace dobar::media {

enum class PlaybackState {
    STOPPED,
    PLAYING,
    PAUSED
};

struct TrackStreamInfo {
    int id {-1};
    QString label;
    QString language;
    QString codec;
    bool selected {false};
};

struct MediaMetadata {
    QString title;
    QString artist;
    QString album;
    QString genre;
    QString codec;
    QString cover_art_url;
    int track_number {0};
    int bitrate_kbps {0};
    int sample_rate_hz {0};
    int bit_depth {0};
    double replay_gain_db {0.0};
    double replay_gain_peak {1.0};
    std::int64_t duration_ms {0};
    QSize video_size;
    core::StreamProbeSummary streams;
};

class IPlaybackEngine : public QObject {
    Q_OBJECT

public:
    explicit IPlaybackEngine(QObject *parent = nullptr)
        : QObject(parent) {}
    ~IPlaybackEngine() override = default;

    [[nodiscard]] virtual QString EngineName() const = 0;
    [[nodiscard]] virtual bool SupportsNativeMpvRender() const { return false; }

    virtual void Load(const QUrl &url) = 0;
    virtual void PreloadNext(const QUrl &url) = 0;
    virtual void Play() = 0;
    virtual void Pause() = 0;
    virtual void Stop() = 0;
    virtual void Seek(std::int64_t position_ms) = 0;

    virtual void SetVolume(double linear_volume) = 0;
    virtual void SetMuted(bool muted) = 0;
    virtual void SetPlaybackRate(double rate) = 0;
    virtual void SetAudioDevice(const QString &device_id) = 0;
    virtual void SetReplayGainMode(const QString &mode) = 0;
    virtual void SetEqualizerBands(const std::array<double, 10> &db_gains) = 0;
    virtual void SetVideoEnabled(bool enabled) = 0;
    virtual void SetSubtitlesEnabled(bool enabled) = 0;
    virtual void SetVideoSink(QVideoSink *sink) = 0;

    virtual void SelectAudioTrack(int track_id) = 0;
    virtual void SelectSubtitleTrack(int track_id) = 0;
    virtual void SelectVideoTrack(int track_id) = 0;

    [[nodiscard]] virtual PlaybackState State() const = 0;
    [[nodiscard]] virtual QUrl Source() const = 0;
    [[nodiscard]] virtual std::int64_t PositionMs() const = 0;
    [[nodiscard]] virtual std::int64_t DurationMs() const = 0;
    [[nodiscard]] virtual bool IsSeekable() const = 0;
    [[nodiscard]] virtual bool IsBuffering() const { return false; }
    [[nodiscard]] virtual QString BufferingMessage() const { return {}; }
    [[nodiscard]] virtual double Volume() const = 0;
    [[nodiscard]] virtual bool IsMuted() const = 0;
    [[nodiscard]] virtual double PlaybackRate() const = 0;
    [[nodiscard]] virtual MediaMetadata Metadata() const = 0;
    [[nodiscard]] virtual QList<TrackStreamInfo> AudioTracks() const = 0;
    [[nodiscard]] virtual QList<TrackStreamInfo> SubtitleTracks() const = 0;
    [[nodiscard]] virtual QList<TrackStreamInfo> VideoTracks() const = 0;

Q_SIGNALS:
    void stateChanged(dobar::media::PlaybackState state);
    void sourceChanged(const QUrl &source);
    void positionMsChanged(std::int64_t position_ms);
    void positionSecondsChanged(int seconds);
    void durationMsChanged(std::int64_t duration_ms);
    void seekableChanged(bool seekable);
    void bufferingChanged(bool buffering);
    void bufferingMessageChanged(const QString &message);
    void nonFatalNotice(const QString &message);
    void volumeChanged(double volume);
    void mutedChanged(bool muted);
    void playbackRateChanged(double rate);
    void metadataChanged();
    void tracksChanged();
    void audioDevicesChanged();
    void mediaEnded();
    void seeked(std::int64_t position_ms);
    void errorOccurred(const QString &message);
};

} // namespace dobar::media
