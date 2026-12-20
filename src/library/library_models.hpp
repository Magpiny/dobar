// /////////////////////////////////////////////////////////////////////////////
// Name:        src/library/library_models.hpp
// Purpose:     Virtualized QAbstractListModel wrappers for Tracks, Albums, Artists
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-15
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

#pragma once

// SPDX-License-Identifier: GPL-3.0-or-later

#include "library/library_database.hpp"

#include <QAbstractListModel>

#include <vector>

namespace dobar::library {

class TrackListModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ Count NOTIFY countChanged)

public:
    enum Roles {
        PathRole = Qt::UserRole + 1,
        TitleRole,
        ArtistRole,
        AlbumRole,
        GenreRole,
        TrackNumberRole,
        YearRole,
        DurationMsRole,
        DurationTextRole,
        AudioBadgeRole,
        CoverArtUrlRole,
        PlayCountRole
    };

    explicit TrackListModel(LibraryDatabase *db, QObject *parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;
    [[nodiscard]] int Count() const { return static_cast<int>(m_tracks.size()); }

    void Refresh(const QString &search = {},
                 const QString &artist_filter = {},
                 const QString &album_filter = {},
                 const QString &genre_filter = {},
                 const QString &mode = QStringLiteral("all"));

    [[nodiscard]] const std::vector<TrackRecord> &Records() const { return m_tracks; }

Q_SIGNALS:
    void countChanged();

private:
    LibraryDatabase *m_db {nullptr};
    std::vector<TrackRecord> m_tracks;
};

class AlbumListModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ Count NOTIFY countChanged)

public:
    enum Roles {
        AlbumRole = Qt::UserRole + 1,
        ArtistRole,
        YearRole,
        TrackCountRole,
        DurationTextRole,
        CoverArtUrlRole
    };

    explicit AlbumListModel(LibraryDatabase *db, QObject *parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;
    [[nodiscard]] int Count() const { return static_cast<int>(m_albums.size()); }

    void Refresh(const QString &search = {}, const QString &artist_filter = {});

Q_SIGNALS:
    void countChanged();

private:
    LibraryDatabase *m_db {nullptr};
    std::vector<AlbumSummary> m_albums;
};

class ArtistListModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ Count NOTIFY countChanged)

public:
    enum Roles {
        ArtistRole = Qt::UserRole + 1,
        AlbumCountRole,
        TrackCountRole,
        CoverArtUrlRole
    };

    explicit ArtistListModel(LibraryDatabase *db, QObject *parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;
    [[nodiscard]] int Count() const { return static_cast<int>(m_artists.size()); }

    void Refresh(const QString &search = {});

Q_SIGNALS:
    void countChanged();

private:
    LibraryDatabase *m_db {nullptr};
    std::vector<ArtistSummary> m_artists;
};

} // namespace dobar::library
