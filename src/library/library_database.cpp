// /////////////////////////////////////////////////////////////////////////////
// Name:        src/library/library_database.cpp
// Purpose:     High-speed SQLite3 WAL + FTS5 music library database
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-15
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

// SPDX-License-Identifier: GPL-3.0-or-later

#include "library/library_database.hpp"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>

namespace dobar::library {

namespace {

struct StmtGuard {
    sqlite3_stmt *stmt {nullptr};
    ~StmtGuard() {
        if (stmt) {
            sqlite3_finalize(stmt);
        }
    }
};

[[nodiscard]] QString col_text(sqlite3_stmt *stmt, int col) {
    const auto *txt = sqlite3_column_text(stmt, col);
    return txt ? QString::fromUtf8(reinterpret_cast<const char *>(txt)) : QString {};
}

void bind_text(sqlite3_stmt *stmt, int idx, const QString &val) {
    const QByteArray utf8 = val.toUtf8();
    sqlite3_bind_text(stmt, idx, utf8.constData(), static_cast<int>(utf8.size()), SQLITE_TRANSIENT);
}

[[nodiscard]] QString build_fts_query(const QString &raw) {
    const QStringList tokens = raw.trimmed().split(u' ', Qt::SkipEmptyParts);
    QStringList safe_terms;
    for (const QString &t : tokens) {
        QString cleaned;
        cleaned.reserve(t.size());
        for (QChar ch : t) {
            if (ch.isLetterOrNumber()) {
                cleaned.append(ch);
            }
        }
        if (!cleaned.isEmpty()) {
            safe_terms.append(cleaned + u'*');
        }
    }
    return safe_terms.join(u' ');
}

} // namespace

LibraryDatabase::~LibraryDatabase() {
    Close();
}

std::expected<void, QString> LibraryDatabase::Open(const QString &db_path) {
    std::scoped_lock lock(m_mutex);
    if (m_db) {
        sqlite3_close(m_db);
        m_db = nullptr;
    }

    if (db_path != QLatin1StringView(":memory:")) {
        QDir().mkpath(QFileInfo(db_path).absolutePath());
    }

    const QByteArray utf8 = db_path.toUtf8();
    if (sqlite3_open(utf8.constData(), &m_db) != SQLITE_OK) {
        const QString err = m_db ? QString::fromUtf8(sqlite3_errmsg(m_db)) : QStringLiteral("Out of memory");
        if (m_db) {
            sqlite3_close(m_db);
            m_db = nullptr;
        }
        return std::unexpected(err);
    }

    return InitializeSchema();
}

void LibraryDatabase::Close() {
    std::scoped_lock lock(m_mutex);
    if (m_db) {
        sqlite3_close(m_db);
        m_db = nullptr;
    }
    m_string_pool.Clear();
}

bool LibraryDatabase::IsOpen() const {
    std::scoped_lock lock(m_mutex);
    return m_db != nullptr;
}

bool LibraryDatabase::ExecSimple(const char *sql) {
    if (!m_db) {
        return false;
    }
    char *err_msg = nullptr;
    const int rc = sqlite3_exec(m_db, sql, nullptr, nullptr, &err_msg);
    if (err_msg) {
        sqlite3_free(err_msg);
    }
    return rc == SQLITE_OK;
}

std::expected<void, QString> LibraryDatabase::InitializeSchema() {
    (void)ExecSimple("PRAGMA journal_mode=WAL;");
    (void)ExecSimple("PRAGMA synchronous=NORMAL;");
    (void)ExecSimple("PRAGMA temp_store=MEMORY;");
    (void)ExecSimple("PRAGMA cache_size=-8000;");

    static constexpr const char *SCHEMA_SQL = R"SQL(
        CREATE TABLE IF NOT EXISTS tracks (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            path TEXT NOT NULL UNIQUE,
            mtime INTEGER NOT NULL DEFAULT 0,
            title TEXT NOT NULL DEFAULT '',
            artist TEXT NOT NULL DEFAULT '',
            album_artist TEXT NOT NULL DEFAULT '',
            album TEXT NOT NULL DEFAULT '',
            genre TEXT NOT NULL DEFAULT '',
            track_number INTEGER NOT NULL DEFAULT 0,
            year INTEGER NOT NULL DEFAULT 0,
            duration_ms INTEGER NOT NULL DEFAULT 0,
            bitrate_kbps INTEGER NOT NULL DEFAULT 0,
            sample_rate_hz INTEGER NOT NULL DEFAULT 0,
            bit_depth INTEGER NOT NULL DEFAULT 0,
            codec TEXT NOT NULL DEFAULT '',
            replay_gain_db REAL NOT NULL DEFAULT 0.0,
            replay_gain_peak REAL NOT NULL DEFAULT 1.0,
            cover_art_path TEXT NOT NULL DEFAULT '',
            play_count INTEGER NOT NULL DEFAULT 0,
            last_played_at INTEGER NOT NULL DEFAULT 0
        );

        CREATE TABLE IF NOT EXISTS radio_stations (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            name TEXT NOT NULL,
            url TEXT NOT NULL UNIQUE,
            genre TEXT NOT NULL DEFAULT '',
            country TEXT NOT NULL DEFAULT '',
            logo_url TEXT NOT NULL DEFAULT '',
            created_at INTEGER NOT NULL DEFAULT 0
        );

        CREATE INDEX IF NOT EXISTS idx_tracks_artist ON tracks(artist);
        CREATE INDEX IF NOT EXISTS idx_tracks_album ON tracks(album);
        CREATE INDEX IF NOT EXISTS idx_tracks_genre ON tracks(genre);

        CREATE VIRTUAL TABLE IF NOT EXISTS tracks_fts USING fts5(
            title, artist, album, genre,
            content='tracks',
            content_rowid='id'
        );

        CREATE TRIGGER IF NOT EXISTS tracks_ai AFTER INSERT ON tracks BEGIN
            INSERT INTO tracks_fts(rowid, title, artist, album, genre)
            VALUES (new.id, new.title, new.artist, new.album, new.genre);
        END;

        CREATE TRIGGER IF NOT EXISTS tracks_ad AFTER DELETE ON tracks BEGIN
            INSERT INTO tracks_fts(tracks_fts, rowid, title, artist, album, genre)
            VALUES ('delete', old.id, old.title, old.artist, old.album, old.genre);
        END;

        CREATE TRIGGER IF NOT EXISTS tracks_au AFTER UPDATE ON tracks BEGIN
            INSERT INTO tracks_fts(tracks_fts, rowid, title, artist, album, genre)
            VALUES ('delete', old.id, old.title, old.artist, old.album, old.genre);
            INSERT INTO tracks_fts(rowid, title, artist, album, genre)
            VALUES (new.id, new.title, new.artist, new.album, new.genre);
        END;
    )SQL";

