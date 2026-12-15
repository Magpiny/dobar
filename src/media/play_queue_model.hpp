// /////////////////////////////////////////////////////////////////////////////
// Name:        src/media/play_queue_model.hpp
// Purpose:     Gapless-ready play queue model with shuffle, repeat, folder auto-queue
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-15
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

#pragma once

// SPDX-License-Identifier: GPL-3.0-or-later

#include "core/media_classifier.hpp"

#include <QAbstractListModel>
#include <QUrl>

#include <cstdint>
#include <optional>
#include <vector>

namespace dobar::media {

enum class RepeatMode {
    OFF,
    ONE,
    ALL
};

struct QueueItem {
    QUrl url;
    QString title;
    QString artist;
    QString album;
    QString group_title;
    QString cover_art_url;
    std::int64_t duration_ms {0};
    core::MediaKind kind {core::MediaKind::UNKNOWN};
};

class PlayQueueModel : public QAbstractListModel {
    Q_OBJECT

    Q_PROPERTY(int count READ Count NOTIFY countChanged)
    Q_PROPERTY(int currentIndex READ CurrentIndex NOTIFY currentIndexChanged)
    Q_PROPERTY(bool shuffle READ Shuffle WRITE SetShuffle NOTIFY shuffleChanged)
    Q_PROPERTY(int repeatMode READ RepeatModeInt WRITE SetRepeatModeInt NOTIFY repeatModeChanged)
    Q_PROPERTY(bool canGoNext READ CanGoNext NOTIFY navigationChanged)
    Q_PROPERTY(bool canGoPrevious READ CanGoPrevious NOTIFY navigationChanged)

public:
    enum Roles {
        UrlRole = Qt::UserRole + 1,
        TitleRole,
        ArtistRole,
        AlbumRole,
        GroupTitleRole,
        CoverArtRole,
        DurationMsRole,
        DurationTextRole,
        IsVideoRole,
        IsCurrentRole
    };

    explicit PlayQueueModel(QObject *parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] int Count() const { return static_cast<int>(m_items.size()); }
    [[nodiscard]] int CurrentIndex() const { return m_current_index; }
    [[nodiscard]] bool Shuffle() const { return m_shuffle; }
    [[nodiscard]] RepeatMode GetRepeatMode() const { return m_repeat_mode; }
    [[nodiscard]] int RepeatModeInt() const { return static_cast<int>(m_repeat_mode); }

    void SetShuffle(bool enabled);
    void SetRepeatMode(RepeatMode mode);
    void SetRepeatModeInt(int mode);
    Q_INVOKABLE void cycleRepeatMode();

    void SetItems(std::vector<QueueItem> items, int start_index = 0);
    void AppendItems(std::vector<QueueItem> items);
    void AppendItem(QueueItem item);
    Q_INVOKABLE void removeAt(int index);
    Q_INVOKABLE void moveItem(int from, int to);
    Q_INVOKABLE void clear();

    [[nodiscard]] std::optional<QueueItem> CurrentItem() const;
    [[nodiscard]] std::optional<QueueItem> PeekNextItem() const;
    [[nodiscard]] bool CanGoNext() const;
    [[nodiscard]] bool CanGoPrevious() const;

    bool SelectIndex(int index);
    bool AdvanceNext(bool automatic_end = false);
    bool GoPrevious();

    void UpdateCurrentMetadata(const QString &title,
                               const QString &artist,
                               const QString &album,
                               const QString &cover_url,
                               std::int64_t duration_ms,
                               core::MediaKind kind);

    [[nodiscard]] const std::vector<QueueItem> &Items() const { return m_items; }

Q_SIGNALS:
    void countChanged();
    void currentIndexChanged();
    void shuffleChanged();
    void repeatModeChanged();
    void navigationChanged();
    void currentItemActivated(const dobar::media::QueueItem &item);

private:
    void RebuildShuffleOrder();
    [[nodiscard]] int NextIndex(bool automatic_end) const;
    [[nodiscard]] int PreviousIndex() const;

    std::vector<QueueItem> m_items;
    std::vector<int> m_shuffle_order;
    int m_current_index {-1};
    bool m_shuffle {false};
    RepeatMode m_repeat_mode {RepeatMode::OFF};
};

} // namespace dobar::media
