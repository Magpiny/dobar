// /////////////////////////////////////////////////////////////////////////////
// Name:        src/media/lyrics_engine.hpp
// Purpose:     Synchronized .lrc sidecar and progressive embedded lyrics engine
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-15
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

#pragma once

// SPDX-License-Identifier: GPL-3.0-or-later

#include <QAbstractListModel>
#include <QUrl>

#include <cstdint>
#include <vector>

namespace dobar::media {

struct LyricLine {
    std::int64_t timestamp_ms {-1};
    QString text;
    bool is_header {false};
};

class LyricsEngine : public QAbstractListModel {
    Q_OBJECT

    Q_PROPERTY(bool hasLyrics READ HasLyrics NOTIFY lyricsChanged)
    Q_PROPERTY(bool isSynchronized READ IsSynchronized NOTIFY lyricsChanged)
    Q_PROPERTY(int activeLineIndex READ ActiveLineIndex NOTIFY activeLineIndexChanged)
    Q_PROPERTY(int syncOffsetMs READ SyncOffsetMs NOTIFY syncOffsetChanged)

public:
    enum Roles {
        TimestampMsRole = Qt::UserRole + 1,
        TextRole,
        IsActiveRole,
        IsHeaderRole,
        ProgressRatioRole
    };

    explicit LyricsEngine(QObject *parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] bool HasLyrics() const { return !m_lines.empty(); }
    [[nodiscard]] bool IsSynchronized() const { return m_synchronized; }
    [[nodiscard]] int ActiveLineIndex() const { return m_active_line_index; }
    [[nodiscard]] int SyncOffsetMs() const { return m_sync_offset_ms; }

    Q_INVOKABLE void adjustSyncOffsetMs(int delta_ms);
    Q_INVOKABLE void resetSyncOffset();
    Q_INVOKABLE void anchorUnsyncedLine(int line_index, qint64 current_position_ms, qint64 duration_ms);

    void LoadForMedia(const QUrl &media_url);
    void Clear();
    void UpdatePlaybackPosition(std::int64_t position_ms, std::int64_t duration_ms = 0);

    [[nodiscard]] static std::vector<LyricLine> ParseLrcText(const QString &raw_text,
                                                             bool &out_synchronized);

Q_SIGNALS:
    void lyricsChanged();
    void activeLineIndexChanged();
    void syncOffsetChanged();

private:
    void BuildProgressiveWeights();
    void SetActiveLineIndex(int new_idx);

    std::vector<LyricLine> m_lines;
    std::vector<double> m_line_start_ratios; // Normalized [0..1] start ratio for unsynced progressive mode
    int m_active_line_index {-1};
    int m_sync_offset_ms {0};
    bool m_synchronized {false};
};

} // namespace dobar::media
