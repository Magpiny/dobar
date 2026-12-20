// /////////////////////////////////////////////////////////////////////////////
// Name:        src/platform/mpris2_session.cpp
// Purpose:     Hardened C++23 Linux MPRIS2 D-Bus session (zero Seeked flood)
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-15
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

// SPDX-License-Identifier: GPL-3.0-or-later

#include "platform/mpris2_session.hpp"

#include "core/app_info.hpp"
#include "core/media_url_validator.hpp"

#if defined(Q_OS_UNIX) && !defined(Q_OS_DARWIN)

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDBusAbstractAdaptor>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QStringList>
#include <QVariantMap>

#include <algorithm>

namespace dobar::platform {

namespace {

constexpr std::int64_t US_PER_MS = 1000;

void send_properties_changed(const char *interface_name, const QVariantMap &changed) {
    QDBusMessage msg = QDBusMessage::createSignal(
        QStringLiteral("/org/mpris/MediaPlayer2"),
        QStringLiteral("org.freedesktop.DBus.Properties"),
        QStringLiteral("PropertiesChanged"));
    msg << QString::fromLatin1(interface_name) << changed << QStringList {};
    QDBusConnection::sessionBus().send(msg);
}

[[nodiscard]] QDBusObjectPath make_track_object_path(const QUrl &source) {
    const QByteArray hash = QCryptographicHash::hash(
                                source.toString().toUtf8(),
                                QCryptographicHash::Sha256)
                                .toHex()
                                .left(32);
    return QDBusObjectPath(QString(core::MPRIS_TRACK_PREFIX) + QString::fromLatin1(hash));
}

[[nodiscard]] QStringList cached_supported_mime_types() {
    static const QStringList mimes {
        QStringLiteral("audio/flac"),
        QStringLiteral("audio/mpeg"),
        QStringLiteral("audio/mp4"),
        QStringLiteral("audio/ogg"),
        QStringLiteral("audio/opus"),
        QStringLiteral("audio/wav"),
        QStringLiteral("audio/aac"),
        QStringLiteral("audio/x-wavpack"),
        QStringLiteral("audio/x-ape"),
        QStringLiteral("audio/x-mpegurl"),
        QStringLiteral("video/mp4"),
        QStringLiteral("video/x-matroska"),
        QStringLiteral("video/webm"),
        QStringLiteral("video/quicktime"),
        QStringLiteral("video/x-msvideo"),
        QStringLiteral("video/mpeg"),
        QStringLiteral("video/ogg"),
        QStringLiteral("application/vnd.apple.mpegurl"),
    };
    return mimes;
}

class RootAdaptor final : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2")

    Q_PROPERTY(bool CanQuit READ CanQuit)
    Q_PROPERTY(bool CanRaise READ CanRaise)
    Q_PROPERTY(bool Fullscreen READ Fullscreen WRITE SetFullscreen)
    Q_PROPERTY(bool CanSetFullscreen READ CanSetFullscreen)
    Q_PROPERTY(bool HasTrackList READ HasTrackList)
    Q_PROPERTY(QString Identity READ Identity)
    Q_PROPERTY(QString DesktopEntry READ DesktopEntry)
    Q_PROPERTY(QStringList SupportedUriSchemes READ SupportedUriSchemes)
    Q_PROPERTY(QStringList SupportedMimeTypes READ SupportedMimeTypes)

public:
    explicit RootAdaptor(Mpris2Session *session)
        : QDBusAbstractAdaptor(session)
        , m_session(session) {}

    [[nodiscard]] bool CanQuit() const { return true; }
    [[nodiscard]] bool CanRaise() const { return true; }
    [[nodiscard]] bool CanSetFullscreen() const { return true; }
    [[nodiscard]] bool HasTrackList() const { return false; }
    [[nodiscard]] QString Identity() const { return QString(core::APP_NAME); }
    [[nodiscard]] QString DesktopEntry() const { return QString(core::APP_ID); }
    [[nodiscard]] bool Fullscreen() const { return m_fullscreen; }

    void SetFullscreen(bool fs) {
        if (m_fullscreen == fs) {
            return;
        }
        m_fullscreen = fs;
        Q_EMIT m_session->fullscreenToggled(fs);
        NotifyFullscreen();
    }

