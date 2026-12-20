// /////////////////////////////////////////////////////////////////////////////
// Name:        src/library/library_models.cpp
// Purpose:     Virtualized QAbstractListModel wrappers for Tracks, Albums, Artists
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-15
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

// SPDX-License-Identifier: GPL-3.0-or-later

#include "library/library_models.hpp"

#include "core/format_utils.hpp"

#include <QUrl>

namespace dobar::library {

namespace {

[[nodiscard]] QString cover_to_url(const QString &path) {
    if (path.isEmpty()) {
        return {};
    }
    return QUrl::fromLocalFile(path).toString();
}

} // namespace

// --- TrackListModel ---

TrackListModel::TrackListModel(LibraryDatabase *db, QObject *parent)
    : QAbstractListModel(parent)
    , m_db(db) {}

int TrackListModel::rowCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : static_cast<int>(m_tracks.size());
}

QVariant TrackListModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= static_cast<int>(m_tracks.size())) {
        return {};
    }
    const TrackRecord &r = m_tracks[static_cast<std::size_t>(index.row())];
    switch (role) {
    case PathRole:
        return r.path;
    case TitleRole:
        return r.title;
    case ArtistRole:
        return r.artist.isEmpty() ? QStringLiteral("Unknown Artist") : r.artist;
    case AlbumRole:
        return r.album.isEmpty() ? QStringLiteral("Unknown Album") : r.album;
    case GenreRole:
        return r.genre;
    case TrackNumberRole:
        return r.track_number;
    case YearRole:
        return r.year;
    case DurationMsRole:
        return static_cast<qint64>(r.duration_ms);
    case DurationTextRole:
        return core::format_duration_ms(r.duration_ms);
    case AudioBadgeRole:
        return core::format_audio_badge(r.codec, r.bitrate_kbps, r.sample_rate_hz, r.bit_depth);
    case CoverArtUrlRole:
        return cover_to_url(r.cover_art_path);
    case PlayCountRole:
        return r.play_count;
    default:
        return {};
    }
}

QHash<int, QByteArray> TrackListModel::roleNames() const {
    return {
        {PathRole, "path"},
        {TitleRole, "title"},
        {ArtistRole, "artist"},
        {AlbumRole, "album"},
        {GenreRole, "genre"},
        {TrackNumberRole, "trackNumber"},
        {YearRole, "year"},
        {DurationMsRole, "durationMs"},
        {DurationTextRole, "durationText"},
        {AudioBadgeRole, "audioBadge"},
        {CoverArtUrlRole, "coverArtUrl"},
        {PlayCountRole, "playCount"},
    };
}

void TrackListModel::Refresh(const QString &search,
                             const QString &artist_filter,
                             const QString &album_filter,
                             const QString &genre_filter,
                             const QString &mode) {
    if (!m_db || !m_db->IsOpen()) {
        return;
    }
    beginResetModel();
    if (mode == QLatin1StringView("recent")) {
        m_tracks = m_db->QueryRecentlyPlayed(search, 100);
    } else if (mode == QLatin1StringView("frequent")) {
        m_tracks = m_db->QueryFrequentlyPlayed(search, 100);
    } else {
        m_tracks = m_db->QueryTracks(search, artist_filter, album_filter, genre_filter);
    }
    endResetModel();
    Q_EMIT countChanged();
}

// --- AlbumListModel ---

AlbumListModel::AlbumListModel(LibraryDatabase *db, QObject *parent)
    : QAbstractListModel(parent)
    , m_db(db) {}

int AlbumListModel::rowCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : static_cast<int>(m_albums.size());
}

QVariant AlbumListModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= static_cast<int>(m_albums.size())) {
        return {};
    }
    const AlbumSummary &a = m_albums[static_cast<std::size_t>(index.row())];
    switch (role) {
    case AlbumRole:
        return a.album;
    case ArtistRole:
        return a.artist;
    case YearRole:
        return a.year;
    case TrackCountRole:
        return a.track_count;
    case DurationTextRole:
        return core::format_duration_ms(a.total_duration_ms);
    case CoverArtUrlRole:
        return cover_to_url(a.cover_art_path);
    default:
        return {};
    }
}

QHash<int, QByteArray> AlbumListModel::roleNames() const {
    return {
        {AlbumRole, "album"},
        {ArtistRole, "artist"},
        {YearRole, "year"},
        {TrackCountRole, "trackCount"},
        {DurationTextRole, "durationText"},
        {CoverArtUrlRole, "coverArtUrl"},
    };
}

void AlbumListModel::Refresh(const QString &search, const QString &artist_filter) {
    if (!m_db || !m_db->IsOpen()) {
        return;
    }
    beginResetModel();
    m_albums = m_db->QueryAlbums(search, artist_filter);
    endResetModel();
    Q_EMIT countChanged();
}

// --- ArtistListModel ---

ArtistListModel::ArtistListModel(LibraryDatabase *db, QObject *parent)
    : QAbstractListModel(parent)
    , m_db(db) {}

int ArtistListModel::rowCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : static_cast<int>(m_artists.size());
}

QVariant ArtistListModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= static_cast<int>(m_artists.size())) {
        return {};
    }
    const ArtistSummary &a = m_artists[static_cast<std::size_t>(index.row())];
    switch (role) {
    case ArtistRole:
        return a.artist;
    case AlbumCountRole:
        return a.album_count;
    case TrackCountRole:
        return a.track_count;
    case CoverArtUrlRole:
        return cover_to_url(a.cover_art_path);
    default:
        return {};
    }
}

QHash<int, QByteArray> ArtistListModel::roleNames() const {
    return {
        {ArtistRole, "artist"},
        {AlbumCountRole, "albumCount"},
        {TrackCountRole, "trackCount"},
        {CoverArtUrlRole, "coverArtUrl"},
    };
}

void ArtistListModel::Refresh(const QString &search) {
    if (!m_db || !m_db->IsOpen()) {
        return;
    }
    beginResetModel();
    m_artists = m_db->QueryArtists(search);
    endResetModel();
    Q_EMIT countChanged();
}

} // namespace dobar::library
