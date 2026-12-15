// /////////////////////////////////////////////////////////////////////////////
// Name:        src/core/settings_store.hpp
// Purpose:     Pure-Qt6 persistent settings and dual-shell window geometry store
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-15
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

#pragma once

// SPDX-License-Identifier: GPL-3.0-or-later

#include <QObject>
#include <QRect>
#include <QSettings>
#include <QStringList>
#include <QVariantList>

namespace dobar::core {

class SettingsStore : public QObject {
    Q_OBJECT

    Q_PROPERTY(QString themeId READ ThemeId WRITE SetThemeId NOTIFY themeIdChanged)
    Q_PROPERTY(QString language READ Language WRITE SetLanguage NOTIFY languageChanged)
    Q_PROPERTY(bool darkMode READ DarkMode WRITE SetDarkMode NOTIFY darkModeChanged)
    Q_PROPERTY(double volume READ Volume WRITE SetVolume NOTIFY volumeChanged)
    Q_PROPERTY(QString lastFolder READ LastFolder WRITE SetLastFolder NOTIFY lastFolderChanged)
    Q_PROPERTY(QStringList libraryFolders READ LibraryFolders WRITE SetLibraryFolders NOTIFY libraryFoldersChanged)
    Q_PROPERTY(QStringList recentFiles READ RecentFiles NOTIFY recentFilesChanged)
    Q_PROPERTY(QString replayGainMode READ ReplayGainMode WRITE SetReplayGainMode NOTIFY replayGainModeChanged)
    Q_PROPERTY(QString eqPreset READ EqPreset WRITE SetEqPreset NOTIFY eqPresetChanged)
    Q_PROPERTY(QVariantList eqBands READ EqBands WRITE SetEqBands NOTIFY eqBandsChanged)
    Q_PROPERTY(bool pinAudioOnly READ PinAudioOnly WRITE SetPinAudioOnly NOTIFY pinAudioOnlyChanged)
    Q_PROPERTY(bool autoQueueFolder READ AutoQueueFolder WRITE SetAutoQueueFolder NOTIFY autoQueueFolderChanged)
    Q_PROPERTY(bool autoHideVideoControls READ AutoHideVideoControls WRITE SetAutoHideVideoControls NOTIFY autoHideVideoControlsChanged)
    Q_PROPERTY(bool closeToTray READ CloseToTray WRITE SetCloseToTray NOTIFY closeToTrayChanged)

public:
    explicit SettingsStore(QObject *parent = nullptr);

    [[nodiscard]] QString ThemeId() const;
    void SetThemeId(const QString &theme_id);

    [[nodiscard]] QString Language() const;
    void SetLanguage(const QString &code);

    [[nodiscard]] bool DarkMode() const;
    void SetDarkMode(bool dark);

    [[nodiscard]] double Volume() const;
    void SetVolume(double volume);

    [[nodiscard]] QString LastFolder() const;
    void SetLastFolder(const QString &folder);

    [[nodiscard]] QStringList LibraryFolders() const;
    void SetLibraryFolders(const QStringList &folders);
    Q_INVOKABLE void addLibraryFolder(const QString &folder);
    Q_INVOKABLE void removeLibraryFolder(const QString &folder);

    [[nodiscard]] QStringList RecentFiles() const;
    Q_INVOKABLE void recordRecentFile(const QString &url_string);

    [[nodiscard]] QString ReplayGainMode() const;
    void SetReplayGainMode(const QString &mode);

    [[nodiscard]] QString EqPreset() const;
    void SetEqPreset(const QString &preset);

    [[nodiscard]] QVariantList EqBands() const;
    void SetEqBands(const QVariantList &bands);

    [[nodiscard]] bool PinAudioOnly() const;
    void SetPinAudioOnly(bool pin);

    [[nodiscard]] bool AutoQueueFolder() const;
    void SetAutoQueueFolder(bool enable);

    [[nodiscard]] bool AutoHideVideoControls() const;
    void SetAutoHideVideoControls(bool enable);

    [[nodiscard]] bool CloseToTray() const;
    void SetCloseToTray(bool enable);

    // Dual independent saved geometries (Elisa Music Shell vs Dragon Video Shell)
    [[nodiscard]] QRect MusicWindowGeometry() const;
    void SaveMusicWindowGeometry(const QRect &rect);

    [[nodiscard]] QRect VideoWindowGeometry() const;
    void SaveVideoWindowGeometry(const QRect &rect);

Q_SIGNALS:
    void themeIdChanged();
    void languageChanged();
    void darkModeChanged();
    void volumeChanged();
    void lastFolderChanged();
    void libraryFoldersChanged();
    void recentFilesChanged();
    void replayGainModeChanged();
    void eqPresetChanged();
    void eqBandsChanged();
    void pinAudioOnlyChanged();
    void autoQueueFolderChanged();
    void autoHideVideoControlsChanged();
    void closeToTrayChanged();

private:
    QSettings m_settings;
};

} // namespace dobar::core