    if (!ExecSimple(SCHEMA_SQL)) {
        return std::unexpected(QString::fromUtf8(sqlite3_errmsg(m_db)));
    }
    // Safe migration for existing library.db files created prior to play history tracking
    (void)ExecSimple("ALTER TABLE tracks ADD COLUMN play_count INTEGER NOT NULL DEFAULT 0;");
    (void)ExecSimple("ALTER TABLE tracks ADD COLUMN last_played_at INTEGER NOT NULL DEFAULT 0;");
    (void)ExecSimple("CREATE INDEX IF NOT EXISTS idx_tracks_last_played ON tracks(last_played_at DESC);");
    (void)ExecSimple("CREATE INDEX IF NOT EXISTS idx_tracks_play_count ON tracks(play_count DESC);");
    return {};
}

bool LibraryDatabase::BeginTransaction() {
    std::scoped_lock lock(m_mutex);
    return ExecSimple("BEGIN IMMEDIATE;");
}

bool LibraryDatabase::CommitTransaction() {
    std::scoped_lock lock(m_mutex);
    return ExecSimple("COMMIT;");
}

QHash<QString, std::int64_t> LibraryDatabase::LoadPathMtimes() {
    std::scoped_lock lock(m_mutex);
    QHash<QString, std::int64_t> result;
    if (!m_db) {
        return result;
    }
    StmtGuard guard;
    if (sqlite3_prepare_v2(m_db, "SELECT path, mtime FROM tracks;", -1, &guard.stmt, nullptr) != SQLITE_OK) {
        return result;
    }
    while (sqlite3_step(guard.stmt) == SQLITE_ROW) {
        result.insert(col_text(guard.stmt, 0), sqlite3_column_int64(guard.stmt, 1));
    }
    return result;
}

