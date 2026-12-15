// /////////////////////////////////////////////////////////////////////////////
// Name:        src/media/playlist_io.cpp
// Purpose:     Secure M3U, M3U8, and PLS playlist parser and exporter
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-15
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

// SPDX-License-Identifier: GPL-3.0-or-later

#include "media/playlist_io.hpp"

#include "core/media_classifier.hpp"
#include "core/media_url_validator.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QRegularExpression>
#include <QTextStream>
#include <QXmlStreamReader>

namespace dobar::media {

namespace {

[[nodiscard]] QString extract_m3u_attr(const QString &header, QStringView attr_name) {
    // Matches key="value" inside #EXTINF header (e.g. tvg-logo="https://...", group-title="News")
    const QString needle = attr_name.toString() + QStringLiteral("=\"");
    const qsizetype start = header.indexOf(needle, 0, Qt::CaseInsensitive);
    if (start < 0) {
        return {};
    }
    const qsizetype val_start = start + needle.size();
    const qsizetype val_end = header.indexOf(u'"', val_start);
    if (val_end <= val_start) {
        return {};
    }
    return header.mid(val_start, val_end - val_start).trimmed();
}

} // namespace

ParsedM3uResult PlaylistIo::ParseM3uContent(const QString &content, const QString &base_dir) {
    ParsedM3uResult result;

    // Detect HLS adaptive-bitrate master playlist (#EXT-X-STREAM-INF / #EXT-X-MEDIA-SEQUENCE)
    if (content.contains(QLatin1StringView("#EXT-X-STREAM-INF"), Qt::CaseInsensitive)
        || content.contains(QLatin1StringView("#EXT-X-TARGETDURATION"), Qt::CaseInsensitive)) {
        result.is_hls_master = true;
        return result;
    }

    QString pending_title;
    QString pending_logo;
    QString pending_group;
    std::int64_t pending_duration_ms = 0;

    const QStringList lines = content.split(u'\n');
    for (const QString &raw_line : lines) {
        const QString line = raw_line.trimmed();
        if (line.isEmpty()) {
            continue;
        }
        if (line.startsWith(QLatin1StringView("#EXTINF:"), Qt::CaseInsensitive)) {
            const QString payload = line.mid(8);
            // Find the comma separating attributes from the display channel title (ignoring commas inside quotes)
            bool in_quotes = false;
            qsizetype comma = -1;
            for (qsizetype i = 0; i < payload.size(); ++i) {
                const QChar ch = payload.at(i);
                if (ch == u'"') {
                    in_quotes = !in_quotes;
                } else if (ch == u',' && !in_quotes) {
                    comma = i;
                    break;
                }
            }
            const QString header = (comma >= 0) ? payload.left(comma) : payload;
            const QString title_after_comma = (comma >= 0) ? payload.mid(comma + 1).trimmed() : QString {};

            // Parse leading duration integer/float before first space or comma
            const qsizetype first_space = header.indexOf(u' ');
            const QString dur_token = (first_space > 0 ? header.left(first_space) : header).trimmed();
            bool ok = false;
            const double seconds = dur_token.toDouble(&ok);
            pending_duration_ms = (ok && seconds > 0.0) ? static_cast<std::int64_t>(seconds * 1000.0) : 0;

            const QString tvg_name = extract_m3u_attr(header, u"tvg-name");
            pending_title = !title_after_comma.isEmpty() ? title_after_comma : tvg_name;
            pending_group = extract_m3u_attr(header, u"group-title");

            const QString raw_logo = extract_m3u_attr(header, u"tvg-logo");
            if (!raw_logo.isEmpty()) {
                const QUrl logo_url(raw_logo);
                if (logo_url.isValid() && (logo_url.scheme() == QLatin1StringView("https")
                                           || logo_url.scheme() == QLatin1StringView("http"))) {
                    pending_logo = logo_url.toString();
                } else {
                    pending_logo.clear();
                }
            } else {
                pending_logo.clear();
            }
            continue;
        }
        if (line.startsWith(u'#')) {
            continue;
        }

        const auto validated = core::resolve_user_media_input(line, base_dir, false);
        if (!validated) {
            pending_title.clear();
            pending_logo.clear();
            pending_group.clear();
            pending_duration_ms = 0;
            continue;
        }

        QueueItem item;
        item.url = *validated;
        item.title = std::move(pending_title);
        item.group_title = std::move(pending_group);
        item.cover_art_url = std::move(pending_logo);
        item.duration_ms = pending_duration_ms;
        item.kind = core::MediaClassifier::ClassifyUrlFast(item.url);
        result.items.push_back(std::move(item));

        pending_title.clear();
        pending_logo.clear();
        pending_group.clear();
        pending_duration_ms = 0;
    }

    return result;
}

std::vector<QueueItem> PlaylistIo::ParsePlsContent(const QString &content, const QString &base_dir) {
    std::vector<QueueItem> items;
    QHash<int, QString> files;
    QHash<int, QString> titles;
    QHash<int, std::int64_t> lengths;
    int max_index = 0;

    const QStringList lines = content.split(u'\n');
    for (const QString &raw_line : lines) {
        const QString line = raw_line.trimmed();
        if (line.isEmpty() || line.startsWith(u'[') || line.startsWith(u'#') || line.startsWith(u';')) {
            continue;
        }
        const qsizetype eq = line.indexOf(u'=');
        if (eq <= 0) {
            continue;
        }
        const QString key = line.left(eq).trimmed();
        const QString val = line.mid(eq + 1).trimmed();

        if (key.startsWith(QLatin1StringView("File"), Qt::CaseInsensitive)) {
            bool ok = false;
            const int idx = key.mid(4).toInt(&ok);
            if (ok && idx > 0) {
                files.insert(idx, val);
                max_index = std::max(max_index, idx);
            }
        } else if (key.startsWith(QLatin1StringView("Title"), Qt::CaseInsensitive)) {
            bool ok = false;
            const int idx = key.mid(5).toInt(&ok);
            if (ok && idx > 0) {
                titles.insert(idx, val);
            }
        } else if (key.startsWith(QLatin1StringView("Length"), Qt::CaseInsensitive)) {
            bool ok = false;
            const int idx = key.mid(6).toInt(&ok);
            const std::int64_t sec = val.toLongLong();
            if (ok && idx > 0 && sec > 0) {
                lengths.insert(idx, sec * 1000);
            }
        }
    }

    for (int i = 1; i <= max_index; ++i) {
        if (!files.contains(i)) {
            continue;
        }
        const auto validated = core::resolve_user_media_input(files.value(i), base_dir, false);
        if (!validated) {
            continue;
        }
        QueueItem item;
        item.url = *validated;
        item.title = titles.value(i);
        item.duration_ms = lengths.value(i, 0);
        item.kind = core::MediaClassifier::ClassifyUrlFast(item.url);
        items.push_back(std::move(item));
    }

    return items;
}

std::vector<QueueItem> PlaylistIo::ParseXspfContent(const QString &content, const QString &base_dir) {
    std::vector<QueueItem> items;
    QXmlStreamReader xml(content);

    bool in_track = false;
    QString location;
    QString title;
    QString creator;
    QString album;
    QString image;
    std::int64_t duration_ms = 0;

    while (!xml.atEnd()) {
        const auto token = xml.readNext();
        if (token == QXmlStreamReader::StartElement) {
            const QString name = xml.name().toString().toLower();
            if (name == QLatin1StringView("track")) {
                in_track = true;
                location.clear();
                title.clear();
                creator.clear();
                album.clear();
                image.clear();
                duration_ms = 0;
            } else if (in_track) {
                if (name == QLatin1StringView("location")) {
                    location = xml.readElementText().trimmed();
                } else if (name == QLatin1StringView("title")) {
                    title = xml.readElementText().trimmed();
                } else if (name == QLatin1StringView("creator")) {
                    creator = xml.readElementText().trimmed();
                } else if (name == QLatin1StringView("album")) {
                    album = xml.readElementText().trimmed();
                } else if (name == QLatin1StringView("image")) {
                    const QString raw_img = xml.readElementText().trimmed();
                    const QUrl img_url(raw_img);
                    if (img_url.isValid() && (img_url.scheme() == QLatin1StringView("https")
                                              || img_url.scheme() == QLatin1StringView("http"))) {
                        image = img_url.toString();
                    }
                } else if (name == QLatin1StringView("duration")) {
                    bool ok = false;
                    const std::int64_t ms = xml.readElementText().trimmed().toLongLong(&ok);
                    if (ok && ms > 0) {
                        duration_ms = ms;
                    }
                }
            }
        } else if (token == QXmlStreamReader::EndElement) {
            if (xml.name().toString().compare(QLatin1StringView("track"), Qt::CaseInsensitive) == 0 && in_track) {
                in_track = false;
                if (!location.isEmpty()) {
                    const auto validated = core::resolve_user_media_input(location, base_dir, false);
                    if (validated) {
                        QueueItem item;
                        item.url = *validated;
                        item.title = std::move(title);
                        item.artist = std::move(creator);
                        item.album = std::move(album);
                        item.cover_art_url = std::move(image);
                        item.duration_ms = duration_ms;
                        item.kind = core::MediaClassifier::ClassifyUrlFast(item.url);
                        items.push_back(std::move(item));
                    }
                }
            }
        }
    }

    return items;
}

std::expected<std::vector<QueueItem>, QString> PlaylistIo::LoadFromFile(const QString &file_path) {
    QFile file(file_path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return std::unexpected(QStringLiteral("Failed to open playlist: %1").arg(file.errorString()));
    }

    const QFileInfo fi(file_path);
    const QString base_dir = fi.absolutePath();
    const QString suffix = fi.suffix().toLower();
    const QString content = QString::fromUtf8(file.readAll());

    if (suffix == QLatin1StringView("pls")) {
        return ParsePlsContent(content, base_dir);
    }
    if (suffix == QLatin1StringView("xspf")) {
        return ParseXspfContent(content, base_dir);
    }

    // M3U / M3U8 parser (supports IPTV tvg-logo & group-title)
    return ParseM3uContent(content, base_dir).items;
}

std::expected<void, QString> PlaylistIo::SaveM3u8(const QString &file_path,
                                                  const std::vector<QueueItem> &items) {
    QFile file(file_path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
        return std::unexpected(QStringLiteral("Failed to write playlist: %1").arg(file.errorString()));
    }

    QTextStream out(&file);
    out << "#EXTM3U\n";
    for (const QueueItem &item : items) {
        const std::int64_t sec = item.duration_ms > 0 ? (item.duration_ms / 1000) : -1;
        const QString label = item.artist.isEmpty()
            ? item.title
            : QStringLiteral("%1 - %2").arg(item.artist, item.title);
        out << "#EXTINF:" << sec << "," << label << "\n";
        out << (item.url.isLocalFile() ? item.url.toLocalFile() : item.url.toString()) << "\n";
    }
    return {};
}

} // namespace dobar::media
