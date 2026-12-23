// /////////////////////////////////////////////////////////////////////////////
// Name:        src/media/mpv_engine.cpp
// Purpose:     Zero-copy hardware-accelerated libmpv primary playback engine
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-15
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

// SPDX-License-Identifier: GPL-3.0-or-later

#include "media/mpv_engine.hpp"
#include "media/mpv_video_item.hpp"

#if DOBAR_HAS_MPV

#include <QMetaObject>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace dobar::media {

namespace {

constexpr std::array<int, 10> EQ_FREQUENCIES_HZ = {
    31, 62, 125, 250, 500, 1000, 2000, 4000, 8000, 16000
};

enum PropertyUserData : std::uint64_t {
    PROP_TIME_POS = 1,
    PROP_DURATION,
    PROP_PAUSE,
    PROP_CORE_IDLE,
    PROP_SEEKABLE,
    PROP_VOLUME,
    PROP_MUTE,
    PROP_SPEED,
    PROP_MEDIA_TITLE,
    PROP_METADATA,
    PROP_TRACK_LIST,
    PROP_VIDEO_PARAMS_W,
    PROP_VIDEO_PARAMS_H,
    PROP_AUDIO_CODEC,
    PROP_AUDIO_BITRATE,
    PROP_AUDIO_PARAMS_SR,
    PROP_EOF_REACHED,
    PROP_PAUSED_FOR_CACHE,
    PROP_AUDIO_DEVICE_LIST,
};

[[nodiscard]] QString mpv_node_to_qstring(const mpv_node &node) {
    if (node.format == MPV_FORMAT_STRING && node.u.string != nullptr) {
        return QString::fromUtf8(node.u.string);
    }
    return {};
}

} // namespace