    void UpdateFullscreenFromApp(bool fs) {
        if (m_fullscreen == fs) {
            return;
        }
        m_fullscreen = fs;
        NotifyFullscreen();
    }

    [[nodiscard]] QStringList SupportedUriSchemes() const {
        static const QStringList schemes {
            QStringLiteral("file"),
            QStringLiteral("http"),
            QStringLiteral("https"),
        };
        return schemes;
    }

    [[nodiscard]] QStringList SupportedMimeTypes() const {
        return cached_supported_mime_types();
    }

public Q_SLOTS:
    void Raise() const { Q_EMIT m_session->raiseRequested(); }
    void Quit() const { Q_EMIT m_session->quitRequested(); }

private:
    void NotifyFullscreen() const {
        send_properties_changed("org.mpris.MediaPlayer2",
                                {{QStringLiteral("Fullscreen"), m_fullscreen}});
    }

    Mpris2Session *m_session {nullptr};
    bool m_fullscreen {false};
};

class PlayerAdaptor final : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2.Player")

    Q_PROPERTY(QString PlaybackStatus READ PlaybackStatus)
    Q_PROPERTY(QString LoopStatus READ LoopStatus WRITE SetLoopStatus)
    Q_PROPERTY(double Rate READ Rate WRITE SetRate)
    Q_PROPERTY(bool Shuffle READ Shuffle WRITE SetShuffle)
    Q_PROPERTY(QVariantMap Metadata READ Metadata)
    Q_PROPERTY(double Volume READ Volume WRITE SetVolume)
    Q_PROPERTY(qint64 Position READ Position)
    Q_PROPERTY(double MinimumRate READ MinimumRate)
    Q_PROPERTY(double MaximumRate READ MaximumRate)
    Q_PROPERTY(bool CanGoNext READ CanGoNext)
    Q_PROPERTY(bool CanGoPrevious READ CanGoPrevious)
    Q_PROPERTY(bool CanPlay READ CanPlay)
    Q_PROPERTY(bool CanPause READ CanPause)
    Q_PROPERTY(bool CanSeek READ CanSeek)
    Q_PROPERTY(bool CanControl READ CanControl)

public:
    PlayerAdaptor(media::IPlaybackEngine *engine,
                  media::PlayQueueModel *queue,
                  Mpris2Session *session)
        : QDBusAbstractAdaptor(session)
        , m_engine(engine)
        , m_queue(queue)
        , m_session(session) {
        connect(m_engine, &media::IPlaybackEngine::stateChanged, this, [this] {
            send_properties_changed("org.mpris.MediaPlayer2.Player",
                                    {{QStringLiteral("PlaybackStatus"), PlaybackStatus()}});
        });
        connect(m_engine, &media::IPlaybackEngine::metadataChanged, this, [this] {
            send_properties_changed("org.mpris.MediaPlayer2.Player",
                                    {{QStringLiteral("Metadata"), Metadata()}});
        });
        connect(m_engine, &media::IPlaybackEngine::seekableChanged, this, [this](bool seekable) {
            send_properties_changed("org.mpris.MediaPlayer2.Player",
                                    {{QStringLiteral("CanSeek"), seekable}});
        });
        connect(m_engine, &media::IPlaybackEngine::volumeChanged, this, [this](double vol) {
            send_properties_changed("org.mpris.MediaPlayer2.Player",
                                    {{QStringLiteral("Volume"), vol}});
        });
        connect(m_engine, &media::IPlaybackEngine::playbackRateChanged, this, [this](double rate) {
            send_properties_changed("org.mpris.MediaPlayer2.Player",
                                    {{QStringLiteral("Rate"), rate}});
        });
        // CRITICAL FIX: Only emit Seeked on actual discontinuous seek (never on every positionChanged tick!)
        // and convert milliseconds -> MPRIS2 microseconds!
        connect(m_engine, &media::IPlaybackEngine::seeked, this, [this](std::int64_t pos_ms) {
            Q_EMIT Seeked(static_cast<qint64>(pos_ms * US_PER_MS));
        });

        connect(m_queue, &media::PlayQueueModel::navigationChanged, this, [this] {
            send_properties_changed("org.mpris.MediaPlayer2.Player",
                                    {{QStringLiteral("CanGoNext"), CanGoNext()},
                                     {QStringLiteral("CanGoPrevious"), CanGoPrevious()}});
        });
        connect(m_queue, &media::PlayQueueModel::shuffleChanged, this, [this] {
            send_properties_changed("org.mpris.MediaPlayer2.Player",
                                    {{QStringLiteral("Shuffle"), Shuffle()}});
        });
        connect(m_queue, &media::PlayQueueModel::repeatModeChanged, this, [this] {
            send_properties_changed("org.mpris.MediaPlayer2.Player",
                                    {{QStringLiteral("LoopStatus"), LoopStatus()}});
        });
    }