bool LibraryDatabase::UpsertTrack(const TrackRecord &track) {
    std::scoped_lock lock(m_mutex);
    if (!m_db) {
        return false;
    }
    static constexpr const char *SQL = R"SQL(
        INSERT INTO tracks(
            path, mtime, title, artist, album_artist, album, genre,
            track_number, year, duration_ms, bitrate_kbps, sample_rate_hz,
            bit_depth, codec, replay_gain_db, replay_gain_peak, cover_art_path
        ) VALUES (?1,?2,?3,?4,?5,?6,?7,?8,?9,?10,?11,?12,?13,?14,?15,?16,?17)
        ON CONFLICT(path) DO UPDATE SET
            mtime=excluded.mtime,
            title=excluded.title,
            artist=excluded.artist,
            album_artist=excluded.album_artist,
            album=excluded.album,
            genre=excluded.genre,
            track_number=excluded.track_number,
            year=excluded.year,
            duration_ms=excluded.duration_ms,
            bitrate_kbps=excluded.bitrate_kbps,
            sample_rate_hz=excluded.sample_rate_hz,
            bit_depth=excluded.bit_depth,
            codec=excluded.codec,
            replay_gain_db=excluded.replay_gain_db,
            replay_gain_peak=excluded.replay_gain_peak,
            cover_art_path=excluded.cover_art_path;
    )SQL";

    StmtGuard guard;
    if (sqlite3_prepare_v2(m_db, SQL, -1, &guard.stmt, nullptr) != SQLITE_OK) {
        return false;
    }
    bind_text(guard.stmt, 1, track.path);
    sqlite3_bind_int64(guard.stmt, 2, track.mtime);
    bind_text(guard.stmt, 3, track.title);
    bind_text(guard.stmt, 4, track.artist);
    bind_text(guard.stmt, 5, track.album_artist);
    bind_text(guard.stmt, 6, track.album);
    bind_text(guard.stmt, 7, track.genre);
    sqlite3_bind_int(guard.stmt, 8, track.track_number);
    sqlite3_bind_int(guard.stmt, 9, track.year);
    sqlite3_bind_int64(guard.stmt, 10, track.duration_ms);
    sqlite3_bind_int(guard.stmt, 11, track.bitrate_kbps);
    sqlite3_bind_int(guard.stmt, 12, track.sample_rate_hz);
    sqlite3_bind_int(guard.stmt, 13, track.bit_depth);
    bind_text(guard.stmt, 14, track.codec);
    sqlite3_bind_double(guard.stmt, 15, track.replay_gain_db);
    sqlite3_bind_double(guard.stmt, 16, track.replay_gain_peak);
    bind_text(guard.stmt, 17, track.cover_art_path);

    return sqlite3_step(guard.stmt) == SQLITE_DONE;
}

bool LibraryDatabase::RemoveTrackByPath(const QString &path) {
    std::scoped_lock lock(m_mutex);
    if (!m_db) {
        return false;
    }
    StmtGuard guard;
    if (sqlite3_prepare_v2(m_db, "DELETE FROM tracks WHERE path = ?1;", -1, &guard.stmt, nullptr) != SQLITE_OK) {
        return false;
    }
    bind_text(guard.stmt, 1, path);
    return sqlite3_step(guard.stmt) == SQLITE_DONE;
}

bool LibraryDatabase::RecordPlay(const QString &path) {
    std::scoped_lock lock(m_mutex);
    if (!m_db || path.isEmpty()) {
        return false;
    }
    StmtGuard guard;
    static constexpr const char *SQL =
        "UPDATE tracks SET play_count = play_count + 1, last_played_at = ?1 WHERE path = ?2;";
    if (sqlite3_prepare_v2(m_db, SQL, -1, &guard.stmt, nullptr) != SQLITE_OK) {
        return false;
    }
    sqlite3_bind_int64(guard.stmt, 1, QDateTime::currentSecsSinceEpoch());
    bind_text(guard.stmt, 2, path);
    return sqlite3_step(guard.stmt) == SQLITE_DONE;
}

