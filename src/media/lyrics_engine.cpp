// /////////////////////////////////////////////////////////////////////////////
// Name:        src/media/lyrics_engine.cpp
// Purpose:     Synchronized .lrc sidecar and progressive embedded lyrics engine
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-15
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

// SPDX-License-Identifier: GPL-3.0-or-later

#include "media/lyrics_engine.hpp"

#include "core/media_classifier.hpp"

#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QTextStream>

#include <taglib/fileref.h>
#include <taglib/tpropertymap.h>

#include <algorithm>

namespace dobar::media {

namespace {

[[nodiscard]] bool is_lrc_metadata_tag(const QString &line) {
    static constexpr const char *PREFIXES[] = {
        "[ti:", "[ar:", "[al:", "[au:", "[by:", "[offset:", "[re:", "[ve:", "[length:"
    };
    for (const char *p : PREFIXES) {
        if (line.startsWith(QLatin1StringView(p), Qt::CaseInsensitive)) {
            return true;
        }
    }
    return false;
}

[[nodiscard]] bool is_section_header(const QString &line) {
    return line.size() >= 3 && line.startsWith(u'[') && line.endsWith(u']') && !line.contains(u':');
}

} // namespace

LyricsEngine::LyricsEngine(QObject *parent)
    : QAbstractListModel(parent) {}

int LyricsEngine::rowCount(const QModelIndex &parent) const {
    if (parent.isValid()) {
        return 0;
    }
    return static_cast<int>(m_lines.size());
}

QVariant LyricsEngine::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= static_cast<int>(m_lines.size())) {
        return {};
    }
    const auto row = static_cast<std::size_t>(index.row());
    const LyricLine &line = m_lines[row];
    switch (role) {
    case TimestampMsRole:
        return static_cast<qint64>(line.timestamp_ms);
    case TextRole:
        return line.text;
    case IsActiveRole:
        return index.row() == m_active_line_index;
    case IsHeaderRole:
        return line.is_header;
    case ProgressRatioRole:
        return row < m_line_start_ratios.size() ? m_line_start_ratios[row] : -1.0;
    default:
        return {};
    }
}

QHash<int, QByteArray> LyricsEngine::roleNames() const {
    return {
        {TimestampMsRole, "timestampMs"},
        {TextRole, "text"},
        {IsActiveRole, "isActive"},
        {IsHeaderRole, "isHeader"},
        {ProgressRatioRole, "progressRatio"},
    };
}

std::vector<LyricLine> LyricsEngine::ParseLrcText(const QString &raw_text, bool &out_synchronized) {
    static const QRegularExpression timestamp_re(QStringLiteral(R"(\[(\d{1,3}):(\d{2})(?:[.:](\d{1,3}))?\])"));

    std::vector<LyricLine> synced;
    std::vector<LyricLine> plain;
    std::int64_t offset_ms = 0;

    const QStringList rows = raw_text.split(u'\n');
    for (const QString &raw_line : rows) {
        const QString line = raw_line.trimmed();
        if (line.isEmpty()) {
            continue;
        }
        if (line.startsWith(QLatin1StringView("[offset:"), Qt::CaseInsensitive) && line.endsWith(u']')) {
            offset_ms = line.mid(8, line.size() - 9).trimmed().toLongLong();
            continue;
        }
        if (is_lrc_metadata_tag(line)) {
            continue;
        }

        auto it = timestamp_re.globalMatch(line);
        std::vector<std::int64_t> timestamps;
        qsizetype last_end = 0;
        while (it.hasNext()) {
            const QRegularExpressionMatch m = it.next();
            const std::int64_t mins = m.captured(1).toLongLong();
            const std::int64_t secs = m.captured(2).toLongLong();
            std::int64_t frac_ms = 0;
            const QString frac = m.captured(3);
            if (frac.size() == 1) {
                frac_ms = frac.toLongLong() * 100;
            } else if (frac.size() == 2) {
                frac_ms = frac.toLongLong() * 10;
            } else if (frac.size() >= 3) {
                frac_ms = frac.left(3).toLongLong();
            }
            timestamps.push_back(std::max<std::int64_t>(0, (mins * 60 + secs) * 1000 + frac_ms + offset_ms));
            last_end = m.capturedEnd();
        }

        if (!timestamps.empty()) {
            const QString lyric_text = line.mid(last_end).trimmed();
            const bool header = is_section_header(lyric_text);
            for (std::int64_t ts : timestamps) {
                synced.push_back(LyricLine {.timestamp_ms = ts, .text = lyric_text, .is_header = header});
            }
        } else {
            plain.push_back(LyricLine {.timestamp_ms = -1, .text = line, .is_header = is_section_header(line)});
        }
    }

    if (!synced.empty()) {
        std::ranges::stable_sort(synced, [](const LyricLine &a, const LyricLine &b) {
            return a.timestamp_ms < b.timestamp_ms;
        });
        out_synchronized = true;
        return synced;
    }

    out_synchronized = false;
    return plain;
}

