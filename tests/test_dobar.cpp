// /////////////////////////////////////////////////////////////////////////////
// Name:        tests/test_dobar.cpp
// Purpose:     Unit tests for security validator, classifier, queue, LRC, SQLite & MDL
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-15
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

// SPDX-License-Identifier: GPL-3.0-or-later

#include "core/format_utils.hpp"
#include "core/i18n_manager.hpp"
#include "core/media_classifier.hpp"
#include "core/media_url_validator.hpp"
#include "library/library_database.hpp"
#include "media/lyrics_engine.hpp"
#include "media/play_queue_model.hpp"
#include "media/playlist_io.hpp"
#include "ui/mdl_theme.hpp"

#include <QTemporaryDir>
#include <QtTest>

class DobarTest final : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void test_url_validator_security() {
        using namespace dobar::core;

        // Disallowed schemes must be blocked
        QVERIFY(!validate_media_url(QUrl(QStringLiteral("qrc:/qml/Main.qml"))).has_value());
        QVERIFY(!validate_media_url(QUrl(QStringLiteral("javascript:alert(1)"))).has_value());
        QVERIFY(!validate_media_url(QUrl(QStringLiteral("fd://3"))).has_value());

        // Remote UNC shares must be blocked
        QVERIFY(!validate_media_url(QUrl(QStringLiteral("file://attacker.local/share/song.mp3"))).has_value());
        QVERIFY(!resolve_user_media_input(QStringLiteral("\\\\attacker\\share\\a.mp3"), QStringLiteral("/tmp")).has_value());

        // Special device nodes must be blocked on Unix
#ifdef Q_OS_UNIX
        const auto dev_res = validate_media_url(QUrl::fromLocalFile(QStringLiteral("/dev/null")));
        QVERIFY(!dev_res.has_value());
        QCOMPARE(dev_res.error(), UrlValidationError::SPECIAL_DEVICE_NODE);
#endif

        // Valid HTTPS and IPTV RTSP streams must pass
        const auto https_res = validate_media_url(QUrl(QStringLiteral("https://example.org/stream.opus")));
        QVERIFY(https_res.has_value());
        const auto rtsp_res = validate_media_url(QUrl(QStringLiteral("rtsp://iptv.example.org/live/ch1")));
        QVERIFY(rtsp_res.has_value());

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString file_path = dir.filePath(QStringLiteral("track.flac"));
        QFile f(file_path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("fLaC");
        f.close();

        const auto local_res = resolve_user_media_input(QStringLiteral("track.flac"), dir.path(), true);
        QVERIFY(local_res.has_value());
        QVERIFY(local_res->isLocalFile());
    }

    void test_media_classifier_cover_art_vs_video() {
        using namespace dobar::core;

        QCOMPARE(MediaClassifier::ClassifyUrlFast(QUrl::fromLocalFile(QStringLiteral("/music/a.flac"))), MediaKind::AUDIO);
        QCOMPARE(MediaClassifier::ClassifyUrlFast(QUrl::fromLocalFile(QStringLiteral("/videos/b.mkv"))), MediaKind::VIDEO);
        QCOMPARE(MediaClassifier::ClassifyUrlFast(QUrl::fromLocalFile(QStringLiteral("/lists/c.m3u8"))), MediaKind::PLAYLIST);

        // Embedded JPEG cover art inside FLAC must remain AUDIO (Elisa UI), never trigger Dragon Video UI
        const StreamProbeSummary cover_only {.has_audio = true, .has_moving_video = false, .has_attached_picture_only = true};
        QCOMPARE(MediaClassifier::RefineFromStreams(MediaKind::AUDIO, cover_only), MediaKind::AUDIO);

        // Moving video stream triggers VIDEO (Dragon UI)
        const StreamProbeSummary real_video {.has_audio = true, .has_moving_video = true, .has_attached_picture_only = false};
        QCOMPARE(MediaClassifier::RefineFromStreams(MediaKind::VIDEO, real_video), MediaKind::VIDEO);

        // Audio-only MP4 refines to AUDIO
        const StreamProbeSummary audio_mp4 {.has_audio = true, .has_moving_video = false, .has_attached_picture_only = false};
        QCOMPARE(MediaClassifier::RefineFromStreams(MediaKind::VIDEO, audio_mp4), MediaKind::AUDIO);
    }