std::vector<TrackRecord> LibraryDatabase::QueryTracks(const QString &search,
                                                      const QString &artist_filter,
                                                      const QString &album_filter,
                                                      const QString &genre_filter) {
    std::scoped_lock lock(m_mutex);
    std::vector<TrackRecord> out;
    if (!m_db) {
        return out;
    }

    const QString fts = build_fts_query(search);
    QString sql = QStringLiteral(
        "SELECT t.id, t.path, t.mtime, t.title, t.artist, t.album_artist, t.album, t.genre, "
        "t.track_number, t.year, t.duration_ms, t.bitrate_kbps, t.sample_rate_hz, t.bit_depth, "
        "t.codec, t.replay_gain_db, t.replay_gain_peak, t.cover_art_path, t.play_count, t.last_played_at "
        "FROM tracks t ");

    QStringList conditions;
    if (!fts.isEmpty()) {
        sql += QStringLiteral("JOIN tracks_fts f ON f.rowid = t.id ");
        conditions.append(QStringLiteral("tracks_fts MATCH ?"));
    }
    if (!artist_filter.isEmpty()) {
        conditions.append(QStringLiteral("t.artist = ?"));
    }
    if (!album_filter.isEmpty()) {
        conditions.append(QStringLiteral("t.album = ?"));
    }
    const bool unknown_genre = (genre_filter.compare(QLatin1StringView("Unknown"), Qt::CaseInsensitive) == 0);
    if (!genre_filter.isEmpty()) {
        if (unknown_genre) {
            conditions.append(QStringLiteral("(TRIM(t.genre) = '' OR LOWER(TRIM(t.genre)) = 'unknown')"));
        } else {
            conditions.append(QStringLiteral("LOWER(TRIM(t.genre)) = LOWER(?)"));
        }
    }

    if (!conditions.isEmpty()) {
        sql += QStringLiteral("WHERE ") + conditions.join(QStringLiteral(" AND ")) + u' ';
    }
    sql += QStringLiteral("ORDER BY t.album COLLATE NOCASE, t.track_number, t.title COLLATE NOCASE;");

    StmtGuard guard;
    const QByteArray sql_utf8 = sql.toUtf8();
    if (sqlite3_prepare_v2(m_db, sql_utf8.constData(), -1, &guard.stmt, nullptr) != SQLITE_OK) {
        return out;
    }

    int bind_idx = 1;
    if (!fts.isEmpty()) {
        bind_text(guard.stmt, bind_idx++, fts);
    }
    if (!artist_filter.isEmpty()) {
        bind_text(guard.stmt, bind_idx++, artist_filter);
    }
    if (!album_filter.isEmpty()) {
        bind_text(guard.stmt, bind_idx++, album_filter);
    }
    if (!genre_filter.isEmpty() && !unknown_genre) {
        bind_text(guard.stmt, bind_idx++, genre_filter.trimmed());
    }

    while (sqlite3_step(guard.stmt) == SQLITE_ROW) {
        TrackRecord rec;
        rec.id = sqlite3_column_int64(guard.stmt, 0);
        rec.path = col_text(guard.stmt, 1);
        rec.mtime = sqlite3_column_int64(guard.stmt, 2);
        rec.title = col_text(guard.stmt, 3);
        rec.artist = m_string_pool.Intern(col_text(guard.stmt, 4));
        rec.album_artist = m_string_pool.Intern(col_text(guard.stmt, 5));
        rec.album = m_string_pool.Intern(col_text(guard.stmt, 6));
        rec.genre = m_string_pool.Intern(col_text(guard.stmt, 7));
        rec.track_number = sqlite3_column_int(guard.stmt, 8);
        rec.year = sqlite3_column_int(guard.stmt, 9);
        rec.duration_ms = sqlite3_column_int64(guard.stmt, 10);
        rec.bitrate_kbps = sqlite3_column_int(guard.stmt, 11);
        rec.sample_rate_hz = sqlite3_column_int(guard.stmt, 12);
        rec.bit_depth = sqlite3_column_int(guard.stmt, 13);
        rec.codec = m_string_pool.Intern(col_text(guard.stmt, 14));
        rec.replay_gain_db = sqlite3_column_double(guard.stmt, 15);
        rec.replay_gain_peak = sqlite3_column_double(guard.stmt, 16);
        rec.cover_art_path = m_string_pool.Intern(col_text(guard.stmt, 17));
        rec.play_count = sqlite3_column_int(guard.stmt, 18);
        rec.last_played_at = sqlite3_column_int64(guard.stmt, 19);
        out.push_back(std::move(rec));
    }

    return out;
}