void LyricsEngine::LoadForMedia(const QUrl &media_url) {
    Clear();
    if (!media_url.isLocalFile()) {
        return;
    }

    const QString local_path = media_url.toLocalFile();
    const QFileInfo fi(local_path);
    QString raw_lyrics;

    // 1. Check sidecar .lrc file first
    const QString sidecar = fi.absolutePath() + u'/' + fi.completeBaseName() + QStringLiteral(".lrc");
    QFile lrc_file(sidecar);
    if (lrc_file.exists() && lrc_file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QTextStream in(&lrc_file);
        raw_lyrics = in.readAll();
    }

    // 2. Fallback to embedded lyrics tags via TagLib (audio files only — never probe video containers!)
    if (raw_lyrics.isEmpty() && core::MediaClassifier::IsAudioExtension(fi.suffix())) {
#ifdef Q_OS_WIN
        TagLib::FileRef ref(reinterpret_cast<const wchar_t *>(local_path.utf16()), false);
#else
        TagLib::FileRef ref(local_path.toUtf8().constData(), false);
#endif
        if (!ref.isNull() && ref.file()) {
            const TagLib::PropertyMap props = ref.file()->properties();
            for (const char *key : {"LYRICS", "UNSYNCEDLYRICS", "SYLT"}) {
                if (props.contains(key) && !props[key].isEmpty()) {
                    raw_lyrics = QString::fromStdString(props[key].front().to8Bit(true));
                    break;
                }
            }
        }
    }

    if (raw_lyrics.isEmpty()) {
        return;
    }

    bool synced = false;
    auto parsed = ParseLrcText(raw_lyrics, synced);
    if (parsed.empty()) {
        return;
    }

    beginResetModel();
    m_lines = std::move(parsed);
    m_synchronized = synced;
    m_active_line_index = -1;
    m_sync_offset_ms = 0;
    BuildProgressiveWeights();
    endResetModel();

    Q_EMIT lyricsChanged();
    Q_EMIT activeLineIndexChanged();
    Q_EMIT syncOffsetChanged();
}

void LyricsEngine::Clear() {
    if (m_lines.empty()) {
        return;
    }
    beginResetModel();
    m_lines.clear();
    m_line_start_ratios.clear();
    m_synchronized = false;
    m_active_line_index = -1;
    m_sync_offset_ms = 0;
    endResetModel();

    Q_EMIT lyricsChanged();
    Q_EMIT activeLineIndexChanged();
    Q_EMIT syncOffsetChanged();
}

void LyricsEngine::adjustSyncOffsetMs(int delta_ms) {
    m_sync_offset_ms = std::clamp(m_sync_offset_ms + delta_ms, -30000, 30000);
    Q_EMIT syncOffsetChanged();
}

void LyricsEngine::resetSyncOffset() {
    if (m_sync_offset_ms != 0) {
        m_sync_offset_ms = 0;
        Q_EMIT syncOffsetChanged();
    }
}

void LyricsEngine::anchorUnsyncedLine(int line_index, qint64 current_position_ms, qint64 duration_ms) {
    if (m_synchronized || duration_ms <= 0 || line_index < 0
        || line_index >= static_cast<int>(m_line_start_ratios.size())) {
        return;
    }
    const double expected_ms = m_line_start_ratios[static_cast<std::size_t>(line_index)] * static_cast<double>(duration_ms);
    m_sync_offset_ms = std::clamp(static_cast<int>(expected_ms - static_cast<double>(current_position_ms)), -60000, 60000);
    SetActiveLineIndex(line_index);
    Q_EMIT syncOffsetChanged();
}