    void test_play_queue_and_m3u8_roundtrip() {
        using namespace dobar::media;

        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        PlayQueueModel queue;
        std::vector<QueueItem> items {
            QueueItem {.url = QUrl::fromLocalFile(dir.filePath(QStringLiteral("01.flac"))), .title = QStringLiteral("One"), .artist = QStringLiteral("Artist A"), .album = {}, .group_title = {}, .cover_art_url = {}, .duration_ms = 180000, .kind = dobar::core::MediaKind::AUDIO},
            QueueItem {.url = QUrl::fromLocalFile(dir.filePath(QStringLiteral("02.flac"))), .title = QStringLiteral("Two"), .artist = QStringLiteral("Artist A"), .album = {}, .group_title = {}, .cover_art_url = {}, .duration_ms = 200000, .kind = dobar::core::MediaKind::AUDIO},
        };
        queue.SetItems(items, 0);
        QCOMPARE(queue.Count(), 2);
        QCOMPARE(queue.CurrentIndex(), 0);
        QVERIFY(queue.CanGoNext());
        QVERIFY(queue.AdvanceNext(false));
        QCOMPARE(queue.CurrentIndex(), 1);

        queue.SetRepeatMode(RepeatMode::ALL);
        QVERIFY(queue.AdvanceNext(true));
        QCOMPARE(queue.CurrentIndex(), 0);

        const QString m3u = dir.filePath(QStringLiteral("test.m3u8"));
        const auto saved = PlaylistIo::SaveM3u8(m3u, queue.Items());
        QVERIFY(saved.has_value());

        const auto loaded = PlaylistIo::LoadFromFile(m3u);
        QVERIFY(loaded.has_value());
        QCOMPARE(static_cast<int>(loaded->size()), 2);
    }

    void test_lyrics_lrc_parser() {
        using namespace dobar::media;

        bool synced = false;
        const QString lrc = QStringLiteral("[00:12.50]First line\n[00:25.00][01:00.00]Chorus\n");
        const auto lines = LyricsEngine::ParseLrcText(lrc, synced);
        QVERIFY(synced);
        QCOMPARE(static_cast<int>(lines.size()), 3);
        QCOMPARE(lines[0].timestamp_ms, 12500);
        QCOMPARE(lines[1].timestamp_ms, 25000);
        QCOMPARE(lines[2].timestamp_ms, 60000);
        QCOMPARE(lines[2].text, QStringLiteral("Chorus"));
    }

    void test_sqlite_wal_fts5_library() {
        using namespace dobar::library;

        LibraryDatabase db;
        QVERIFY(db.Open(QStringLiteral(":memory:")).has_value());

        TrackRecord t1;
        t1.path = QStringLiteral("/music/kind_of_blue/01.flac");
        t1.title = QStringLiteral("So What");
        t1.artist = QStringLiteral("Miles Davis");
        t1.album = QStringLiteral("Kind of Blue");
        t1.genre = QStringLiteral("Jazz");
        t1.duration_ms = 562000;
        t1.codec = QStringLiteral("FLAC");
        QVERIFY(db.UpsertTrack(t1));

        QCOMPARE(db.TrackCount(), 1);
        QCOMPARE(db.AlbumCount(), 1);
        QCOMPARE(db.ArtistCount(), 1);

        const auto hits = db.QueryTracks(QStringLiteral("Miles"));
        QCOMPARE(static_cast<int>(hits.size()), 1);
        QCOMPARE(hits.front().title, QStringLiteral("So What"));

        const auto albums = db.QueryAlbums(QStringLiteral("Blue"));
        QCOMPARE(static_cast<int>(albums.size()), 1);
    }