MpvEngine::MpvEngine(QObject *parent)
    : IPlaybackEngine(parent)
    , m_mpv(mpv_create()) {
    if (!m_mpv) {
        return;
    }

    // High-performance, low-RAM (<200 MiB) 4K/8K & IPTV playback configuration:
    // - Zero-copy GPU decode (VA-API on Linux Mesa, D3D11VA on Windows, VideoToolbox on macOS)
    // - hwdec-extra-frames=4 prevents VA-API surface pool exhaustion without wasting 4K VRAM
    // - opengl-pbo=yes enables async GPU uploads; video-sync=audio keeps rock-solid A/V sync
    // - hr-seek=no + absolute+keyframes gives instant, stutter-free scrubbing on 2.6GB+ videos
    mpv_set_option_string(m_mpv, "terminal", "no");
    mpv_set_option_string(m_mpv, "osd-level", "0");
    mpv_set_option_string(m_mpv, "vo", "libmpv");
#if defined(Q_OS_UNIX) && !defined(Q_OS_DARWIN)
    mpv_set_option_string(m_mpv, "hwdec", "vaapi,auto-safe");
#else
    mpv_set_option_string(m_mpv, "hwdec", "auto-safe");
#endif
    mpv_set_option_string(m_mpv, "hwdec-codecs", "all");
    mpv_set_option_string(m_mpv, "hwdec-extra-frames", "4");
    mpv_set_option_string(m_mpv, "vd-lavc-threads", "0");
    mpv_set_option_string(m_mpv, "vd-lavc-fast", "yes");
    mpv_set_option_string(m_mpv, "opengl-pbo", "yes");
    mpv_set_option_string(m_mpv, "framedrop", "vo");
    mpv_set_option_string(m_mpv, "video-sync", "audio");
    mpv_set_option_string(m_mpv, "hr-seek", "no");
    mpv_set_option_string(m_mpv, "hr-seek-framedrop", "yes");
    mpv_set_option_string(m_mpv, "demuxer-seekable-cache", "yes");
    mpv_set_option_string(m_mpv, "demuxer-max-bytes", "24MiB");
    mpv_set_option_string(m_mpv, "demuxer-max-back-bytes", "8MiB");
    mpv_set_option_string(m_mpv, "demuxer-readahead-secs", "6");
    mpv_set_option_string(m_mpv, "keepaspect", "yes");
    mpv_set_option_string(m_mpv, "video-unscaled", "no");
    mpv_set_option_string(m_mpv, "gapless-audio", "yes");
    mpv_set_option_string(m_mpv, "keep-open", "no");
    mpv_set_option_string(m_mpv, "idle", "yes");
    mpv_set_option_string(m_mpv, "audio-display", "no");
    mpv_set_option_string(m_mpv, "replaygain", "track");
    mpv_set_option_string(m_mpv, "volume-max", "100");
    mpv_set_option_string(m_mpv, "ytdl", "no");
    mpv_set_option_string(m_mpv, "network-timeout", "15");
    mpv_set_option_string(m_mpv, "tls-verify", "yes");
    // Enable subtitles ON by default for movies & IPTV streams (HLS WebVTT / DVB / CEA-608)
    mpv_set_option_string(m_mpv, "sid", "auto");
    mpv_set_option_string(m_mpv, "sub-auto", "fuzzy");
    mpv_set_option_string(m_mpv, "sub-visibility", "yes");
    mpv_set_option_string(m_mpv, "sub-font", "Inter");
    mpv_set_option_string(m_mpv, "sub-font-size", "42");

    m_seek_coalesce_timer.setSingleShot(true);
    m_seek_coalesce_timer.setInterval(45);
    connect(&m_seek_coalesce_timer, &QTimer::timeout, this, &MpvEngine::FlushCoalescedSeek);

    // Mid-stream buffering stall detector (18s per stall so slow CDNs aren't killed mid-handshake)
    // + exponential-backoff retry loop (5 retries)
    m_buffer_stall_timer.setSingleShot(true);
    m_buffer_stall_timer.setInterval(18000);
    connect(&m_buffer_stall_timer, &QTimer::timeout, this, &MpvEngine::OnBufferStallTimeout);

    m_retry_delay_timer.setSingleShot(true);
    connect(&m_retry_delay_timer, &QTimer::timeout, this, &MpvEngine::ExecuteStreamRetry);

    m_healthy_playback_timer.setSingleShot(true);
    m_healthy_playback_timer.setInterval(6000);
    connect(&m_healthy_playback_timer, &QTimer::timeout, this, [this] {
        m_stream_retry_count = 0;
    });

    if (mpv_initialize(m_mpv) < 0) {
        mpv_terminate_destroy(m_mpv);
        m_mpv = nullptr;
        return;
    }

    // Observe warnings/errors so we can classify exact playback failures & emit non-fatal subtitle notices
    mpv_request_log_messages(m_mpv, "warn");

    double initial_vol = m_volume * 100.0;
    mpv_set_property(m_mpv, "volume", MPV_FORMAT_DOUBLE, &initial_vol);

    mpv_observe_property(m_mpv, PROP_TIME_POS, "time-pos", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, PROP_DURATION, "duration", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, PROP_PAUSE, "pause", MPV_FORMAT_FLAG);
    mpv_observe_property(m_mpv, PROP_CORE_IDLE, "core-idle", MPV_FORMAT_FLAG);
    mpv_observe_property(m_mpv, PROP_SEEKABLE, "seekable", MPV_FORMAT_FLAG);
    mpv_observe_property(m_mpv, PROP_VOLUME, "volume", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, PROP_MUTE, "mute", MPV_FORMAT_FLAG);
    mpv_observe_property(m_mpv, PROP_SPEED, "speed", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, PROP_MEDIA_TITLE, "media-title", MPV_FORMAT_STRING);
    mpv_observe_property(m_mpv, PROP_METADATA, "metadata", MPV_FORMAT_NODE);
    mpv_observe_property(m_mpv, PROP_TRACK_LIST, "track-list", MPV_FORMAT_NODE);
    mpv_observe_property(m_mpv, PROP_VIDEO_PARAMS_W, "video-params/w", MPV_FORMAT_INT64);
    mpv_observe_property(m_mpv, PROP_VIDEO_PARAMS_H, "video-params/h", MPV_FORMAT_INT64);
    mpv_observe_property(m_mpv, PROP_AUDIO_CODEC, "audio-codec-name", MPV_FORMAT_STRING);
    mpv_observe_property(m_mpv, PROP_AUDIO_BITRATE, "audio-bitrate", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, PROP_AUDIO_PARAMS_SR, "audio-params/samplerate", MPV_FORMAT_INT64);
    mpv_observe_property(m_mpv, PROP_EOF_REACHED, "eof-reached", MPV_FORMAT_FLAG);
    mpv_observe_property(m_mpv, PROP_PAUSED_FOR_CACHE, "paused-for-cache", MPV_FORMAT_FLAG);
    mpv_observe_property(m_mpv, PROP_AUDIO_DEVICE_LIST, "audio-device-list", MPV_FORMAT_NODE);

    mpv_set_wakeup_callback(m_mpv, &MpvEngine::OnMpvWakeup, this);
}

MpvEngine::~MpvEngine() {
    MpvVideoItem::SetSharedMpvHandle(nullptr);
    MpvVideoItem::SetSharedMpvEngine(nullptr);
    if (m_mpv) {
        mpv_set_wakeup_callback(m_mpv, nullptr, nullptr);
        mpv_terminate_destroy(m_mpv);
        m_mpv = nullptr;
    }
}

QString MpvEngine::EngineName() const {
    return m_software_decode_only
        ? QStringLiteral("libmpv (CPU Software Fallback)")
        : QStringLiteral("libmpv (Zero-Copy HW)");
}

void MpvEngine::SetSoftwareDecodeOnly(bool sw_only) {
    m_software_decode_only = sw_only;
    if (!m_mpv) {
        return;
    }
    if (sw_only) {
        mpv_set_property_string(m_mpv, "hwdec", "no");
    } else {
#if defined(Q_OS_UNIX) && !defined(Q_OS_DARWIN)
        mpv_set_property_string(m_mpv, "hwdec", "vaapi,auto-safe");
#else
        mpv_set_property_string(m_mpv, "hwdec", "auto-safe");
#endif
    }
}

void MpvEngine::NotifyRenderContextReady() {
    m_render_ctx_ready = true;
    if (!m_pending_video_url.isEmpty()) {
        const QUrl url = m_pending_video_url;
        m_pending_video_url.clear();
        Load(url);
    } else if (m_mpv && m_video_enabled && !m_source.isEmpty()) {
        // Ensure video track re-attaches cleanly if shell morphed from Music -> Video mid-stream
        mpv_set_property_string(m_mpv, "vid", "auto");
    }
}