    [[nodiscard]] QString PlaybackStatus() const {
        switch (m_engine->State()) {
        case media::PlaybackState::PLAYING:
            return QStringLiteral("Playing");
        case media::PlaybackState::PAUSED:
            return QStringLiteral("Paused");
        case media::PlaybackState::STOPPED:
            return QStringLiteral("Stopped");
        }
        return QStringLiteral("Stopped");
    }

    [[nodiscard]] QString LoopStatus() const {
        switch (m_queue->GetRepeatMode()) {
        case media::RepeatMode::ONE:
            return QStringLiteral("Track");
        case media::RepeatMode::ALL:
            return QStringLiteral("Playlist");
        case media::RepeatMode::OFF:
            return QStringLiteral("None");
        }
        return QStringLiteral("None");
    }

    void SetLoopStatus(const QString &status) const {
        if (status == QLatin1StringView("Track")) {
            m_queue->SetRepeatMode(media::RepeatMode::ONE);
        } else if (status == QLatin1StringView("Playlist")) {
            m_queue->SetRepeatMode(media::RepeatMode::ALL);
        } else {
            m_queue->SetRepeatMode(media::RepeatMode::OFF);
        }
    }

    [[nodiscard]] double Rate() const { return m_engine->PlaybackRate(); }
    void SetRate(double rate) const { m_engine->SetPlaybackRate(std::clamp(rate, 0.25, 4.0)); }

    [[nodiscard]] bool Shuffle() const { return m_queue->Shuffle(); }
    void SetShuffle(bool shuffle) const { m_queue->SetShuffle(shuffle); }

    [[nodiscard]] QVariantMap Metadata() const {
        const media::MediaMetadata meta = m_engine->Metadata();
        const QUrl src = m_engine->Source();
        QVariantMap map {
            {QStringLiteral("mpris:trackid"), QVariant::fromValue(make_track_object_path(src))},
            {QStringLiteral("xesam:url"), src.toString()},
        };

        if (meta.duration_ms > 0) {
            map.insert(QStringLiteral("mpris:length"), static_cast<qint64>(meta.duration_ms * US_PER_MS));
        }
        if (!meta.title.isEmpty()) {
            map.insert(QStringLiteral("xesam:title"), meta.title);
        }
        if (!meta.artist.isEmpty()) {
            map.insert(QStringLiteral("xesam:artist"), QStringList {meta.artist});
        }
        if (!meta.album.isEmpty()) {
            map.insert(QStringLiteral("xesam:album"), meta.album);
        }
        if (!meta.genre.isEmpty()) {
            map.insert(QStringLiteral("xesam:genre"), QStringList {meta.genre});
        }
        if (meta.track_number > 0) {
            map.insert(QStringLiteral("xesam:trackNumber"), meta.track_number);
        }
        if (!meta.cover_art_url.isEmpty()) {
            map.insert(QStringLiteral("mpris:artUrl"), meta.cover_art_url);
        }
        return map;
    }

