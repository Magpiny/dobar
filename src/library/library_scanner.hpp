// /////////////////////////////////////////////////////////////////////////////
// Name:        src/library/library_scanner.hpp
// Purpose:     Background std::jthread TagLib 2.x scanner & 256px cover cache
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-15
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

#pragma once

// SPDX-License-Identifier: GPL-3.0-or-later

#include "core/jthread_compat.hpp"
#include "library/library_database.hpp"

#include <QObject>
#include <QStringList>

#include <atomic>

namespace dobar::library {

class LibraryScanner : public QObject {
    Q_OBJECT

    Q_PROPERTY(bool scanning READ IsScanning NOTIFY scanningChanged)
    Q_PROPERTY(int scannedCount READ ScannedCount NOTIFY progressChanged)

public:
    explicit LibraryScanner(LibraryDatabase *database,
                            QString cover_cache_dir,
                            QObject *parent = nullptr);
    ~LibraryScanner() override;

    [[nodiscard]] bool IsScanning() const { return m_scanning.load(std::memory_order_acquire); }
    [[nodiscard]] int ScannedCount() const { return m_scanned_count.load(std::memory_order_acquire); }

    void StartScan(const QStringList &folders);
    void Cancel();

    [[nodiscard]] static TrackRecord ReadTrackMetadata(const QString &file_path,
                                                       const QString &cover_cache_dir);

Q_SIGNALS:
    void scanningChanged();
    void progressChanged();
    void scanCompleted(int total_tracks);

private:
    void RunScan(core::stop_token stop_token, QStringList folders);

    LibraryDatabase *m_database {nullptr};
    QString m_cover_cache_dir;
    core::jthread m_worker;
    std::atomic<bool> m_scanning {false};
    std::atomic<int> m_scanned_count {0};
};

} // namespace dobar::library