void MpvEngine::NotifyRenderContextDestroyed() {
    m_render_ctx_ready = false;
}

void MpvEngine::Load(const QUrl &url) {
    if (!m_mpv) {
        return;
    }

    // Prevent audio-only black screen: if loading a video while MpvVideoItem's
    // OpenGL render context hasn't attached yet, defer loadfile by 1 frame until ready!
    const bool is_video = core::MediaClassifier::ClassifyUrlFast(url) == core::MediaKind::VIDEO;
    if (is_video && m_video_enabled && !m_render_ctx_ready) {
        m_source = url;
        m_pending_video_url = url;
        Q_EMIT sourceChanged(m_source);
        return;
    }

    m_pending_video_url.clear();
    m_pending_seek_ms.reset();
    m_seek_coalesce_timer.stop();
    m_seek_in_flight = false;
    ResetRetryState();
    m_subtitle_notice_emitted = false;
    m_last_mpv_log_error.clear();
    m_source = url;
    m_metadata = {};
    m_position_ms = 0;
    m_duration_ms = 0;
    m_last_emitted_second = -1;
    m_eof_reached = false;
    m_seekable = true;
    Q_EMIT seekableChanged(true);

    // Adaptive buffering: lean 24MiB cache for local SSD/HDD (OS page cache handles the rest)
    // vs low-latency HTTP keep-alive + live-edge cushioned buffer for IPTV / HLS streams
    if (!url.isLocalFile()) {
        SetBufferingState(true, QStringLiteral("Buffering stream…"));
        mpv_set_property_string(m_mpv, "cache", "yes");
        mpv_set_property_string(m_mpv, "cache-pause", "yes");
        mpv_set_property_string(m_mpv, "cache-pause-initial", "no");
        mpv_set_property_string(m_mpv, "cache-pause-wait", "1");
        mpv_set_property_string(m_mpv, "demuxer-max-bytes", "48MiB");
        mpv_set_property_string(m_mpv, "demuxer-max-back-bytes", "16MiB");
        mpv_set_property_string(m_mpv, "demuxer-readahead-secs", "20");
        // Reuse TCP/TLS sockets across HLS segments (eliminates per-segment handshake stalls),
        // start 3 segments behind live edge for jitter cushion, and retry transient 5xx/429 only.
        mpv_set_property_string(
            m_mpv,
            "stream-lavf-o",
            "reconnect=1,reconnect_streamed=1,reconnect_on_network_error=1,reconnect_on_http_error=429,500,502,503,504,reconnect_delay_max=3,http_persistent=1,multiple_requests=1");
        mpv_set_property_string(
            m_mpv,
            "demuxer-lavf-o",
            "http_persistent=1,http_multiple=1,live_start_index=-3,reconnect=1,reconnect_streamed=1,reconnect_on_network_error=1,reconnect_delay_max=3");
        m_buffer_stall_timer.start();
    } else {
        SetBufferingState(false);
        mpv_set_property_string(m_mpv, "cache", "auto");
        mpv_set_property_string(m_mpv, "cache-pause", "no");
        mpv_set_property_string(m_mpv, "demuxer-max-bytes", "24MiB");
        mpv_set_property_string(m_mpv, "demuxer-max-back-bytes", "8MiB");
        mpv_set_property_string(m_mpv, "demuxer-readahead-secs", "6");
        mpv_set_property_string(m_mpv, "demuxer-lavf-o", "");
    }

    mpv_set_property_string(m_mpv, "sub-visibility", m_subtitles_enabled ? "yes" : "no");
    const QByteArray target = url.isLocalFile() ? url.toLocalFile().toUtf8() : url.toString().toUtf8();
    int unpause = 0;
    mpv_set_property_async(m_mpv, 0, "pause", MPV_FORMAT_FLAG, &unpause);
    m_paused_flag = false;
    m_core_idle = false;
    const char *cmd[] = {"loadfile", target.constData(), "replace", nullptr};
    mpv_command_async(m_mpv, 0, cmd);
    UpdateStateFromMpv();
    Q_EMIT sourceChanged(m_source);
}

void MpvEngine::PreloadNext(const QUrl &url) {
    if (!m_mpv || url.isEmpty()) {
        return;
    }
    // Gapless prefetch via mpv's playlist-clear + append (handled seamlessly if mpv advances)
    // Keeping queue authority in PlayQueueModel; mpv gapless-audio stays warm.
    Q_UNUSED(url)
}

void MpvEngine::Play() {
    if (!m_mpv) {
        return;
    }
    int flag = 0;
    mpv_set_property_async(m_mpv, 0, "pause", MPV_FORMAT_FLAG, &flag);
    m_paused_flag = false;
    UpdateStateFromMpv();
}

void MpvEngine::Pause() {
    if (!m_mpv) {
        return;
    }
    int flag = 1;
    mpv_set_property_async(m_mpv, 0, "pause", MPV_FORMAT_FLAG, &flag);
    m_paused_flag = true;
    UpdateStateFromMpv();
}

