// /////////////////////////////////////////////////////////////////////////////
// Name:        src/media/play_queue_model.cpp
// Purpose:     Gapless-ready play queue model with shuffle, repeat, folder auto-queue
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-15
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

// SPDX-License-Identifier: GPL-3.0-or-later

#include "media/play_queue_model.hpp"

#include "core/format_utils.hpp"

#include <QFileInfo>

#include <algorithm>
#include <numeric>
#include <random>

namespace dobar::media {

PlayQueueModel::PlayQueueModel(QObject *parent)
    : QAbstractListModel(parent) {}

int PlayQueueModel::rowCount(const QModelIndex &parent) const {
    if (parent.isValid()) {
        return 0;
    }
    return static_cast<int>(m_items.size());
}

QVariant PlayQueueModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= static_cast<int>(m_items.size())) {
        return {};
    }

    const QueueItem &item = m_items[static_cast<std::size_t>(index.row())];
    switch (role) {
    case UrlRole:
        return item.url;
    case TitleRole:
        if (!item.title.isEmpty()) {
            return item.title;
        }
        return item.url.isLocalFile()
            ? QFileInfo(item.url.toLocalFile()).completeBaseName()
            : (item.url.fileName().isEmpty() ? item.url.host() : item.url.fileName());
    case ArtistRole:
        return item.artist;
    case AlbumRole:
        return item.album;
    case GroupTitleRole:
        return item.group_title;
    case CoverArtRole:
        return item.cover_art_url;
    case DurationMsRole:
        return static_cast<qint64>(item.duration_ms);
    case DurationTextRole:
        return core::format_duration_ms(item.duration_ms);
    case IsVideoRole:
        return item.kind == core::MediaKind::VIDEO;
    case IsCurrentRole:
        return index.row() == m_current_index;
    default:
        return {};
    }
}

QHash<int, QByteArray> PlayQueueModel::roleNames() const {
    return {
        {UrlRole, "url"},
        {TitleRole, "title"},
        {ArtistRole, "artist"},
        {AlbumRole, "album"},
        {GroupTitleRole, "groupTitle"},
        {CoverArtRole, "coverArt"},
        {DurationMsRole, "durationMs"},
        {DurationTextRole, "durationText"},
        {IsVideoRole, "isVideo"},
        {IsCurrentRole, "isCurrent"},
    };
}

void PlayQueueModel::SetShuffle(bool enabled) {
    if (m_shuffle == enabled) {
        return;
    }
    m_shuffle = enabled;
    if (m_shuffle) {
        RebuildShuffleOrder();
    } else {
        m_shuffle_order.clear();
    }
    Q_EMIT shuffleChanged();
    Q_EMIT navigationChanged();
}

void PlayQueueModel::SetRepeatMode(RepeatMode mode) {
    if (m_repeat_mode == mode) {
        return;
    }
    m_repeat_mode = mode;
    Q_EMIT repeatModeChanged();
    Q_EMIT navigationChanged();
}

void PlayQueueModel::SetRepeatModeInt(int mode) {
    const int clamped = std::clamp(mode, 0, 2);
    SetRepeatMode(static_cast<RepeatMode>(clamped));
}

void PlayQueueModel::cycleRepeatMode() {
    switch (m_repeat_mode) {
    case RepeatMode::OFF:
        SetRepeatMode(RepeatMode::ALL);
        break;
    case RepeatMode::ALL:
        SetRepeatMode(RepeatMode::ONE);
        break;
    case RepeatMode::ONE:
        SetRepeatMode(RepeatMode::OFF);
        break;
    }
}

void PlayQueueModel::SetItems(std::vector<QueueItem> items, int start_index) {
    beginResetModel();
    m_items = std::move(items);
    if (m_items.empty()) {
        m_current_index = -1;
    } else {
        m_current_index = std::clamp(start_index, 0, static_cast<int>(m_items.size()) - 1);
    }
    if (m_shuffle) {
        RebuildShuffleOrder();
    }
    endResetModel();

    Q_EMIT countChanged();
    Q_EMIT currentIndexChanged();
    Q_EMIT navigationChanged();

    if (const auto item = CurrentItem()) {
        Q_EMIT currentItemActivated(*item);
    }
}

