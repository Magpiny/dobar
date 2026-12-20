// /////////////////////////////////////////////////////////////////////////////
// Name:        src/library/library_database.hpp
// Purpose:     High-speed SQLite3 WAL + FTS5 music library database
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-15
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

#pragma once

// SPDX-License-Identifier: GPL-3.0-or-later

#include "core/string_pool.hpp"

#include <QHash>
#include <QString>

#include <sqlite3.h>

#include <cstdint>
#include <expected>
#include <mutex>
#include <vector>

namespace dobar::library {

struct TrackRecord {
    std::int64_t id {0};
    QString path;
    std::int64_t mtime {0};
    QString title;
    QString artist;
    QString album_artist;
    QString album;
    QString genre;
    int track_number {0};
    int year {0};
    std::int64_t duration_ms {0};
    int bitrate_kbps {0};
    int sample_rate_hz {0};
    int bit_depth {0};
    QString codec;
    double replay_gain_db {0.0};
    double replay_gain_peak {1.0};
    QString cover_art_path;
    int play_count {0};
    std::int64_t last_played_at {0};
};

struct GenreSummary {
    QString name;
    int track_count {0};
};

struct RadioStationRecord {
    std::int64_t id {0};
    QString name;
    QString url;
    QString genre;
    QString country;
    QString logo_url;
};

struct AlbumSummary {
    QString album;
    QString artist;
    int year {0};
    int track_count {0};
    std::int64_t total_duration_ms {0};
    QString cover_art_path;
};

struct ArtistSummary {
    QString artist;
    int album_count {0};
    int track_count {0};
    QString cover_art_path;
};

class LibraryDatabase {
public:
    LibraryDatabase() = default;
    ~LibraryDatabase();

    LibraryDatabase(const LibraryDatabase &) = delete;
    LibraryDatabase &operator=(const LibraryDatabase &) = delete;

    [[nodiscard]] std::expected<void, QString> Open(const QString &db_path);
    void Close();
    [[nodiscard]] bool IsOpen() const;

    bool BeginTransaction();
    bool CommitTransaction();

    [[nodiscard]] QHash<QString, std::int64_t> LoadPathMtimes();
    bool UpsertTrack(const TrackRecord &track);
    bool RemoveTrackByPath(const QString &path);
    bool RecordPlay(const QString &path);

    [[nodiscard]] std::vector<TrackRecord> QueryTracks(const QString &search = {},
                                                       const QString &artist_filter = {},
                                                       const QString &album_filter = {},
                                                       const QString &genre_filter = {});
    [[nodiscard]] std::vector<TrackRecord> QueryRecentlyPlayed(const QString &search = {}, int limit = 100);
    [[nodiscard]] std::vector<TrackRecord> QueryFrequentlyPlayed(const QString &search = {}, int limit = 100);
    [[nodiscard]] std::vector<GenreSummary> QueryGenres();
    [[nodiscard]] std::vector<AlbumSummary> QueryAlbums(const QString &search = {},
                                                        const QString &artist_filter = {});
    [[nodiscard]] std::vector<ArtistSummary> QueryArtists(const QString &search = {});
    [[nodiscard]] std::vector<RadioStationRecord> QueryRadioStations();
    bool UpsertRadioStation(const RadioStationRecord &station);
    bool UpdateRadioStation(const RadioStationRecord &station);
    bool DeleteRadioStation(std::int64_t id);
    [[nodiscard]] int TrackCount();
    [[nodiscard]] int AlbumCount();
    [[nodiscard]] int ArtistCount();

private:
    [[nodiscard]] std::expected<void, QString> InitializeSchema();
    [[nodiscard]] bool ExecSimple(const char *sql);

    mutable std::mutex m_mutex;
    sqlite3 *m_db {nullptr};
    core::StringPool m_string_pool;
};

} // namespace dobar::library