    void test_format_and_mdl_themes() {
        QCOMPARE(dobar::core::format_duration_ms(0), QStringLiteral("0:00"));
        QCOMPARE(dobar::core::format_duration_ms(65000), QStringLiteral("1:05"));
        QCOMPARE(dobar::core::format_duration_ms(3661000), QStringLiteral("1:01:01"));

        dobar::ui::MdlTheme theme;
        QCOMPARE(theme.ThemeId(), QStringLiteral("dobar_neon"));
        QCOMPARE(theme.Canvas(), QColor(QStringLiteral("#0B0F19")));
        QCOMPARE(theme.AvailableThemes().size(), 6);
        theme.SetDarkMode(false);
        QVERIFY(theme.Canvas().lightness() > 140);

        dobar::core::I18nManager i18n;
        QCOMPARE(i18n.AvailableLanguages().size(), 11);
        i18n.SetLanguage(QStringLiteral("sw"));
        QCOMPARE(i18n.tr(QStringLiteral("settings")), QStringLiteral("Mipangilio"));
        i18n.SetLanguage(QStringLiteral("ar"));
        QVERIFY(i18n.IsRtl());
    }

    void test_iptv_stream_classification() {
        using namespace dobar::core;

        // Remote IPTV .m3u / .m3u8 / rtsp streams must mount VideoShell upfront
        QCOMPARE(MediaClassifier::ClassifyUrlFast(QUrl(QStringLiteral("https://iptv.example.org/live/channel.m3u8"))), MediaKind::VIDEO);
        QCOMPARE(MediaClassifier::ClassifyUrlFast(QUrl(QStringLiteral("http://iptv.example.org/list.m3u"))), MediaKind::VIDEO);
        QCOMPARE(MediaClassifier::ClassifyUrlFast(QUrl(QStringLiteral("rtsp://cam.example.org/h264"))), MediaKind::VIDEO);
        // Remote direct audio stream stays AUDIO
        QCOMPARE(MediaClassifier::ClassifyUrlFast(QUrl(QStringLiteral("https://radio.example.org/jazz.mp3"))), MediaKind::AUDIO);
    }

    void test_stress_library_queue_and_lyrics() {
        using namespace dobar::library;
        using namespace dobar::media;

        // 1. Stress SQLite WAL + FTS5 with 2,000 tracks in a single transaction
        LibraryDatabase db;
        QVERIFY(db.Open(QStringLiteral(":memory:")).has_value());
        QVERIFY(db.BeginTransaction());
        for (int i = 0; i < 2000; ++i) {
            TrackRecord r;
            r.path = QStringLiteral("/music/album_%1/track_%2.flac").arg(i / 20).arg(i);
            r.title = QStringLiteral("Symphony Track %1").arg(i);
            r.artist = QStringLiteral("Artist %1").arg(i % 40);
            r.album = QStringLiteral("Album %1").arg(i / 20);
            r.genre = (i % 2 == 0) ? QStringLiteral("Jazz") : QStringLiteral("Classical");
            r.duration_ms = 210000;
            r.codec = QStringLiteral("FLAC");
            QVERIFY(db.UpsertTrack(r));
        }
        QVERIFY(db.CommitTransaction());
        QCOMPARE(db.TrackCount(), 2000);

        QElapsedTimer timer;
        timer.start();
        const auto hits = db.QueryTracks(QStringLiteral("Symphony"));
        QCOMPARE(static_cast<int>(hits.size()), 2000);
        QVERIFY(timer.elapsed() < 250);

        // 2. Stress PlayQueueModel with 500 items (shuffle, move, remove, wraparound)
        PlayQueueModel queue;
        std::vector<QueueItem> qitems;
        qitems.reserve(500);
        for (int i = 0; i < 500; ++i) {
            qitems.push_back(QueueItem {
                .url = QUrl::fromLocalFile(QStringLiteral("/tmp/s_%1.flac").arg(i)),
                .title = QStringLiteral("Track %1").arg(i),
                .artist = QStringLiteral("Artist"),
                .album = {},
                .group_title = {},
                .cover_art_url = {},
                .duration_ms = 180000,
                .kind = dobar::core::MediaKind::AUDIO,
            });
        }
        queue.SetItems(std::move(qitems), 0);
        queue.SetShuffle(true);
        queue.SetRepeatMode(RepeatMode::ALL);
        queue.moveItem(0, 250);
        queue.removeAt(100);
        QCOMPARE(queue.Count(), 499);
        for (int i = 0; i < 50; ++i) {
            QVERIFY(queue.AdvanceNext(false));
        }

        // 3. Verify live lyrics sync offset clamping & reset
        LyricsEngine lyrics;
        lyrics.adjustSyncOffsetMs(-1500);
        QCOMPARE(lyrics.SyncOffsetMs(), -1500);
        lyrics.resetSyncOffset();
        QCOMPARE(lyrics.SyncOffsetMs(), 0);
    }