std::vector<TrackRecord> LibraryDatabase::QueryRecentlyPlayed(const QString &search, int limit) {
    std::scoped_lock lock(m_mutex);
    std::vector<TrackRecord> out;
    if (!m_db) {
        return out;
    }
    const QString fts = build_fts_query(search);
    QString sql = QStringLiteral(
        "SELECT t.id, t.path, t.mtime, t.title, t.artist, t.album_artist, t.album, t.genre, "
        "t.track_number, t.year, t.duration_ms, t.bitrate_kbps, t.sample_rate_hz, t.bit_depth, "
        "t.codec, t.replay_gain_db, t.replay_gain_peak, t.cover_art_path, t.play_count, t.last_played_at "
        "FROM tracks t ");
    if (!fts.isEmpty()) {
        sql += QStringLiteral("JOIN tracks_fts f ON f.rowid = t.id WHERE tracks_fts MATCH ? AND t.last_played_at > 0 ");
    } else {
        sql += QStringLiteral("WHERE t.last_played_at > 0 ");
    }
    sql += QStringLiteral("ORDER BY t.last_played_at DESC LIMIT ?;");

    StmtGuard guard;
    const QByteArray sql_utf8 = sql.toUtf8();
    if (sqlite3_prepare_v2(m_db, sql_utf8.constData(), -1, &guard.stmt, nullptr) != SQLITE_OK) {
        return out;
    }
    int idx = 1;
    if (!fts.isEmpty()) {
        bind_text(guard.stmt, idx++, fts);
    }
    sqlite3_bind_int(guard.stmt, idx, std::max(1, limit));

    while (sqlite3_step(guard.stmt) == SQLITE_ROW) {
        TrackRecord rec;
        rec.id = sqlite3_column_int64(guard.stmt, 0);
        rec.path = col_text(guard.stmt, 1);
        rec.mtime = sqlite3_column_int64(guard.stmt, 2);
        rec.title = col_text(guard.stmt, 3);
        rec.artist = m_string_pool.Intern(col_text(guard.stmt, 4));
        rec.album_artist = m_string_pool.Intern(col_text(guard.stmt, 5));
        rec.album = m_string_pool.Intern(col_text(guard.stmt, 6));
        rec.genre = m_string_pool.Intern(col_text(guard.stmt, 7));
        rec.track_number = sqlite3_column_int(guard.stmt, 8);
        rec.year = sqlite3_column_int(guard.stmt, 9);
        rec.duration_ms = sqlite3_column_int64(guard.stmt, 10);
        rec.bitrate_kbps = sqlite3_column_int(guard.stmt, 11);
        rec.sample_rate_hz = sqlite3_column_int(guard.stmt, 12);
        rec.bit_depth = sqlite3_column_int(guard.stmt, 13);
        rec.codec = m_string_pool.Intern(col_text(guard.stmt, 14));
        rec.replay_gain_db = sqlite3_column_double(guard.stmt, 15);
        rec.replay_gain_peak = sqlite3_column_double(guard.stmt, 16);
        rec.cover_art_path = m_string_pool.Intern(col_text(guard.stmt, 17));
        rec.play_count = sqlite3_column_int(guard.stmt, 18);
        rec.last_played_at = sqlite3_column_int64(guard.stmt, 19);
        out.push_back(std::move(rec));
    }
    return out;
}

