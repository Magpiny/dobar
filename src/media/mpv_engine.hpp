// /////////////////////////////////////////////////////////////////////////////
// Name:        src/media/mpv_engine.hpp
// Purpose:     Zero-copy hardware-accelerated libmpv primary playback engine
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-15
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

#pragma once

// SPDX-License-Identifier: GPL-3.0-or-later

#include "dobar_config.hpp"
#include "media/i_playback_engine.hpp"

#if DOBAR_HAS_MPV

#include <QTimer>

#include <mpv/client.h>

#include <atomic>
#include <optional>

namespace dobar::media {

class MpvEngine final : public IPlaybackEngine {
    Q_OBJECT

public:
    explicit MpvEngine(QObject *parent = nullptr);
    ~MpvEngine() override;

    [[nodiscard]] bool IsValid() const { return m_mpv != nullptr; }
    [[nodiscard]] mpv_handle *Handle() const { return m_mpv; }

    Q_INVOKABLE void NotifyRenderContextReady();
    Q_INVOKABLE void NotifyRenderContextDestroyed();
    void SetSoftwareDecodeOnly(bool sw_only);

    [[nodiscard]] QString EngineName() const override;
    [[nodiscard]] bool SupportsNativeMpvRender() const override { return true; }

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

    [[nodiscard]] PlaybackState State() const override { return m_state; }
    [[nodiscard]] QUrl Source() const override { return m_source; }
    [[nodiscard]] std::int64_t PositionMs() const override { return m_position_ms; }
    [[nodiscard]] std::int64_t DurationMs() const override { return m_duration_ms; }
    [[nodiscard]] bool IsSeekable() const override { return m_seekable; }
    [[nodiscard]] bool IsBuffering() const override { return m_buffering; }
    [[nodiscard]] QString BufferingMessage() const override { return m_buffering_message; }
    [[nodiscard]] double Volume() const override { return m_volume; }
    [[nodiscard]] bool IsMuted() const override { return m_muted; }
    [[nodiscard]] double PlaybackRate() const override { return m_rate; }
    [[nodiscard]] MediaMetadata Metadata() const override { return m_metadata; }
    [[nodiscard]] QList<TrackStreamInfo> AudioTracks() const override { return m_audio_tracks; }
    [[nodiscard]] QList<TrackStreamInfo> SubtitleTracks() const override { return m_subtitle_tracks; }
    [[nodiscard]] QList<TrackStreamInfo> VideoTracks() const override { return m_video_tracks; }

private Q_SLOTS:
    void DrainEvents();
    void FlushCoalescedSeek();
    void OnBufferStallTimeout();
    void ExecuteStreamRetry();

private:
    static constexpr int MAX_STREAM_RETRIES = 5;
    static void OnMpvWakeup(void *ctx);
    void HandlePropertyChange(mpv_event_property *prop);
    void HandleLogMessage(const mpv_event_log_message *msg);
    void AttemptStreamRetry(const QString &reason);
    void ResetRetryState();
    void SetBufferingState(bool buffering, const QString &message = {});
    [[nodiscard]] QString ClassifyPlaybackError(int mpv_error_code, const QString &detail) const;
    void RefreshTrackList();
    void RefreshMetadata();
    void UpdateStateFromMpv();

    mpv_handle *m_mpv {nullptr};
    QUrl m_source;
    PlaybackState m_state {PlaybackState::STOPPED};
    std::int64_t m_position_ms {0};
    std::int64_t m_duration_ms {0};
    int m_last_emitted_second {-1};
    double m_volume {0.85};
    double m_rate {1.0};
    bool m_muted {false};
    bool m_seekable {false};
    bool m_buffering {false};
    QString m_buffering_message;
    bool m_paused_flag {false};
    bool m_core_idle {true};
    bool m_eof_reached {false};
    bool m_video_enabled {true};
    bool m_subtitles_enabled {true};
    bool m_render_ctx_ready {false};
    bool m_software_decode_only {false};
    bool m_subtitle_notice_emitted {false};
    int m_stream_retry_count {0};
    std::int64_t m_resume_position_ms {0};
    QString m_last_mpv_log_error;
    QUrl m_pending_video_url;
    QTimer m_seek_coalesce_timer;
    QTimer m_buffer_stall_timer;
    QTimer m_retry_delay_timer;
    QTimer m_healthy_playback_timer;
    std::optional<std::int64_t> m_pending_seek_ms;
    bool m_seek_in_flight {false};
    MediaMetadata m_metadata;
    QList<TrackStreamInfo> m_audio_tracks;
    QList<TrackStreamInfo> m_subtitle_tracks;
    QList<TrackStreamInfo> m_video_tracks;
    std::atomic<bool> m_wakeup_pending {false};
};

} // namespace dobar::media

#endif // DOBAR_HAS_MPV