void LyricsEngine::BuildProgressiveWeights() {
    m_line_start_ratios.assign(m_lines.size(), 0.0);
    if (m_lines.empty()) {
        return;
    }

    // Weight each vocal line by a base cadence + character length, with realistic
    // instrumental intro (~10%) and section break pauses so unsynced lyrics don't race ahead.
    double total_weight = 0.0;
    std::vector<double> weights(m_lines.size(), 0.0);
    for (std::size_t i = 0; i < m_lines.size(); ++i) {
        if (m_lines[i].is_header) {
            weights[i] = 16.0; // Musical interlude / breath before [Verse] / [Chorus]
        } else {
            weights[i] = 14.0 + static_cast<double>(std::min<qsizetype>(m_lines[i].text.size(), 80));
        }
        total_weight += weights[i];
    }

    if (total_weight <= 0.0) {
        return;
    }

    constexpr double INTRO_RATIO = 0.09;
    constexpr double VOCAL_SPAN = 0.85;
    double accum = 0.0;
    for (std::size_t i = 0; i < m_lines.size(); ++i) {
        m_line_start_ratios[i] = INTRO_RATIO + (accum / total_weight) * VOCAL_SPAN;
        accum += weights[i];
    }
}

void LyricsEngine::SetActiveLineIndex(int new_idx) {
    if (new_idx == m_active_line_index) {
        return;
    }

    const int old_idx = m_active_line_index;
    m_active_line_index = new_idx;

    if (old_idx >= 0 && old_idx < static_cast<int>(m_lines.size())) {
        const QModelIndex idx = createIndex(old_idx, 0);
        Q_EMIT dataChanged(idx, idx, {IsActiveRole});
    }
    if (new_idx >= 0 && new_idx < static_cast<int>(m_lines.size())) {
        const QModelIndex idx = createIndex(new_idx, 0);
        Q_EMIT dataChanged(idx, idx, {IsActiveRole});
    }
    Q_EMIT activeLineIndexChanged();
}

void LyricsEngine::UpdatePlaybackPosition(std::int64_t position_ms, std::int64_t duration_ms) {
    if (m_lines.empty()) {
        return;
    }

    const std::int64_t effective_pos_ms = std::max<std::int64_t>(0, position_ms + m_sync_offset_ms);

    if (m_synchronized) {
        // O(log N) binary search for latest line with timestamp_ms <= effective_pos_ms
        auto it = std::ranges::upper_bound(m_lines, effective_pos_ms, {}, &LyricLine::timestamp_ms);
        int new_idx = (it == m_lines.begin()) ? -1 : static_cast<int>(std::distance(m_lines.begin(), std::prev(it)));
        if (new_idx >= 0 && m_lines[static_cast<std::size_t>(new_idx)].is_header
            && new_idx + 1 < static_cast<int>(m_lines.size())) {
            ++new_idx;
        }
        SetActiveLineIndex(new_idx);
        return;
    }

    // Progressive estimation for unsynchronized embedded lyrics
    if (duration_ms <= 0 || m_line_start_ratios.size() != m_lines.size()) {
        return;
    }

    const double ratio = std::clamp(static_cast<double>(effective_pos_ms) / static_cast<double>(duration_ms), 0.0, 1.0);
    auto it = std::ranges::upper_bound(m_line_start_ratios, ratio);
    int new_idx = (it == m_line_start_ratios.begin()) ? 0 : static_cast<int>(std::distance(m_line_start_ratios.begin(), std::prev(it)));

    // Prefer focusing the vocal lyric line rather than a [Verse]/[Chorus] header
    if (new_idx >= 0 && m_lines[static_cast<std::size_t>(new_idx)].is_header) {
        if (new_idx + 1 < static_cast<int>(m_lines.size())) {
            ++new_idx;
        }
    }
    SetActiveLineIndex(new_idx);
}

} // namespace dobar::media