std::vector<TrackRecord> LibraryDatabase::QueryFrequentlyPlayed(const QString &search, int limit) {
    std::scoped_lock lock(m_mutex);
    std::vector<TrackRecord> out;
    if (!m_db) {
        return out;
    }
    const QString fts = build_fts_query(search);
    QString sql = QStringLiteral(
        "SELECT t.id, t.path, t.mtime, t.title, t.artist, t.album_artist, t.album, t.genre, "
        "t.track_number, t.year, t.duration_ms, t.bitrate_kbps, t.sample_rate_hz, t.bit_depth, "
        "t.codec, t.replay_gain_db, t.replay_gain_peak, t.cover_art_path, t.play_count, t.last_played_at "
        "FROM tracks t ");
    if (!fts.isEmpty()) {
        sql += QStringLiteral("JOIN tracks_fts f ON f.rowid = t.id WHERE tracks_fts MATCH ? AND t.play_count > 0 ");
    } else {
        sql += QStringLiteral("WHERE t.play_count > 0 ");
    }
    sql += QStringLiteral("ORDER BY t.play_count DESC, t.last_played_at DESC LIMIT ?;");

    StmtGuard guard;
    const QByteArray sql_utf8 = sql.toUtf8();
    if (sqlite3_prepare_v2(m_db, sql_utf8.constData(), -1, &guard.stmt, nullptr) != SQLITE_OK) {
        return out;
    }
    int idx = 1;
    if (!fts.isEmpty()) {
        bind_text(guard.stmt, idx++, fts);
    }
    sqlite3_bind_int(guard.stmt, idx, std::max(1, limit));

    while (sqlite3_step(guard.stmt) == SQLITE_ROW) {
        TrackRecord rec;
        rec.id = sqlite3_column_int64(guard.stmt, 0);
        rec.path = col_text(guard.stmt, 1);
        rec.mtime = sqlite3_column_int64(guard.stmt, 2);
        rec.title = col_text(guard.stmt, 3);
        rec.artist = m_string_pool.Intern(col_text(guard.stmt, 4));
        rec.album_artist = m_string_pool.Intern(col_text(guard.stmt, 5));
        rec.album = m_string_pool.Intern(col_text(guard.stmt, 6));
        rec.genre = m_string_pool.Intern(col_text(guard.stmt, 7));
        rec.track_number = sqlite3_column_int(guard.stmt, 8);
        rec.year = sqlite3_column_int(guard.stmt, 9);
        rec.duration_ms = sqlite3_column_int64(guard.stmt, 10);
        rec.bitrate_kbps = sqlite3_column_int(guard.stmt, 11);
        rec.sample_rate_hz = sqlite3_column_int(guard.stmt, 12);
        rec.bit_depth = sqlite3_column_int(guard.stmt, 13);
        rec.codec = m_string_pool.Intern(col_text(guard.stmt, 14));
        rec.replay_gain_db = sqlite3_column_double(guard.stmt, 15);
        rec.replay_gain_peak = sqlite3_column_double(guard.stmt, 16);
        rec.cover_art_path = m_string_pool.Intern(col_text(guard.stmt, 17));
        rec.play_count = sqlite3_column_int(guard.stmt, 18);
        rec.last_played_at = sqlite3_column_int64(guard.stmt, 19);
        out.push_back(std::move(rec));
    }
    return out;
}

std::vector<GenreSummary> LibraryDatabase::QueryGenres() {
    std::scoped_lock lock(m_mutex);
    std::vector<GenreSummary> out;
    if (!m_db) {
        return out;
    }
    // Case-insensitive merge (MIN picks capitalized ASCII form e.g. 'Genre' over 'genre');
    // untagged tracks grouped under 'Unknown' at the end.
    static constexpr const char *SQL = R"SQL(
        SELECT
            CASE WHEN TRIM(genre) = '' OR LOWER(TRIM(genre)) = 'unknown'
                 THEN 'Unknown'
                 ELSE MIN(TRIM(genre))
            END AS display_name,
            COUNT(*) AS cnt,
            CASE WHEN TRIM(genre) = '' OR LOWER(TRIM(genre)) = 'unknown' THEN 1 ELSE 0 END AS is_unknown
        FROM tracks
        GROUP BY LOWER(CASE WHEN TRIM(genre) = '' THEN 'unknown' ELSE TRIM(genre) END)
        ORDER BY is_unknown ASC, display_name COLLATE NOCASE ASC;
    )SQL";

    StmtGuard guard;
    if (sqlite3_prepare_v2(m_db, SQL, -1, &guard.stmt, nullptr) != SQLITE_OK) {
        return out;
    }
    while (sqlite3_step(guard.stmt) == SQLITE_ROW) {
        out.push_back(GenreSummary {
            .name = m_string_pool.Intern(col_text(guard.stmt, 0)),
            .track_count = sqlite3_column_int(guard.stmt, 1),
        });
    }
    return out;
}

std::vector<RadioStationRecord> LibraryDatabase::QueryRadioStations() {
    std::scoped_lock lock(m_mutex);
    std::vector<RadioStationRecord> out;
    if (!m_db) {
        return out;
    }
    StmtGuard guard;
    static constexpr const char *SQL =
        "SELECT id, name, url, genre, country, logo_url FROM radio_stations ORDER BY name COLLATE NOCASE;";
    if (sqlite3_prepare_v2(m_db, SQL, -1, &guard.stmt, nullptr) != SQLITE_OK) {
        return out;
    }
    while (sqlite3_step(guard.stmt) == SQLITE_ROW) {
        out.push_back(RadioStationRecord {
            .id = sqlite3_column_int64(guard.stmt, 0),
            .name = col_text(guard.stmt, 1),
            .url = col_text(guard.stmt, 2),
            .genre = col_text(guard.stmt, 3),
            .country = col_text(guard.stmt, 4),
            .logo_url = col_text(guard.stmt, 5),
        });
    }
    return out;
}

