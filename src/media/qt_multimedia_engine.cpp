// /////////////////////////////////////////////////////////////////////////////
// Name:        src/media/qt_multimedia_engine.cpp
// Purpose:     Pure-Qt6 QMediaPlayer universal fallback playback engine
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-15
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

// SPDX-License-Identifier: GPL-3.0-or-later

#include "media/qt_multimedia_engine.hpp"

#include <QAudioDevice>
#include <QMediaDevices>
#include <QMediaMetaData>
#include <QVideoSink>

#include <algorithm>
#include <cmath>

namespace dobar::media {

namespace {

[[nodiscard]] QString build_track_label(const QMediaMetaData &meta, int index, const QString &fallback_prefix) {
    const QString title = meta.stringValue(QMediaMetaData::Title);
    const QString lang = meta.stringValue(QMediaMetaData::Language);
    if (!lang.isEmpty() && !title.isEmpty()) {
        return QStringLiteral("%1 [%2]").arg(lang, title);
    }
    if (!title.isEmpty()) {
        return title;
    }
    if (!lang.isEmpty()) {
        return lang;
    }
    return QStringLiteral("%1 %2").arg(fallback_prefix).arg(index + 1);
}

} // namespace

QtMultimediaEngine::QtMultimediaEngine(QObject *parent)
    : IPlaybackEngine(parent)
    , m_player(std::make_unique<QMediaPlayer>())
    , m_audio_output(std::make_unique<QAudioOutput>()) {
    m_player->setAudioOutput(m_audio_output.get());
    m_audio_output->setVolume(static_cast<float>(m_user_volume));

    connect(m_player.get(), &QMediaPlayer::playbackStateChanged, this,
            [this](QMediaPlayer::PlaybackState s) { Q_EMIT stateChanged(MapState(s)); });

    connect(m_player.get(), &QMediaPlayer::sourceChanged, this, [this](const QUrl &url) {
        m_last_emitted_second = -1;
        Q_EMIT sourceChanged(url);
    });

    connect(m_player.get(), &QMediaPlayer::positionChanged, this, [this](qint64 pos) {
        Q_EMIT positionMsChanged(pos);
        const int sec = static_cast<int>(pos / 1000);
        if (sec != m_last_emitted_second) {
            m_last_emitted_second = sec;
            Q_EMIT positionSecondsChanged(sec);
        }
    });

    connect(m_player.get(), &QMediaPlayer::durationChanged, this, [this](qint64 dur) {
        m_metadata.duration_ms = dur;
        Q_EMIT durationMsChanged(dur);
        Q_EMIT metadataChanged();
    });

    connect(m_player.get(), &QMediaPlayer::seekableChanged, this, &IPlaybackEngine::seekableChanged);
    connect(m_player.get(), &QMediaPlayer::playbackRateChanged, this, &IPlaybackEngine::playbackRateChanged);

    connect(m_player.get(), &QMediaPlayer::metaDataChanged, this, &QtMultimediaEngine::RefreshMetadata);
    connect(m_player.get(), &QMediaPlayer::tracksChanged, this, [this] {
        RefreshMetadata();
        Q_EMIT tracksChanged();
    });
    connect(m_player.get(), &QMediaPlayer::activeTracksChanged, this, &IPlaybackEngine::tracksChanged);

    connect(m_player.get(), &QMediaPlayer::mediaStatusChanged, this,
            [this](QMediaPlayer::MediaStatus status) {
                if (status == QMediaPlayer::EndOfMedia) {
                    Q_EMIT mediaEnded();
                } else if (status == QMediaPlayer::LoadedMedia) {
                    RefreshMetadata();
                }
            });

    connect(m_player.get(), &QMediaPlayer::errorOccurred, this,
            [this](QMediaPlayer::Error, const QString &error_string) {
                if (!error_string.isEmpty()) {
                    Q_EMIT errorOccurred(error_string);
                }
            });

    connect(m_audio_output.get(), &QAudioOutput::mutedChanged, this, &IPlaybackEngine::mutedChanged);
}

QString QtMultimediaEngine::EngineName() const {
    return QStringLiteral("Qt6 Multimedia (FFmpeg)");
}

void QtMultimediaEngine::Load(const QUrl &url) {
    m_metadata = {};
    m_last_emitted_second = -1;
    m_player->setSource(url);
}

void QtMultimediaEngine::PreloadNext(const QUrl &url) {
    m_preloaded_url = url;
}

void QtMultimediaEngine::Play() {
    m_player->play();
}

void QtMultimediaEngine::Pause() {
    m_player->pause();
}

void QtMultimediaEngine::Stop() {
    m_player->stop();
}

void QtMultimediaEngine::Seek(std::int64_t position_ms) {
    const std::int64_t clamped = std::clamp<std::int64_t>(position_ms, 0, std::max<std::int64_t>(0, m_player->duration()));
    m_player->setPosition(clamped);
    Q_EMIT seeked(clamped);
}

void QtMultimediaEngine::SetVolume(double linear_volume) {
    m_user_volume = std::clamp(linear_volume, 0.0, 1.0);
    ApplyEffectiveVolume();
    Q_EMIT volumeChanged(m_user_volume);
}

void QtMultimediaEngine::SetMuted(bool muted) {
    m_audio_output->setMuted(muted);
}

void QtMultimediaEngine::SetPlaybackRate(double rate) {
    m_player->setPlaybackRate(std::clamp(rate, 0.25, 4.0));
}

void QtMultimediaEngine::SetAudioDevice(const QString &device_id) {
    if (device_id.isEmpty() || device_id == QLatin1StringView("auto")) {
        m_audio_output->setDevice(QMediaDevices::defaultAudioOutput());
        return;
    }
    const auto devices = QMediaDevices::audioOutputs();
    for (const QAudioDevice &dev : devices) {
        if (QString::fromUtf8(dev.id()) == device_id || dev.description() == device_id) {
            m_audio_output->setDevice(dev);
            return;
        }
    }
}

void QtMultimediaEngine::SetReplayGainMode(const QString &mode) {
    m_replay_gain_mode = mode;
    ApplyEffectiveVolume();
}

void QtMultimediaEngine::SetEqualizerBands(const std::array<double, 10> & /*db_gains*/) {
    // 10-band parametric lavfi EQ is handled natively by LibMpvEngine.
}

void QtMultimediaEngine::SetVideoEnabled(bool enabled) {
    m_video_enabled = enabled;
    m_player->setVideoSink(enabled ? m_video_sink.data() : nullptr);
}

void QtMultimediaEngine::SetSubtitlesEnabled(bool enabled) {
    if (!enabled) {
        m_player->setActiveSubtitleTrack(-1);
    } else if (!m_player->subtitleTracks().isEmpty() && m_player->activeSubtitleTrack() < 0) {
        m_player->setActiveSubtitleTrack(0);
    }
}

void QtMultimediaEngine::SetVideoSink(QVideoSink *sink) {
    m_video_sink = sink;
    if (m_video_enabled) {
        m_player->setVideoSink(sink);
    }
}

void QtMultimediaEngine::SelectAudioTrack(int track_id) {
    m_player->setActiveAudioTrack(track_id);
}

void QtMultimediaEngine::SelectSubtitleTrack(int track_id) {
    m_player->setActiveSubtitleTrack(track_id);
}

void QtMultimediaEngine::SelectVideoTrack(int track_id) {
    m_player->setActiveVideoTrack(track_id);
}

PlaybackState QtMultimediaEngine::State() const {
    return MapState(m_player->playbackState());
}

QUrl QtMultimediaEngine::Source() const {
    return m_player->source();
}

std::int64_t QtMultimediaEngine::PositionMs() const {
    return m_player->position();
}

std::int64_t QtMultimediaEngine::DurationMs() const {
    return m_player->duration();
}

bool QtMultimediaEngine::IsSeekable() const {
    return m_player->isSeekable();
}

double QtMultimediaEngine::Volume() const {
    return m_user_volume;
}

bool QtMultimediaEngine::IsMuted() const {
    return m_audio_output->isMuted();
}

double QtMultimediaEngine::PlaybackRate() const {
    return m_player->playbackRate();
}

MediaMetadata QtMultimediaEngine::Metadata() const {
    return m_metadata;
}

QList<TrackStreamInfo> QtMultimediaEngine::AudioTracks() const {
    QList<TrackStreamInfo> result;
    const auto tracks = m_player->audioTracks();
    const int active = m_player->activeAudioTrack();
    result.reserve(tracks.size());
    for (int i = 0; i < tracks.size(); ++i) {
        TrackStreamInfo info;
        info.id = i;
        info.language = tracks[i].stringValue(QMediaMetaData::Language);
        info.codec = tracks[i].stringValue(QMediaMetaData::AudioCodec);
        info.label = build_track_label(tracks[i], i, QStringLiteral("Audio"));
        info.selected = (i == active);
        result.append(std::move(info));
    }
    return result;
}

QList<TrackStreamInfo> QtMultimediaEngine::SubtitleTracks() const {
    QList<TrackStreamInfo> result;
    const auto tracks = m_player->subtitleTracks();
    const int active = m_player->activeSubtitleTrack();
    result.reserve(tracks.size() + 1);

    result.append(TrackStreamInfo {
        .id = -1,
        .label = QStringLiteral("Off"),
        .language = {},
        .codec = {},
        .selected = (active < 0),
    });

    for (int i = 0; i < tracks.size(); ++i) {
        TrackStreamInfo info;
        info.id = i;
        info.language = tracks[i].stringValue(QMediaMetaData::Language);
        info.label = build_track_label(tracks[i], i, QStringLiteral("Subtitle"));
        info.selected = (i == active);
        result.append(std::move(info));
    }
    return result;
}

QList<TrackStreamInfo> QtMultimediaEngine::VideoTracks() const {
    QList<TrackStreamInfo> result;
    const auto tracks = m_player->videoTracks();
    const int active = m_player->activeVideoTrack();
    result.reserve(tracks.size());
    for (int i = 0; i < tracks.size(); ++i) {
        TrackStreamInfo info;
        info.id = i;
        info.language = tracks[i].stringValue(QMediaMetaData::Language);
        info.codec = tracks[i].stringValue(QMediaMetaData::VideoCodec);
        info.label = build_track_label(tracks[i], i, QStringLiteral("Video"));
        info.selected = (i == active);
        result.append(std::move(info));
    }
    return result;
}

void QtMultimediaEngine::RefreshMetadata() {
    const QMediaMetaData meta = m_player->metaData();
    m_metadata.title = meta.stringValue(QMediaMetaData::Title);
    m_metadata.artist = meta.stringValue(QMediaMetaData::ContributingArtist);
    if (m_metadata.artist.isEmpty()) {
        m_metadata.artist = meta.stringValue(QMediaMetaData::AlbumArtist);
    }
    m_metadata.album = meta.stringValue(QMediaMetaData::AlbumTitle);
    m_metadata.genre = meta.stringValue(QMediaMetaData::Genre);
    m_metadata.codec = meta.stringValue(QMediaMetaData::AudioCodec);
    m_metadata.track_number = meta.value(QMediaMetaData::TrackNumber).toInt();
    m_metadata.bitrate_kbps = meta.value(QMediaMetaData::AudioBitRate).toInt() / 1000;
    m_metadata.duration_ms = m_player->duration();
    m_metadata.video_size = meta.value(QMediaMetaData::Resolution).toSize();

    const bool has_video_tracks = !m_player->videoTracks().isEmpty();
    const double fps = meta.value(QMediaMetaData::VideoFrameRate).toDouble();
    m_metadata.streams.has_audio = !m_player->audioTracks().isEmpty() || m_player->hasAudio();
    // Distinguish moving video from static embedded cover art (fps <= 1 or audio-only extension)
    const bool is_audio_ext = core::MediaClassifier::ClassifyUrlFast(m_player->source()) == core::MediaKind::AUDIO;
    m_metadata.streams.has_attached_picture_only = is_audio_ext && (!has_video_tracks || fps <= 1.0);
    m_metadata.streams.has_moving_video = has_video_tracks && !m_metadata.streams.has_attached_picture_only;

    ApplyEffectiveVolume();
    Q_EMIT metadataChanged();
}

void QtMultimediaEngine::ApplyEffectiveVolume() {
    double gain_linear = 1.0;
    if (m_replay_gain_mode != QLatin1StringView("off") && std::abs(m_metadata.replay_gain_db) > 0.01) {
        gain_linear = std::pow(10.0, m_metadata.replay_gain_db / 20.0);
        if (m_metadata.replay_gain_peak > 0.0 && gain_linear * m_metadata.replay_gain_peak > 1.0) {
            gain_linear = 1.0 / m_metadata.replay_gain_peak;
        }
    }
    const double effective = std::clamp(m_user_volume * gain_linear, 0.0, 1.0);
    m_audio_output->setVolume(static_cast<float>(effective));
}

PlaybackState QtMultimediaEngine::MapState(QMediaPlayer::PlaybackState state) {
    switch (state) {
    case QMediaPlayer::PlayingState:
        return PlaybackState::PLAYING;
    case QMediaPlayer::PausedState:
        return PlaybackState::PAUSED;
    case QMediaPlayer::StoppedState:
        return PlaybackState::STOPPED;
    }
    return PlaybackState::STOPPED;
}

} // namespace dobar::media