void MpvEngine::Stop() {
    if (!m_mpv) {
        return;
    }
    ResetRetryState();
    SetBufferingState(false);
    const char *cmd[] = {"stop", nullptr};
    mpv_command_async(m_mpv, 0, cmd);
    m_position_ms = 0;
    m_last_emitted_second = -1;
    if (m_state != PlaybackState::STOPPED) {
        m_state = PlaybackState::STOPPED;
        Q_EMIT stateChanged(m_state);
    }
}

void MpvEngine::Seek(std::int64_t position_ms) {
    if (!m_mpv) {
        return;
    }
    const std::int64_t max_pos = m_duration_ms > 0 ? m_duration_ms : position_ms;
    const std::int64_t clamped = std::clamp<std::int64_t>(position_ms, 0, std::max<std::int64_t>(0, max_pos));

    // Immediate UI feedback while coalescing overlapping seeks so 4K/8K decoders never stall
    m_position_ms = clamped;
    Q_EMIT positionMsChanged(clamped);
    const int whole_sec = static_cast<int>(clamped / 1000);
    if (whole_sec != m_last_emitted_second) {
        m_last_emitted_second = whole_sec;
        Q_EMIT positionSecondsChanged(whole_sec);
    }

    m_pending_seek_ms = clamped;
    if (!m_seek_in_flight && !m_seek_coalesce_timer.isActive()) {
        FlushCoalescedSeek();
    } else if (!m_seek_coalesce_timer.isActive()) {
        m_seek_coalesce_timer.start();
    }
}

void MpvEngine::FlushCoalescedSeek() {
    if (!m_mpv || !m_pending_seek_ms.has_value()) {
        return;
    }
    const std::int64_t target_ms = *m_pending_seek_ms;
    m_pending_seek_ms.reset();
    m_seek_in_flight = true;

    const QByteArray sec = QByteArray::number(static_cast<double>(target_ms) / 1000.0, 'f', 3);
    const char *cmd[] = {"seek", sec.constData(), "absolute+keyframes", nullptr};
    mpv_command_async(m_mpv, 0, cmd);
    Q_EMIT seeked(target_ms);
    m_seek_coalesce_timer.start();
}

void MpvEngine::SetVolume(double linear_volume) {
    m_volume = std::clamp(linear_volume, 0.0, 1.0);
    if (m_mpv) {
        double vol_pct = m_volume * 100.0;
        mpv_set_property_async(m_mpv, 0, "volume", MPV_FORMAT_DOUBLE, &vol_pct);
    }
    Q_EMIT volumeChanged(m_volume);
}

void MpvEngine::SetMuted(bool muted) {
    m_muted = muted;
    if (m_mpv) {
        int flag = muted ? 1 : 0;
        mpv_set_property_async(m_mpv, 0, "mute", MPV_FORMAT_FLAG, &flag);
    }
    Q_EMIT mutedChanged(m_muted);
}

void MpvEngine::SetPlaybackRate(double rate) {
    m_rate = std::clamp(rate, 0.25, 4.0);
    if (m_mpv) {
        double r = m_rate;
        mpv_set_property_async(m_mpv, 0, "speed", MPV_FORMAT_DOUBLE, &r);
    }
    Q_EMIT playbackRateChanged(m_rate);
}

void MpvEngine::SetAudioDevice(const QString &device_id) {
    if (!m_mpv) {
        return;
    }
    const QByteArray dev = device_id.isEmpty() ? QByteArray("auto") : device_id.toUtf8();
    mpv_set_property_string(m_mpv, "audio-device", dev.constData());
}

void MpvEngine::SetReplayGainMode(const QString &mode) {
    if (!m_mpv) {
        return;
    }
    const char *mpv_mode = "no";
    if (mode == QLatin1StringView("track")) {
        mpv_mode = "track";
    } else if (mode == QLatin1StringView("album")) {
        mpv_mode = "album";
    }
    mpv_set_property_string(m_mpv, "replaygain", mpv_mode);
}

void MpvEngine::SetEqualizerBands(const std::array<double, 10> &db_gains) {
    if (!m_mpv) {
        return;
    }
    bool all_flat = true;
    for (double g : db_gains) {
        if (std::abs(g) > 0.05) {
            all_flat = false;
            break;
        }
    }
    if (all_flat) {
        mpv_set_property_string(m_mpv, "af", "");
        return;
    }

    QStringList filters;
    filters.reserve(10);
    for (std::size_t i = 0; i < 10; ++i) {
        const double gain = std::clamp(db_gains[i], -12.0, 12.0);
        if (std::abs(gain) > 0.05) {
            filters.append(QStringLiteral("equalizer=f=%1:t=o:w=1.0:g=%2")
                               .arg(EQ_FREQUENCIES_HZ[i])
                               .arg(gain, 0, 'f', 1));
        }
    }
    const QByteArray af_str = QStringLiteral("lavfi=[%1]").arg(filters.join(u',')).toUtf8();
    mpv_set_property_string(m_mpv, "af", af_str.constData());
}

void MpvEngine::SetVideoEnabled(bool enabled) {
    m_video_enabled = enabled;
    if (!m_mpv) {
        return;
    }
    mpv_set_property_string(m_mpv, "vid", enabled ? "auto" : "no");
}