bool LibraryDatabase::UpsertRadioStation(const RadioStationRecord &station) {
    std::scoped_lock lock(m_mutex);
    if (!m_db || station.name.trimmed().isEmpty() || station.url.trimmed().isEmpty()) {
        return false;
    }
    static constexpr const char *SQL = R"SQL(
        INSERT INTO radio_stations(name, url, genre, country, logo_url, created_at)
        VALUES (?1, ?2, ?3, ?4, ?5, ?6)
        ON CONFLICT(url) DO UPDATE SET
            name=excluded.name,
            genre=excluded.genre,
            country=excluded.country,
            logo_url=excluded.logo_url;
    )SQL";
    StmtGuard guard;
    if (sqlite3_prepare_v2(m_db, SQL, -1, &guard.stmt, nullptr) != SQLITE_OK) {
        return false;
    }
    bind_text(guard.stmt, 1, station.name.trimmed());
    bind_text(guard.stmt, 2, station.url.trimmed());
    bind_text(guard.stmt, 3, station.genre.trimmed());
    bind_text(guard.stmt, 4, station.country.trimmed());
    bind_text(guard.stmt, 5, station.logo_url.trimmed());
    sqlite3_bind_int64(guard.stmt, 6, QDateTime::currentSecsSinceEpoch());
    return sqlite3_step(guard.stmt) == SQLITE_DONE;
}

bool LibraryDatabase::UpdateRadioStation(const RadioStationRecord &station) {
    std::scoped_lock lock(m_mutex);
    if (!m_db || station.id <= 0 || station.name.trimmed().isEmpty() || station.url.trimmed().isEmpty()) {
        return false;
    }
    static constexpr const char *SQL =
        "UPDATE radio_stations SET name=?1, url=?2, genre=?3, country=?4, logo_url=?5 WHERE id=?6;";
    StmtGuard guard;
    if (sqlite3_prepare_v2(m_db, SQL, -1, &guard.stmt, nullptr) != SQLITE_OK) {
        return false;
    }
    bind_text(guard.stmt, 1, station.name.trimmed());
    bind_text(guard.stmt, 2, station.url.trimmed());
    bind_text(guard.stmt, 3, station.genre.trimmed());
    bind_text(guard.stmt, 4, station.country.trimmed());
    bind_text(guard.stmt, 5, station.logo_url.trimmed());
    sqlite3_bind_int64(guard.stmt, 6, station.id);
    return sqlite3_step(guard.stmt) == SQLITE_DONE;
}

bool LibraryDatabase::DeleteRadioStation(std::int64_t id) {
    std::scoped_lock lock(m_mutex);
    if (!m_db || id <= 0) {
        return false;
    }
    StmtGuard guard;
    if (sqlite3_prepare_v2(m_db, "DELETE FROM radio_stations WHERE id=?1;", -1, &guard.stmt, nullptr) != SQLITE_OK) {
        return false;
    }
    sqlite3_bind_int64(guard.stmt, 1, id);
    return sqlite3_step(guard.stmt) == SQLITE_DONE;
}

std::vector<AlbumSummary> LibraryDatabase::QueryAlbums(const QString &search,
                                                       const QString &artist_filter) {
    std::scoped_lock lock(m_mutex);
    std::vector<AlbumSummary> out;
    if (!m_db) {
        return out;
    }

    const QString fts = build_fts_query(search);
    QString sql = QStringLiteral(
        "SELECT COALESCE(NULLIF(t.album, ''), 'Unknown Album') AS alb, "
        "COALESCE(NULLIF(t.album_artist, ''), NULLIF(t.artist, ''), 'Unknown Artist') AS art, "
        "MAX(t.year), COUNT(*), SUM(t.duration_ms), MAX(t.cover_art_path) "
        "FROM tracks t ");

    QStringList conds;
    if (!fts.isEmpty()) {
        sql += QStringLiteral("JOIN tracks_fts f ON f.rowid = t.id ");
        conds.append(QStringLiteral("tracks_fts MATCH ?"));
    }
    if (!artist_filter.isEmpty()) {
        conds.append(QStringLiteral("t.artist = ?"));
    }
    if (!conds.isEmpty()) {
        sql += QStringLiteral("WHERE ") + conds.join(QStringLiteral(" AND ")) + u' ';
    }
    sql += QStringLiteral("GROUP BY alb, art ORDER BY alb COLLATE NOCASE;");

    StmtGuard guard;
    const QByteArray sql_utf8 = sql.toUtf8();
    if (sqlite3_prepare_v2(m_db, sql_utf8.constData(), -1, &guard.stmt, nullptr) != SQLITE_OK) {
        return out;
    }

    int idx = 1;
    if (!fts.isEmpty()) {
        bind_text(guard.stmt, idx++, fts);
    }
    if (!artist_filter.isEmpty()) {
        bind_text(guard.stmt, idx++, artist_filter);
    }

    while (sqlite3_step(guard.stmt) == SQLITE_ROW) {
        out.push_back(AlbumSummary {
            .album = m_string_pool.Intern(col_text(guard.stmt, 0)),
            .artist = m_string_pool.Intern(col_text(guard.stmt, 1)),
            .year = sqlite3_column_int(guard.stmt, 2),
            .track_count = sqlite3_column_int(guard.stmt, 3),
            .total_duration_ms = sqlite3_column_int64(guard.stmt, 4),
            .cover_art_path = m_string_pool.Intern(col_text(guard.stmt, 5)),
        });
    }
    return out;
}