    void testIptvM3uChannelParsing() {
        using namespace dobar::media;

        // Multi-channel IPTV playlist with tvg-logo and group-title
        const QString iptv_m3u = QStringLiteral(
            "#EXTM3U\n"
            "#EXTINF:-1 tvg-id=\"ch1\" tvg-logo=\"https://cdn.example.com/news.png\" group-title=\"News\",World News HD\n"
            "https://live.example.com/news/index.m3u8\n"
            "#EXTINF:-1 tvg-logo=\"file:///etc/passwd\" group-title=\"Sports\",Sports Central\n"
            "https://live.example.com/sports/index.m3u8\n");

        const auto parsed = PlaylistIo::ParseM3uContent(iptv_m3u);
        QVERIFY(!parsed.is_hls_master);
        QCOMPARE(parsed.items.size(), static_cast<std::size_t>(2));
        QCOMPARE(parsed.items[0].title, QStringLiteral("World News HD"));
        QCOMPARE(parsed.items[0].group_title, QStringLiteral("News"));
        QCOMPARE(parsed.items[0].cover_art_url, QStringLiteral("https://cdn.example.com/news.png"));
        // Non-HTTP(S) tvg-logo must be rejected for security
        QCOMPARE(parsed.items[1].title, QStringLiteral("Sports Central"));
        QCOMPARE(parsed.items[1].group_title, QStringLiteral("Sports"));
        QVERIFY(parsed.items[1].cover_art_url.isEmpty());

        // HLS adaptive-bitrate master playlist should be flagged as HLS master
        const QString hls_master = QStringLiteral(
            "#EXTM3U\n"
            "#EXT-X-STREAM-INF:BANDWIDTH=1280000,RESOLUTION=720x480\n"
            "low.m3u8\n"
            "#EXT-X-STREAM-INF:BANDWIDTH=4800000,RESOLUTION=1920x1080\n"
            "high.m3u8\n");

        const auto parsed_hls = PlaylistIo::ParseM3uContent(hls_master);
        QVERIFY(parsed_hls.is_hls_master);

        // Verify srt://, rtp://, udp://@239.x.x.x:port allowed while smb:// & UNC remain blocked
        QVERIFY(dobar::core::resolve_user_media_input(QStringLiteral("srt://stream.example.com:9000"), QStringLiteral("/tmp"), false).has_value());
        QVERIFY(dobar::core::resolve_user_media_input(QStringLiteral("rtp://239.0.0.1:5004"), QStringLiteral("/tmp"), false).has_value());
        QVERIFY(dobar::core::resolve_user_media_input(QStringLiteral("udp://@239.1.2.3:1234"), QStringLiteral("/tmp"), false).has_value());
        QVERIFY(!dobar::core::resolve_user_media_input(QStringLiteral("smb://nas/share/movie.mkv"), QStringLiteral("/tmp"), false).has_value());
        QVERIFY(!dobar::core::resolve_user_media_input(QStringLiteral("\\\\nas\\share\\movie.mkv"), QStringLiteral("/tmp"), false).has_value());

        // Verify remote .pls and .xspf internet radio parsing
        const QString pls_text = QStringLiteral(
            "[playlist]\n"
            "File1=https://radio.example.com/stream.opus\n"
            "Title1=Lo-Fi Radio\n"
            "Length1=-1\n"
            "NumberOfEntries=1\n");
        const auto pls_items = PlaylistIo::ParsePlsContent(pls_text);
        QCOMPARE(pls_items.size(), static_cast<std::size_t>(1));
        QCOMPARE(pls_items[0].title, QStringLiteral("Lo-Fi Radio"));
        QCOMPARE(pls_items[0].kind, dobar::core::MediaKind::AUDIO);

        const QString xspf_text = QStringLiteral(
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
            "<playlist version=\"1\" xmlns=\"http://xspf.org/ns/0/\"><trackList>"
            "<track><location>https://radio.example.com/jazz.aac</location>"
            "<title>Smooth Jazz FM</title><creator>JazzNet</creator>"
            "<image>https://radio.example.com/jazz.png</image></track>"
            "</trackList></playlist>");
        const auto xspf_items = PlaylistIo::ParseXspfContent(xspf_text);
        QCOMPARE(xspf_items.size(), static_cast<std::size_t>(1));
        QCOMPARE(xspf_items[0].title, QStringLiteral("Smooth Jazz FM"));
        QCOMPARE(xspf_items[0].artist, QStringLiteral("JazzNet"));
        QCOMPARE(xspf_items[0].cover_art_url, QStringLiteral("https://radio.example.com/jazz.png"));
        QCOMPARE(xspf_items[0].kind, dobar::core::MediaKind::AUDIO);
    }