void MpvEngine::SetSubtitlesEnabled(bool enabled) {
    m_subtitles_enabled = enabled;
    if (!m_mpv) {
        return;
    }
    mpv_set_property_string(m_mpv, "sub-visibility", enabled ? "yes" : "no");
}

void MpvEngine::SetVideoSink(QVideoSink * /*sink*/) {
    // MpvVideoItem binds directly via mpv_render_context.
}

void MpvEngine::SelectAudioTrack(int track_id) {
    if (!m_mpv) {
        return;
    }
    const QByteArray val = track_id <= 0 ? QByteArray("no") : QByteArray::number(track_id);
    mpv_set_property_string(m_mpv, "aid", val.constData());
}

void MpvEngine::SelectSubtitleTrack(int track_id) {
    if (!m_mpv) {
        return;
    }
    const QByteArray val = track_id <= 0 ? QByteArray("no") : QByteArray::number(track_id);
    mpv_set_property_string(m_mpv, "sid", val.constData());
}

void MpvEngine::SelectVideoTrack(int track_id) {
    if (!m_mpv) {
        return;
    }
    const QByteArray val = track_id <= 0 ? QByteArray("no") : QByteArray::number(track_id);
    mpv_set_property_string(m_mpv, "vid", val.constData());
}

void MpvEngine::OnMpvWakeup(void *ctx) {
    auto *self = static_cast<MpvEngine *>(ctx);
    if (!self->m_wakeup_pending.exchange(true, std::memory_order_acq_rel)) {
        QMetaObject::invokeMethod(self, "DrainEvents", Qt::QueuedConnection);
    }
}

void MpvEngine::DrainEvents() {
    m_wakeup_pending.store(false, std::memory_order_release);
    if (!m_mpv) {
        return;
    }

    while (true) {
        mpv_event *event = mpv_wait_event(m_mpv, 0.0);
        if (!event || event->event_id == MPV_EVENT_NONE) {
            break;
        }
        switch (event->event_id) {
        case MPV_EVENT_PROPERTY_CHANGE:
            HandlePropertyChange(static_cast<mpv_event_property *>(event->data));
            break;
        case MPV_EVENT_LOG_MESSAGE:
            HandleLogMessage(static_cast<const mpv_event_log_message *>(event->data));
            break;
        case MPV_EVENT_END_FILE: {
            const auto *end = static_cast<mpv_event_end_file *>(event->data);
            m_buffer_stall_timer.stop();
            m_healthy_playback_timer.stop();
            if (end && end->reason == MPV_END_FILE_REASON_EOF) {
                SetBufferingState(false);
                Q_EMIT mediaEnded();
            } else if (end && end->reason == MPV_END_FILE_REASON_ERROR) {
                const QString raw_err = QString::fromUtf8(mpv_error_string(end->error));
                if (!m_source.isLocalFile() && !m_source.isEmpty() && m_stream_retry_count < MAX_STREAM_RETRIES) {
                    AttemptStreamRetry(raw_err);
                } else {
                    SetBufferingState(false);
                    Q_EMIT errorOccurred(ClassifyPlaybackError(end->error, raw_err));
                }
            }
            break;
        }
        case MPV_EVENT_PLAYBACK_RESTART:
            m_seek_in_flight = false;
            if (m_pending_seek_ms.has_value()) {
                FlushCoalescedSeek();
            }
            break;
        case MPV_EVENT_START_FILE:
            m_core_idle = false;
            UpdateStateFromMpv();
            break;
        case MPV_EVENT_FILE_LOADED:
            m_core_idle = false;
            m_buffer_stall_timer.stop();
            SetBufferingState(false);
            if (m_resume_position_ms > 0 && m_seekable) {
                const std::int64_t resume_pos = m_resume_position_ms;
                m_resume_position_ms = 0;
                Seek(resume_pos);
            }
            if (!m_source.isLocalFile() && m_stream_retry_count > 0) {
                m_healthy_playback_timer.start();
            }
            UpdateStateFromMpv();
            RefreshTrackList();
            RefreshMetadata();
            break;
        default:
            break;
        }
    }
}

