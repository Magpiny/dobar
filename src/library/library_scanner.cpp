// /////////////////////////////////////////////////////////////////////////////
// Name:        src/library/library_scanner.cpp
// Purpose:     Background std::jthread TagLib 2.x scanner & 256px cover cache
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-15
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

// SPDX-License-Identifier: GPL-3.0-or-later

#include "library/library_scanner.hpp"

#include "core/media_classifier.hpp"

#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QMetaObject>
#include <QSet>

#include <taglib/audioproperties.h>
#include <taglib/fileref.h>
#include <taglib/tag.h>
#include <taglib/taglib.h>
#include <taglib/tpropertymap.h>
#if TAGLIB_MAJOR_VERSION >= 2
#include <taglib/tvariant.h>
#endif

namespace dobar::library {

namespace {

constexpr int COVER_THUMBNAIL_PX = 512;

[[nodiscard]] double parse_db_tag(const QString &val) {
    QString s = val.trimmed();
    s.remove(QLatin1StringView("dB"), Qt::CaseInsensitive);
    return s.trimmed().toDouble();
}

[[nodiscard]] QString save_scaled_cover(const QByteArray &raw_image, const QString &cache_dir) {
    if (raw_image.isEmpty() || cache_dir.isEmpty()) {
        return {};
    }
    const QByteArray hash = QCryptographicHash::hash(raw_image, QCryptographicHash::Sha256).toHex().left(16);
    const QString out_path = cache_dir + u'/' + QString::fromLatin1(hash) + QStringLiteral(".jpg");
    if (QFile::exists(out_path)) {
        return out_path;
    }
    QImage img;
    if (!img.loadFromData(raw_image)) {
        return {};
    }
    const QImage scaled = (img.width() > COVER_THUMBNAIL_PX || img.height() > COVER_THUMBNAIL_PX)
        ? img.scaled(COVER_THUMBNAIL_PX, COVER_THUMBNAIL_PX, Qt::KeepAspectRatio, Qt::SmoothTransformation)
        : img;
    QDir().mkpath(cache_dir);
    if (scaled.save(out_path, "JPEG", 88)) {
        return out_path;
    }
    return {};
}

[[nodiscard]] QString find_folder_cover(const QString &dir_path, const QString &cache_dir) {
    static constexpr const char *CANDIDATES[] = {
        "cover.jpg", "cover.jpeg", "cover.png", "folder.jpg", "folder.png", "front.jpg", "front.png"
    };
    const QDir dir(dir_path);
    for (const char *name : CANDIDATES) {
        const QString candidate = dir.filePath(QString::fromLatin1(name));
        QFile f(candidate);
        if (f.exists() && f.open(QIODevice::ReadOnly)) {
            return save_scaled_cover(f.readAll(), cache_dir);
        }
    }
    return {};
}

} // namespace

LibraryScanner::LibraryScanner(LibraryDatabase *database,
                               QString cover_cache_dir,
                               QObject *parent)
    : QObject(parent)
    , m_database(database)
    , m_cover_cache_dir(std::move(cover_cache_dir)) {}

LibraryScanner::~LibraryScanner() {
    Cancel();
}

void LibraryScanner::StartScan(const QStringList &folders) {
    Cancel();
    m_scanning.store(true, std::memory_order_release);
    m_scanned_count.store(0, std::memory_order_release);
    Q_EMIT scanningChanged();

    m_worker = core::jthread([this, folders](core::stop_token st) {
        RunScan(std::move(st), folders);
    });
}

void LibraryScanner::Cancel() {
    if (m_worker.joinable()) {
        m_worker.request_stop();
        m_worker.join();
    }
    if (m_scanning.exchange(false, std::memory_order_acq_rel)) {
        Q_EMIT scanningChanged();
    }
}

TrackRecord LibraryScanner::ReadTrackMetadata(const QString &file_path, const QString &cover_cache_dir) {
    const QFileInfo fi(file_path);
    TrackRecord rec;
    rec.path = fi.absoluteFilePath();
    rec.mtime = fi.lastModified().toSecsSinceEpoch();
    rec.title = fi.completeBaseName();
    rec.codec = fi.suffix().toUpper();

#ifdef Q_OS_WIN
    TagLib::FileRef ref(reinterpret_cast<const wchar_t *>(rec.path.utf16()), true, TagLib::AudioProperties::Fast);
#else
    TagLib::FileRef ref(rec.path.toUtf8().constData(), true, TagLib::AudioProperties::Fast);
#endif
    if (!ref.isNull() && ref.file()) {
        if (const TagLib::Tag *tag = ref.tag()) {
            const QString t = QString::fromStdString(tag->title().to8Bit(true)).trimmed();
            if (!t.isEmpty()) {
                rec.title = t;
            }
            rec.artist = QString::fromStdString(tag->artist().to8Bit(true)).trimmed();
            rec.album = QString::fromStdString(tag->album().to8Bit(true)).trimmed();
            rec.genre = QString::fromStdString(tag->genre().to8Bit(true)).trimmed();
            rec.track_number = static_cast<int>(tag->track());
            rec.year = static_cast<int>(tag->year());
        }

        if (const TagLib::AudioProperties *ap = ref.audioProperties()) {
            rec.duration_ms = static_cast<std::int64_t>(ap->lengthInMilliseconds());
            rec.bitrate_kbps = ap->bitrate();
            rec.sample_rate_hz = ap->sampleRate();
        }

        const TagLib::PropertyMap props = ref.file()->properties();
        if (props.contains("ALBUMARTIST") && !props["ALBUMARTIST"].isEmpty()) {
            rec.album_artist = QString::fromStdString(props["ALBUMARTIST"].front().to8Bit(true)).trimmed();
        }
        if (props.contains("REPLAYGAIN_TRACK_GAIN") && !props["REPLAYGAIN_TRACK_GAIN"].isEmpty()) {
            rec.replay_gain_db = parse_db_tag(
                QString::fromStdString(props["REPLAYGAIN_TRACK_GAIN"].front().to8Bit(true)));
        }
        if (props.contains("REPLAYGAIN_TRACK_PEAK") && !props["REPLAYGAIN_TRACK_PEAK"].isEmpty()) {
            const double pk = QString::fromStdString(props["REPLAYGAIN_TRACK_PEAK"].front().to8Bit(true)).toDouble();
            if (pk > 0.0) {
                rec.replay_gain_peak = pk;
            }
        }

#if TAGLIB_MAJOR_VERSION >= 2
        // TagLib 2.x unified embedded cover art extraction
        const auto pictures = ref.file()->complexProperties("PICTURE");
        if (!pictures.isEmpty()) {
            const auto &pic = pictures.front();
            auto data_it = pic.find("data");
            if (data_it != pic.end()) {
                const TagLib::ByteVector bv = data_it->second.toByteVector();
                if (!bv.isEmpty()) {
                    const QByteArray raw(bv.data(), static_cast<qsizetype>(bv.size()));
                    rec.cover_art_path = save_scaled_cover(raw, cover_cache_dir);
                }
            }
        }
#endif
    }

    if (rec.cover_art_path.isEmpty() && !cover_cache_dir.isEmpty()) {
        rec.cover_art_path = find_folder_cover(fi.absolutePath(), cover_cache_dir);
    }

    return rec;
}

void LibraryScanner::RunScan(core::stop_token stop_token, QStringList folders) {
    if (!m_database || !m_database->IsOpen()) {
        m_scanning.store(false, std::memory_order_release);
        QMetaObject::invokeMethod(this, "scanningChanged", Qt::QueuedConnection);
        return;
    }

    const QHash<QString, std::int64_t> existing = m_database->LoadPathMtimes();
    QSet<QString> seen_paths;
    int processed = 0;
    int batch_count = 0;
    constexpr int TX_BATCH_SIZE = 250;

    bool tx_open = m_database->BeginTransaction();

    for (const QString &root : folders) {
        if (stop_token.stop_requested()) {
            break;
        }
        if (!QDir(root).exists()) {
            continue;
        }
        QDirIterator it(root, QDir::Files | QDir::Readable, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            if (stop_token.stop_requested()) {
                break;
            }
            const QString file_path = it.next();
            const QFileInfo fi(file_path);
            if (!core::MediaClassifier::IsAudioExtension(fi.suffix())) {
                continue;
            }

            const QString abs_path = fi.absoluteFilePath();
            seen_paths.insert(abs_path);
            const std::int64_t mtime = fi.lastModified().toSecsSinceEpoch();

            const auto existing_it = existing.constFind(abs_path);
            if (existing_it != existing.cend() && existing_it.value() == mtime) {
                continue;
            }

            TrackRecord rec = ReadTrackMetadata(abs_path, m_cover_cache_dir);
            m_database->UpsertTrack(rec);
            ++processed;
            ++batch_count;

            if (batch_count >= TX_BATCH_SIZE) {
                if (tx_open) {
                    m_database->CommitTransaction();
                    tx_open = m_database->BeginTransaction();
                }
                batch_count = 0;
            }

            if ((processed % 50) == 0) {
                m_scanned_count.store(processed, std::memory_order_release);
                QMetaObject::invokeMethod(this, "progressChanged", Qt::QueuedConnection);
            }
        }
    }

    // Prune deleted tracks if scan completed normally
    if (!stop_token.stop_requested()) {
        for (auto it = existing.cbegin(); it != existing.cend(); ++it) {
            if (!seen_paths.contains(it.key())) {
                m_database->RemoveTrackByPath(it.key());
            }
        }
    }

    if (tx_open) {
        m_database->CommitTransaction();
    }

    const int total = m_database->TrackCount();
    m_scanned_count.store(total, std::memory_order_release);
    m_scanning.store(false, std::memory_order_release);

    QMetaObject::invokeMethod(this, [this, total] {
        Q_EMIT progressChanged();
        Q_EMIT scanningChanged();
        Q_EMIT scanCompleted(total);
    }, Qt::QueuedConnection);
}

} // namespace dobar::library