    [[nodiscard]] double Volume() const { return m_engine->Volume(); }
    void SetVolume(double vol) const { m_engine->SetVolume(std::clamp(vol, 0.0, 1.0)); }
    [[nodiscard]] qint64 Position() const { return static_cast<qint64>(m_engine->PositionMs() * US_PER_MS); }
    [[nodiscard]] double MinimumRate() const { return 0.25; }
    [[nodiscard]] double MaximumRate() const { return 4.0; }
    [[nodiscard]] bool CanGoNext() const { return m_queue->CanGoNext(); }
    [[nodiscard]] bool CanGoPrevious() const { return m_queue->CanGoPrevious(); }
    [[nodiscard]] bool CanPlay() const { return true; }
    [[nodiscard]] bool CanPause() const { return true; }
    [[nodiscard]] bool CanSeek() const { return m_engine->IsSeekable(); }
    [[nodiscard]] bool CanControl() const { return true; }

Q_SIGNALS:
    void Seeked(qint64 Position);

public Q_SLOTS:
    void Next() const { Q_EMIT m_session->nextRequested(); }
    void Previous() const { Q_EMIT m_session->previousRequested(); }
    void Pause() const { m_engine->Pause(); }
    void Play() const { m_engine->Play(); }
    void Stop() const { m_engine->Stop(); }

    void PlayPause() const {
        if (m_engine->State() == media::PlaybackState::PLAYING) {
            m_engine->Pause();
        } else {
            m_engine->Play();
        }
    }

    void Seek(qint64 offset_us) const {
        const std::int64_t target_ms = m_engine->PositionMs() + (offset_us / US_PER_MS);
        m_engine->Seek(target_ms);
    }

    void SetPosition(const QDBusObjectPath & /*track_id*/, qint64 position_us) const {
        m_engine->Seek(position_us / US_PER_MS);
    }

    void OpenUri(const QString &uri) const {
        const auto validated = core::validate_media_url(QUrl(uri), false);
        if (!validated) {
            return;
        }
        Q_EMIT m_session->openUriRequested(*validated);
    }

private:
    media::IPlaybackEngine *m_engine {nullptr};
    media::PlayQueueModel *m_queue {nullptr};
    Mpris2Session *m_session {nullptr};
};

} // namespace

struct Mpris2Session::Impl {
    RootAdaptor *root {nullptr};
    PlayerAdaptor *player {nullptr};
    QString service_name;
};

Mpris2Session::Mpris2Session(media::IPlaybackEngine *engine,
                             media::PlayQueueModel *queue,
                             QObject *parent)
    : IMediaSession(parent)
    , m_impl(std::make_unique<Impl>()) {
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        return;
    }

    QString service = QString(core::MPRIS_SERVICE_NAME);
    if (!bus.registerService(service)) {
        service += QStringLiteral(".instance%1").arg(QCoreApplication::applicationPid());
        if (!bus.registerService(service)) {
            return;
        }
    }
    m_impl->service_name = service;
    m_impl->root = new RootAdaptor(this);
    m_impl->player = new PlayerAdaptor(engine, queue, this);
    bus.registerObject(QStringLiteral("/org/mpris/MediaPlayer2"), this, QDBusConnection::ExportAdaptors);
}

Mpris2Session::~Mpris2Session() {
    if (m_impl && !m_impl->service_name.isEmpty()) {
        QDBusConnection bus = QDBusConnection::sessionBus();
        bus.unregisterObject(QStringLiteral("/org/mpris/MediaPlayer2"));
        bus.unregisterService(m_impl->service_name);
    }
}

void Mpris2Session::SetFullscreenState(bool fullscreen) {
    if (m_impl && m_impl->root) {
        m_impl->root->UpdateFullscreenFromApp(fullscreen);
    }
}

std::unique_ptr<IMediaSession> create_platform_media_session(media::IPlaybackEngine *engine,
                                                             media::PlayQueueModel *queue,
                                                             QObject *parent) {
    return std::make_unique<Mpris2Session>(engine, queue, parent);
}

} // namespace dobar::platform

#include "mpris2_session.moc"

#else

namespace dobar::platform {

struct Mpris2Session::Impl {};

Mpris2Session::Mpris2Session(media::IPlaybackEngine * /*engine*/,
                             media::PlayQueueModel * /*queue*/,
                             QObject *parent)
    : IMediaSession(parent)
    , m_impl(std::make_unique<Impl>()) {}

Mpris2Session::~Mpris2Session() = default;

void Mpris2Session::SetFullscreenState(bool /*fullscreen*/) {}

std::unique_ptr<IMediaSession> create_platform_media_session(media::IPlaybackEngine *engine,
                                                             media::PlayQueueModel *queue,
                                                             QObject *parent) {
    return std::make_unique<Mpris2Session>(engine, queue, parent);
}

} // namespace dobar::platform

#endif