    void test_elisa_sidebar_history_genres_and_radio() {
        using namespace dobar::library;

        LibraryDatabase db;
        QVERIFY(db.Open(QStringLiteral(":memory:")).has_value());

        TrackRecord a;
        a.path = QStringLiteral("/music/a.flac");
        a.title = QStringLiteral("Luo Groove");
        a.artist = QStringLiteral("Artist 1");
        a.album = QStringLiteral("Album 1");
        a.genre = QStringLiteral("genre");
        QVERIFY(db.UpsertTrack(a));

        TrackRecord b;
        b.path = QStringLiteral("/music/b.flac");
        b.title = QStringLiteral("Reggae Roots");
        b.artist = QStringLiteral("Artist 2");
        b.album = QStringLiteral("Album 2");
        b.genre = QStringLiteral("Genre");
        QVERIFY(db.UpsertTrack(b));

        TrackRecord c;
        c.path = QStringLiteral("/music/c.flac");
        c.title = QStringLiteral("Untagged Song");
        c.artist = QStringLiteral("Artist 3");
        c.album = QStringLiteral("Album 3");
        c.genre = QStringLiteral("");
        QVERIFY(db.UpsertTrack(c));

        // Case-insensitive genre merge ("genre" + "Genre" -> 1 row of count 2; "" -> "Unknown" at end)
        const auto genres = db.QueryGenres();
        QCOMPARE(genres.size(), static_cast<std::size_t>(2));
        QCOMPARE(genres[0].name, QStringLiteral("Genre"));
        QCOMPARE(genres[0].track_count, 2);
        QCOMPARE(genres[1].name, QStringLiteral("Unknown"));
        QCOMPARE(genres[1].track_count, 1);

        QCOMPARE(db.QueryTracks({}, {}, {}, QStringLiteral("genre")).size(), static_cast<std::size_t>(2));
        QCOMPARE(db.QueryTracks({}, {}, {}, QStringLiteral("Unknown")).size(), static_cast<std::size_t>(1));

        // Play history tracking (Recently Played + Frequently Played)
        QVERIFY(db.RecordPlay(a.path));
        QVERIFY(db.RecordPlay(b.path));
        QVERIFY(db.RecordPlay(b.path));
        const auto frequent = db.QueryFrequentlyPlayed();
        QCOMPARE(frequent.size(), static_cast<std::size_t>(2));
        QCOMPARE(frequent[0].path, b.path);
        QCOMPARE(frequent[0].play_count, 2);
        const auto recent = db.QueryRecentlyPlayed();
        QCOMPARE(recent.size(), static_cast<std::size_t>(2));

        // Saved Radio Stations CRUD
        RadioStationRecord st {
            .id = 0,
            .name = QStringLiteral("Smooth Jazz FM"),
            .url = QStringLiteral("https://radio.example.com/jazz.mp3"),
            .genre = QStringLiteral("Jazz"),
            .country = QStringLiteral("Kenya"),
            .logo_url = {},
        };
        QVERIFY(db.UpsertRadioStation(st));
        auto stations = db.QueryRadioStations();
        QCOMPARE(stations.size(), static_cast<std::size_t>(1));
        QCOMPARE(stations[0].name, QStringLiteral("Smooth Jazz FM"));

        stations[0].name = QStringLiteral("Smooth Jazz HD");
        QVERIFY(db.UpdateRadioStation(stations[0]));
        QCOMPARE(db.QueryRadioStations()[0].name, QStringLiteral("Smooth Jazz HD"));

        QVERIFY(db.DeleteRadioStation(stations[0].id));
        QVERIFY(db.QueryRadioStations().empty());
    }
};

QTEST_GUILESS_MAIN(DobarTest)
#include "test_dobar.moc"