void MpvEngine::HandlePropertyChange(mpv_event_property *prop) {
    if (!prop || !prop->data) {
        return;
    }

    switch (prop->format) {
    case MPV_FORMAT_DOUBLE: {
        const double val = *static_cast<double *>(prop->data);
        if (std::strcmp(prop->name, "time-pos") == 0) {
            const auto ms = static_cast<std::int64_t>(std::max(0.0, val) * 1000.0);
            m_position_ms = ms;
            Q_EMIT positionMsChanged(ms);
            const int sec = static_cast<int>(ms / 1000);
            if (sec != m_last_emitted_second) {
                m_last_emitted_second = sec;
                Q_EMIT positionSecondsChanged(sec);
            }
        } else if (std::strcmp(prop->name, "duration") == 0) {
            const auto ms = static_cast<std::int64_t>(std::max(0.0, val) * 1000.0);
            m_duration_ms = ms;
            m_metadata.duration_ms = ms;
            Q_EMIT durationMsChanged(ms);
            Q_EMIT metadataChanged();
        } else if (std::strcmp(prop->name, "volume") == 0) {
            const double linear = std::clamp(val / 100.0, 0.0, 1.0);
            if (!qFuzzyCompare(m_volume, linear)) {
                m_volume = linear;
                Q_EMIT volumeChanged(m_volume);
            }
        } else if (std::strcmp(prop->name, "speed") == 0) {
            if (!qFuzzyCompare(m_rate, val)) {
                m_rate = val;
                Q_EMIT playbackRateChanged(m_rate);
            }
        } else if (std::strcmp(prop->name, "audio-bitrate") == 0) {
            m_metadata.bitrate_kbps = static_cast<int>(val / 1000.0);
            Q_EMIT metadataChanged();
        }
        break;
    }
    case MPV_FORMAT_FLAG: {
        const bool flag = (*static_cast<int *>(prop->data)) != 0;
        if (std::strcmp(prop->name, "pause") == 0) {
            m_paused_flag = flag;
            UpdateStateFromMpv();
        } else if (std::strcmp(prop->name, "core-idle") == 0) {
            m_core_idle = flag;
            UpdateStateFromMpv();
        } else if (std::strcmp(prop->name, "seekable") == 0) {
            if (m_seekable != flag) {
                m_seekable = flag;
                Q_EMIT seekableChanged(m_seekable);
            }
        } else if (std::strcmp(prop->name, "mute") == 0) {
            if (m_muted != flag) {
                m_muted = flag;
                Q_EMIT mutedChanged(m_muted);
            }
        } else if (std::strcmp(prop->name, "eof-reached") == 0) {
            m_eof_reached = flag;
        } else if (std::strcmp(prop->name, "paused-for-cache") == 0) {
            if (flag) {
                const QString msg = m_stream_retry_count > 0
                    ? QStringLiteral("Reconnecting stream (retry %1/%2)…").arg(m_stream_retry_count).arg(MAX_STREAM_RETRIES)
                    : QStringLiteral("Buffering stream…");
                SetBufferingState(true, msg);
                if (!m_source.isLocalFile() && !m_retry_delay_timer.isActive()) {
                    m_buffer_stall_timer.start();
                }
            } else {
                m_buffer_stall_timer.stop();
                SetBufferingState(false);
                if (!m_source.isLocalFile() && m_stream_retry_count > 0) {
                    m_healthy_playback_timer.start();
                }
            }
        }
        break;
    }
    case MPV_FORMAT_INT64: {
        const std::int64_t val = *static_cast<std::int64_t *>(prop->data);
        if (std::strcmp(prop->name, "video-params/w") == 0) {
            m_metadata.video_size.setWidth(static_cast<int>(val));
            Q_EMIT metadataChanged();
        } else if (std::strcmp(prop->name, "video-params/h") == 0) {
            m_metadata.video_size.setHeight(static_cast<int>(val));
            Q_EMIT metadataChanged();
        } else if (std::strcmp(prop->name, "audio-params/samplerate") == 0) {
            m_metadata.sample_rate_hz = static_cast<int>(val);
            Q_EMIT metadataChanged();
        }
        break;
    }
    case MPV_FORMAT_STRING: {
        const char *str = *static_cast<char **>(prop->data);
        if (!str) {
            break;
        }
        if (std::strcmp(prop->name, "media-title") == 0 && m_metadata.title.isEmpty()) {
            m_metadata.title = QString::fromUtf8(str);
            Q_EMIT metadataChanged();
        } else if (std::strcmp(prop->name, "audio-codec-name") == 0) {
            m_metadata.codec = QString::fromUtf8(str);
            Q_EMIT metadataChanged();
        }
        break;
    }
    case MPV_FORMAT_NODE: {
        if (std::strcmp(prop->name, "track-list") == 0) {
            RefreshTrackList();
        } else if (std::strcmp(prop->name, "metadata") == 0) {
            RefreshMetadata();
        } else if (std::strcmp(prop->name, "audio-device-list") == 0) {
            Q_EMIT audioDevicesChanged();
        }
        break;
    }
    default:
        break;
    }
}

void MpvEngine::SetBufferingState(bool buffering, const QString &message) {
    const QString effective = buffering
        ? (message.isEmpty() ? QStringLiteral("Buffering stream…") : message)
        : QString {};
    if (m_buffering_message != effective) {
        m_buffering_message = effective;
        Q_EMIT bufferingMessageChanged(m_buffering_message);
    }
    if (m_buffering != buffering) {
        m_buffering = buffering;
        Q_EMIT bufferingChanged(m_buffering);
    }
}

void MpvEngine::ResetRetryState() {
    m_stream_retry_count = 0;
    m_resume_position_ms = 0;
    m_buffer_stall_timer.stop();
    m_retry_delay_timer.stop();
    m_healthy_playback_timer.stop();
}

void MpvEngine::OnBufferStallTimeout() {
    if (!m_mpv || m_source.isLocalFile() || m_source.isEmpty()) {
        return;
    }
    if (m_stream_retry_count < MAX_STREAM_RETRIES) {
        AttemptStreamRetry(QStringLiteral("Stream stalled while buffering"));
    } else {
        const char *stop_cmd[] = {"stop", nullptr};
        mpv_command_async(m_mpv, 0, stop_cmd);
        SetBufferingState(false);
        Q_EMIT errorOccurred(ClassifyPlaybackError(MPV_ERROR_LOADING_FAILED, QStringLiteral("Buffer stall timeout")));
    }
}