void PlayQueueModel::AppendItems(std::vector<QueueItem> items) {
    if (items.empty()) {
        return;
    }
    const int first = static_cast<int>(m_items.size());
    const int last = first + static_cast<int>(items.size()) - 1;
    beginInsertRows(QModelIndex(), first, last);
    m_items.insert(m_items.end(),
                   std::make_move_iterator(items.begin()),
                   std::make_move_iterator(items.end()));
    endInsertRows();

    if (m_shuffle) {
        RebuildShuffleOrder();
    }
    Q_EMIT countChanged();
    Q_EMIT navigationChanged();
}

void PlayQueueModel::AppendItem(QueueItem item) {
    std::vector<QueueItem> single;
    single.push_back(std::move(item));
    AppendItems(std::move(single));
}

void PlayQueueModel::removeAt(int index) {
    if (index < 0 || index >= static_cast<int>(m_items.size())) {
        return;
    }
    beginRemoveRows(QModelIndex(), index, index);
    m_items.erase(m_items.begin() + index);
    if (m_items.empty()) {
        m_current_index = -1;
    } else if (index < m_current_index) {
        --m_current_index;
    } else if (index == m_current_index && m_current_index >= static_cast<int>(m_items.size())) {
        m_current_index = static_cast<int>(m_items.size()) - 1;
    }
    endRemoveRows();

    if (m_shuffle) {
        RebuildShuffleOrder();
    }
    Q_EMIT countChanged();
    Q_EMIT currentIndexChanged();
    Q_EMIT navigationChanged();
}

void PlayQueueModel::moveItem(int from, int to) {
    const int n = static_cast<int>(m_items.size());
    if (from < 0 || from >= n || to < 0 || to >= n || from == to) {
        return;
    }
    const int dest = (to > from) ? to + 1 : to;
    if (!beginMoveRows(QModelIndex(), from, from, QModelIndex(), dest)) {
        return;
    }
    QueueItem moved = std::move(m_items[static_cast<std::size_t>(from)]);
    m_items.erase(m_items.begin() + from);
    m_items.insert(m_items.begin() + to, std::move(moved));

    if (m_current_index == from) {
        m_current_index = to;
    } else if (from < m_current_index && to >= m_current_index) {
        --m_current_index;
    } else if (from > m_current_index && to <= m_current_index) {
        ++m_current_index;
    }
    endMoveRows();

    if (m_shuffle) {
        RebuildShuffleOrder();
    }
    Q_EMIT currentIndexChanged();
    Q_EMIT navigationChanged();
}

void PlayQueueModel::clear() {
    if (m_items.empty()) {
        return;
    }
    beginResetModel();
    m_items.clear();
    m_shuffle_order.clear();
    m_current_index = -1;
    endResetModel();

    Q_EMIT countChanged();
    Q_EMIT currentIndexChanged();
    Q_EMIT navigationChanged();
}

std::optional<QueueItem> PlayQueueModel::CurrentItem() const {
    if (m_current_index < 0 || m_current_index >= static_cast<int>(m_items.size())) {
        return std::nullopt;
    }
    return m_items[static_cast<std::size_t>(m_current_index)];
}

std::optional<QueueItem> PlayQueueModel::PeekNextItem() const {
    const int next = NextIndex(true);
    if (next < 0 || next >= static_cast<int>(m_items.size())) {
        return std::nullopt;
    }
    return m_items[static_cast<std::size_t>(next)];
}

bool PlayQueueModel::CanGoNext() const {
    return NextIndex(false) >= 0;
}

bool PlayQueueModel::CanGoPrevious() const {
    return PreviousIndex() >= 0;
}

bool PlayQueueModel::SelectIndex(int index) {
    if (index < 0 || index >= static_cast<int>(m_items.size())) {
        return false;
    }
    const int prev = m_current_index;
    m_current_index = index;

    if (prev >= 0 && prev < static_cast<int>(m_items.size())) {
        const QModelIndex old_idx = createIndex(prev, 0);
        Q_EMIT dataChanged(old_idx, old_idx, {IsCurrentRole});
    }
    const QModelIndex new_idx = createIndex(m_current_index, 0);
    Q_EMIT dataChanged(new_idx, new_idx, {IsCurrentRole});

    Q_EMIT currentIndexChanged();
    Q_EMIT navigationChanged();
    Q_EMIT currentItemActivated(m_items[static_cast<std::size_t>(m_current_index)]);
    return true;
}