std::vector<ArtistSummary> LibraryDatabase::QueryArtists(const QString &search) {
    std::scoped_lock lock(m_mutex);
    std::vector<ArtistSummary> out;
    if (!m_db) {
        return out;
    }

    const QString fts = build_fts_query(search);
    QString sql = QStringLiteral(
        "SELECT COALESCE(NULLIF(t.artist, ''), 'Unknown Artist') AS art, "
        "COUNT(DISTINCT t.album), COUNT(*), MAX(t.cover_art_path) "
        "FROM tracks t ");
    if (!fts.isEmpty()) {
        sql += QStringLiteral("JOIN tracks_fts f ON f.rowid = t.id WHERE tracks_fts MATCH ? ");
    }
    sql += QStringLiteral("GROUP BY art ORDER BY art COLLATE NOCASE;");

    StmtGuard guard;
    const QByteArray sql_utf8 = sql.toUtf8();
    if (sqlite3_prepare_v2(m_db, sql_utf8.constData(), -1, &guard.stmt, nullptr) != SQLITE_OK) {
        return out;
    }
    if (!fts.isEmpty()) {
        bind_text(guard.stmt, 1, fts);
    }

    while (sqlite3_step(guard.stmt) == SQLITE_ROW) {
        out.push_back(ArtistSummary {
            .artist = m_string_pool.Intern(col_text(guard.stmt, 0)),
            .album_count = sqlite3_column_int(guard.stmt, 1),
            .track_count = sqlite3_column_int(guard.stmt, 2),
            .cover_art_path = m_string_pool.Intern(col_text(guard.stmt, 3)),
        });
    }
    return out;
}

int LibraryDatabase::TrackCount() {
    std::scoped_lock lock(m_mutex);
    if (!m_db) {
        return 0;
    }
    StmtGuard guard;
    if (sqlite3_prepare_v2(m_db, "SELECT COUNT(*) FROM tracks;", -1, &guard.stmt, nullptr) == SQLITE_OK
        && sqlite3_step(guard.stmt) == SQLITE_ROW) {
        return sqlite3_column_int(guard.stmt, 0);
    }
    return 0;
}

int LibraryDatabase::AlbumCount() {
    std::scoped_lock lock(m_mutex);
    if (!m_db) {
        return 0;
    }
    StmtGuard guard;
    static constexpr const char *SQL =
        "SELECT COUNT(DISTINCT COALESCE(NULLIF(TRIM(album), ''), 'Unknown Album')) FROM tracks;";
    if (sqlite3_prepare_v2(m_db, SQL, -1, &guard.stmt, nullptr) == SQLITE_OK
        && sqlite3_step(guard.stmt) == SQLITE_ROW) {
        return sqlite3_column_int(guard.stmt, 0);
    }
    return 0;
}

int LibraryDatabase::ArtistCount() {
    std::scoped_lock lock(m_mutex);
    if (!m_db) {
        return 0;
    }
    StmtGuard guard;
    static constexpr const char *SQL =
        "SELECT COUNT(DISTINCT COALESCE(NULLIF(TRIM(artist), ''), 'Unknown Artist')) FROM tracks;";
    if (sqlite3_prepare_v2(m_db, SQL, -1, &guard.stmt, nullptr) == SQLITE_OK
        && sqlite3_step(guard.stmt) == SQLITE_ROW) {
        return sqlite3_column_int(guard.stmt, 0);
    }
    return 0;
}

} // namespace dobar::library