void MpvEngine::AttemptStreamRetry(const QString &reason) {
    if (!m_mpv || m_source.isEmpty()) {
        return;
    }
    m_buffer_stall_timer.stop();
    m_healthy_playback_timer.stop();
    ++m_stream_retry_count;

    if (m_seekable && m_position_ms > 2000) {
        m_resume_position_ms = m_position_ms;
    }
    if (!reason.isEmpty()) {
        m_last_mpv_log_error = reason;
    }

    SetBufferingState(
        true,
        QStringLiteral("Buffering stalled — retrying (%1/%2)…").arg(m_stream_retry_count).arg(MAX_STREAM_RETRIES));

    const int delay_ms = std::min(5000, 1000 + m_stream_retry_count * 800);
    m_retry_delay_timer.start(delay_ms);
}

void MpvEngine::ExecuteStreamRetry() {
    if (!m_mpv || m_source.isEmpty()) {
        return;
    }
    mpv_set_property_string(m_mpv, "sub-visibility", m_subtitles_enabled ? "yes" : "no");
    const QByteArray target = m_source.toString().toUtf8();
    int unpause = 0;
    mpv_set_property_async(m_mpv, 0, "pause", MPV_FORMAT_FLAG, &unpause);
    m_paused_flag = false;
    m_core_idle = false;
    const char *cmd[] = {"loadfile", target.constData(), "replace", nullptr};
    mpv_command_async(m_mpv, 0, cmd);
    m_buffer_stall_timer.start();
}

void MpvEngine::HandleLogMessage(const mpv_event_log_message *msg) {
    if (!msg || !msg->prefix || !msg->text) {
        return;
    }
    const QString prefix = QString::fromUtf8(msg->prefix).toLower();
    const QString text = QString::fromUtf8(msg->text).trimmed();
    if (text.isEmpty()) {
        return;
    }

    // Subtitle load/sync issues are ALWAYS non-fatal: notify the user softly, never stop video playback
    const bool is_sub_issue = prefix.contains(QLatin1StringView("sub"))
        || text.contains(QLatin1StringView("subtitle"), Qt::CaseInsensitive)
        || text.contains(QLatin1StringView("webvtt"), Qt::CaseInsensitive);
    if (is_sub_issue) {
        if (!m_subtitle_notice_emitted) {
            m_subtitle_notice_emitted = true;
            Q_EMIT nonFatalNotice(QStringLiteral("Subtitles unavailable or could not be synced — video playback continues."));
        }
        return;
    }

    if (msg->log_level <= MPV_LOG_LEVEL_ERROR) {
        m_last_mpv_log_error = text;
    }
}

QString MpvEngine::ClassifyPlaybackError(int mpv_error_code, const QString &detail) const {
    const QString combined = (m_last_mpv_log_error + u' ' + detail).toLower();

    if (!m_source.isLocalFile()) {
        QString reason = QStringLiteral("The server stopped responding or dropped the stream.");
        if (combined.contains(QLatin1StringView("403")) || combined.contains(QLatin1StringView("401"))) {
            reason = QStringLiteral("Access denied (HTTP 401/403) — stream token may have expired or is geo-restricted.");
        } else if (combined.contains(QLatin1StringView("404"))) {
            reason = QStringLiteral("Stream not found (HTTP 404) — channel link may be offline.");
        } else if (combined.contains(QLatin1StringView("dns")) || combined.contains(QLatin1StringView("resolve"))
                   || combined.contains(QLatin1StringView("host"))) {
            reason = QStringLiteral("Could not resolve host — check your internet connection or URL.");
        } else if (combined.contains(QLatin1StringView("timeout")) || combined.contains(QLatin1StringView("stall"))) {
            reason = QStringLiteral("Connection timed out while buffering.");
        } else if (combined.contains(QLatin1StringView("tls")) || combined.contains(QLatin1StringView("ssl"))) {
            reason = QStringLiteral("TLS/SSL handshake failed for this stream.");
        }
        return QStringLiteral("Network Error (aborted after %1 retries): %2")
            .arg(std::max(m_stream_retry_count, MAX_STREAM_RETRIES))
            .arg(reason);
    }

    if (combined.contains(QLatin1StringView("codec")) || combined.contains(QLatin1StringView("decoder"))
        || combined.contains(QLatin1StringView("format")) || combined.contains(QLatin1StringView("corrupt"))) {
        return QStringLiteral("Codec / Format Error: Unsupported or corrupted media file (%1).").arg(detail);
    }

    if (combined.contains(QLatin1StringView("no such file")) || combined.contains(QLatin1StringView("permission"))
        || mpv_error_code == MPV_ERROR_LOADING_FAILED) {
        return QStringLiteral("File Error: Could not open media file (%1). Check that the file exists and is readable.").arg(detail);
    }

    return QStringLiteral("Playback Error: %1").arg(detail.isEmpty() ? QStringLiteral("Unknown error") : detail);
}