bool PlayQueueModel::AdvanceNext(bool automatic_end) {
    const int next = NextIndex(automatic_end);
    if (next < 0) {
        return false;
    }
    return SelectIndex(next);
}

bool PlayQueueModel::GoPrevious() {
    const int prev = PreviousIndex();
    if (prev < 0) {
        return false;
    }
    return SelectIndex(prev);
}

void PlayQueueModel::UpdateCurrentMetadata(const QString &title,
                                           const QString &artist,
                                           const QString &album,
                                           const QString &cover_url,
                                           std::int64_t duration_ms,
                                           core::MediaKind kind) {
    if (m_current_index < 0 || m_current_index >= static_cast<int>(m_items.size())) {
        return;
    }
    QueueItem &item = m_items[static_cast<std::size_t>(m_current_index)];
    if (!title.isEmpty()) {
        item.title = title;
    }
    if (!artist.isEmpty()) {
        item.artist = artist;
    }
    if (!album.isEmpty()) {
        item.album = album;
    }
    if (!cover_url.isEmpty()) {
        item.cover_art_url = cover_url;
    }
    if (duration_ms > 0) {
        item.duration_ms = duration_ms;
    }
    if (kind != core::MediaKind::UNKNOWN) {
        item.kind = kind;
    }
    const QModelIndex idx = createIndex(m_current_index, 0);
    Q_EMIT dataChanged(idx, idx);
}

void PlayQueueModel::RebuildShuffleOrder() {
    const int n = static_cast<int>(m_items.size());
    m_shuffle_order.resize(static_cast<std::size_t>(n));
    std::iota(m_shuffle_order.begin(), m_shuffle_order.end(), 0);
    if (n <= 1) {
        return;
    }

    std::random_device rd;
    std::mt19937 gen(rd());
    std::ranges::shuffle(m_shuffle_order, gen);

    if (m_current_index >= 0) {
        const auto it = std::ranges::find(m_shuffle_order, m_current_index);
        if (it != m_shuffle_order.end()) {
            std::iter_swap(m_shuffle_order.begin(), it);
        }
    }
}

int PlayQueueModel::NextIndex(bool automatic_end) const {
    const int n = static_cast<int>(m_items.size());
    if (n == 0 || m_current_index < 0) {
        return -1;
    }
    if (automatic_end && m_repeat_mode == RepeatMode::ONE) {
        return m_current_index;
    }

    if (m_shuffle && static_cast<int>(m_shuffle_order.size()) == n) {
        const auto it = std::ranges::find(m_shuffle_order, m_current_index);
        if (it != m_shuffle_order.end()) {
            const auto pos = static_cast<std::size_t>(std::distance(m_shuffle_order.begin(), it));
            if (pos + 1 < m_shuffle_order.size()) {
                return m_shuffle_order[pos + 1];
            }
            if (m_repeat_mode == RepeatMode::ALL) {
                return m_shuffle_order.front();
            }
        }
        return -1;
    }

    if (m_current_index + 1 < n) {
        return m_current_index + 1;
    }
    if (m_repeat_mode == RepeatMode::ALL) {
        return 0;
    }
    return -1;
}

int PlayQueueModel::PreviousIndex() const {
    const int n = static_cast<int>(m_items.size());
    if (n == 0 || m_current_index < 0) {
        return -1;
    }

    if (m_shuffle && static_cast<int>(m_shuffle_order.size()) == n) {
        const auto it = std::ranges::find(m_shuffle_order, m_current_index);
        if (it != m_shuffle_order.end()) {
            const auto pos = static_cast<std::size_t>(std::distance(m_shuffle_order.begin(), it));
            if (pos > 0) {
                return m_shuffle_order[pos - 1];
            }
            if (m_repeat_mode == RepeatMode::ALL) {
                return m_shuffle_order.back();
            }
        }
        return -1;
    }

    if (m_current_index > 0) {
        return m_current_index - 1;
    }
    if (m_repeat_mode == RepeatMode::ALL) {
        return n - 1;
    }
    return -1;
}

} // namespace dobar::media