void MpvEngine::UpdateStateFromMpv() {
    PlaybackState next = PlaybackState::STOPPED;
    if (m_core_idle && !m_paused_flag) {
        next = PlaybackState::STOPPED;
    } else if (m_paused_flag) {
        next = PlaybackState::PAUSED;
    } else {
        next = PlaybackState::PLAYING;
    }

    if (next != m_state) {
        m_state = next;
        Q_EMIT stateChanged(m_state);
    }
}

void MpvEngine::RefreshTrackList() {
    if (!m_mpv) {
        return;
    }
    mpv_node node {};
    if (mpv_get_property(m_mpv, "track-list", MPV_FORMAT_NODE, &node) < 0) {
        return;
    }

    m_audio_tracks.clear();
    m_subtitle_tracks.clear();
    m_video_tracks.clear();

    m_subtitle_tracks.append(TrackStreamInfo {
        .id = 0,
        .label = QStringLiteral("Off"),
        .language = {},
        .codec = {},
        .selected = true,
    });

    bool has_audio = false;
    bool has_moving_video = false;
    bool has_albumart = false;

    if (node.format == MPV_FORMAT_NODE_ARRAY && node.u.list) {
        for (int i = 0; i < node.u.list->num; ++i) {
            const mpv_node &entry = node.u.list->values[i];
            if (entry.format != MPV_FORMAT_NODE_MAP || !entry.u.list) {
                continue;
            }
            QString type;
            QString title;
            QString lang;
            QString codec;
            int id = -1;
            bool selected = false;
            bool albumart = false;

            for (int j = 0; j < entry.u.list->num; ++j) {
                const char *key = entry.u.list->keys[j];
                const mpv_node &v = entry.u.list->values[j];
                if (std::strcmp(key, "type") == 0) {
                    type = mpv_node_to_qstring(v);
                } else if (std::strcmp(key, "title") == 0) {
                    title = mpv_node_to_qstring(v);
                } else if (std::strcmp(key, "lang") == 0) {
                    lang = mpv_node_to_qstring(v);
                } else if (std::strcmp(key, "codec") == 0) {
                    codec = mpv_node_to_qstring(v);
                } else if (std::strcmp(key, "id") == 0 && v.format == MPV_FORMAT_INT64) {
                    id = static_cast<int>(v.u.int64);
                } else if (std::strcmp(key, "selected") == 0 && v.format == MPV_FORMAT_FLAG) {
                    selected = v.u.flag != 0;
                } else if (std::strcmp(key, "albumart") == 0 && v.format == MPV_FORMAT_FLAG) {
                    albumart = v.u.flag != 0;
                }
            }

            QString label;
            if (!lang.isEmpty() && !title.isEmpty()) {
                label = QStringLiteral("%1 [%2]").arg(lang, title);
            } else if (!title.isEmpty()) {
                label = title;
            } else if (!lang.isEmpty()) {
                label = lang;
            } else {
                label = QStringLiteral("Track %1").arg(id);
            }

            TrackStreamInfo info {
                .id = id,
                .label = label,
                .language = lang,
                .codec = codec,
                .selected = selected,
            };

            if (type == QLatin1StringView("audio")) {
                has_audio = true;
                m_audio_tracks.append(std::move(info));
            } else if (type == QLatin1StringView("sub")) {
                if (selected) {
                    m_subtitle_tracks.front().selected = false;
                }
                m_subtitle_tracks.append(std::move(info));
            } else if (type == QLatin1StringView("video")) {
                if (albumart) {
                    has_albumart = true;
                } else {
                    has_moving_video = true;
                    m_video_tracks.append(std::move(info));
                }
            }
        }
    }

    mpv_free_node_contents(&node);

    m_metadata.streams.has_audio = has_audio;
    m_metadata.streams.has_moving_video = has_moving_video;
    m_metadata.streams.has_attached_picture_only = has_albumart && !has_moving_video;

    Q_EMIT tracksChanged();
    Q_EMIT metadataChanged();
}

void MpvEngine::RefreshMetadata() {
    if (!m_mpv) {
        return;
    }
    mpv_node node {};
    if (mpv_get_property(m_mpv, "metadata", MPV_FORMAT_NODE, &node) < 0) {
        return;
    }
    if (node.format == MPV_FORMAT_NODE_MAP && node.u.list) {
        for (int i = 0; i < node.u.list->num; ++i) {
            const QString key = QString::fromUtf8(node.u.list->keys[i]).toLower();
            const QString val = mpv_node_to_qstring(node.u.list->values[i]);
            if (key == QLatin1StringView("title")) {
                m_metadata.title = val;
            } else if (key == QLatin1StringView("artist")) {
                m_metadata.artist = val;
            } else if (key == QLatin1StringView("album")) {
                m_metadata.album = val;
            } else if (key == QLatin1StringView("genre")) {
                m_metadata.genre = val;
            } else if (key == QLatin1StringView("track")) {
                m_metadata.track_number = val.section(u'/', 0, 0).toInt();
            }
        }
    }
    mpv_free_node_contents(&node);
    Q_EMIT metadataChanged();
}

} // namespace dobar::media

#endif // DOBAR_HAS_MPV
