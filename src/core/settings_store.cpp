// /////////////////////////////////////////////////////////////////////////////
// Name:        src/core/settings_store.cpp
// Purpose:     Pure-Qt6 persistent settings and dual-shell window geometry store
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-15
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

// SPDX-License-Identifier: GPL-3.0-or-later

#include "core/settings_store.hpp"

#include "core/app_info.hpp"

#include <QDir>
#include <QStandardPaths>

#include <algorithm>

namespace dobar::core {

namespace {

constexpr int MAX_RECENT_FILES = 12;

[[nodiscard]] QString default_music_dir() {
    QString music = QStandardPaths::writableLocation(QStandardPaths::MusicLocation);
    if (music.isEmpty()) {
        music = QDir::homePath();
    }
    return music;
}

[[nodiscard]] QVariantList default_flat_eq() {
    return {0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0};
}

} // namespace

SettingsStore::SettingsStore(QObject *parent)
    : QObject(parent)
    , m_settings(QString(APP_ORG_NAME), QString(APP_NAME)) {}

QString SettingsStore::ThemeId() const {
    return m_settings.value(QStringLiteral("ui/themeId"), QStringLiteral("dobar_neon")).toString();
}

void SettingsStore::SetThemeId(const QString &theme_id) {
    if (ThemeId() == theme_id) {
        return;
    }
    m_settings.setValue(QStringLiteral("ui/themeId"), theme_id);
    Q_EMIT themeIdChanged();
}

QString SettingsStore::Language() const {
    return m_settings.value(QStringLiteral("ui/language"), QStringLiteral("en")).toString();
}

void SettingsStore::SetLanguage(const QString &code) {
    if (Language() == code) {
        return;
    }
    m_settings.setValue(QStringLiteral("ui/language"), code);
    Q_EMIT languageChanged();
}

bool SettingsStore::DarkMode() const {
    return m_settings.value(QStringLiteral("ui/darkMode"), true).toBool();
}

void SettingsStore::SetDarkMode(bool dark) {
    if (DarkMode() == dark) {
        return;
    }
    m_settings.setValue(QStringLiteral("ui/darkMode"), dark);
    Q_EMIT darkModeChanged();
}

double SettingsStore::Volume() const {
    return std::clamp(m_settings.value(QStringLiteral("audio/volume"), 0.85).toDouble(), 0.0, 1.0);
}

void SettingsStore::SetVolume(double volume) {
    const double clamped = std::clamp(volume, 0.0, 1.0);
    if (qFuzzyCompare(Volume(), clamped)) {
        return;
    }
    m_settings.setValue(QStringLiteral("audio/volume"), clamped);
    Q_EMIT volumeChanged();
}

QString SettingsStore::LastFolder() const {
    return m_settings.value(QStringLiteral("paths/lastFolder"), default_music_dir()).toString();
}

void SettingsStore::SetLastFolder(const QString &folder) {
    if (folder.isEmpty() || LastFolder() == folder) {
        return;
    }
    m_settings.setValue(QStringLiteral("paths/lastFolder"), folder);
    Q_EMIT lastFolderChanged();
}

QStringList SettingsStore::LibraryFolders() const {
    const QVariant val = m_settings.value(QStringLiteral("library/folders"));
    if (!val.isValid()) {
        const QString def = default_music_dir();
        return QDir(def).exists() ? QStringList {def} : QStringList {};
    }
    return val.toStringList();
}

void SettingsStore::SetLibraryFolders(const QStringList &folders) {
    QStringList cleaned;
    for (const QString &f : folders) {
        const QString c = QDir::cleanPath(f);
        if (!c.isEmpty() && !cleaned.contains(c)) {
            cleaned.append(c);
        }
    }
    if (LibraryFolders() == cleaned) {
        return;
    }
    m_settings.setValue(QStringLiteral("library/folders"), cleaned);
    Q_EMIT libraryFoldersChanged();
}

void SettingsStore::addLibraryFolder(const QString &folder) {
    QStringList current = LibraryFolders();
    const QString cleaned = QDir::cleanPath(folder);
    if (!cleaned.isEmpty() && !current.contains(cleaned)) {
        current.append(cleaned);
        SetLibraryFolders(current);
    }
}

void SettingsStore::removeLibraryFolder(const QString &folder) {
    QStringList current = LibraryFolders();
    if (current.removeAll(QDir::cleanPath(folder)) > 0) {
        SetLibraryFolders(current);
    }
}

QStringList SettingsStore::RecentFiles() const {
    return m_settings.value(QStringLiteral("history/recentFiles")).toStringList();
}

void SettingsStore::recordRecentFile(const QString &url_string) {
    if (url_string.isEmpty()) {
        return;
    }
    QStringList recent = RecentFiles();
    recent.removeAll(url_string);
    recent.prepend(url_string);
    while (recent.size() > MAX_RECENT_FILES) {
        recent.removeLast();
    }
    m_settings.setValue(QStringLiteral("history/recentFiles"), recent);
    Q_EMIT recentFilesChanged();
}

QString SettingsStore::ReplayGainMode() const {
    return m_settings.value(QStringLiteral("audio/replayGainMode"), QStringLiteral("track")).toString();
}

void SettingsStore::SetReplayGainMode(const QString &mode) {
    if (ReplayGainMode() == mode) {
        return;
    }
    m_settings.setValue(QStringLiteral("audio/replayGainMode"), mode);
    Q_EMIT replayGainModeChanged();
}

QString SettingsStore::EqPreset() const {
    return m_settings.value(QStringLiteral("audio/eqPreset"), QStringLiteral("Flat")).toString();
}

void SettingsStore::SetEqPreset(const QString &preset) {
    if (EqPreset() == preset) {
        return;
    }
    m_settings.setValue(QStringLiteral("audio/eqPreset"), preset);
    Q_EMIT eqPresetChanged();
}

QVariantList SettingsStore::EqBands() const {
    const QVariantList stored = m_settings.value(QStringLiteral("audio/eqBands")).toList();
    if (stored.size() != 10) {
        return default_flat_eq();
    }
    QVariantList normalized;
    normalized.reserve(10);
    for (const QVariant &v : stored) {
        normalized.append(v.toDouble());
    }
    return normalized;
}

void SettingsStore::SetEqBands(const QVariantList &bands) {
    if (bands.size() != 10) {
        return;
    }
    m_settings.setValue(QStringLiteral("audio/eqBands"), bands);
    Q_EMIT eqBandsChanged();
}

bool SettingsStore::PinAudioOnly() const {
    return m_settings.value(QStringLiteral("ui/pinAudioOnly"), false).toBool();
}

void SettingsStore::SetPinAudioOnly(bool pin) {
    if (PinAudioOnly() == pin) {
        return;
    }
    m_settings.setValue(QStringLiteral("ui/pinAudioOnly"), pin);
    Q_EMIT pinAudioOnlyChanged();
}

bool SettingsStore::AutoQueueFolder() const {
    return m_settings.value(QStringLiteral("playback/autoQueueFolder"), true).toBool();
}

void SettingsStore::SetAutoQueueFolder(bool enable) {
    if (AutoQueueFolder() == enable) {
        return;
    }
    m_settings.setValue(QStringLiteral("playback/autoQueueFolder"), enable);
    Q_EMIT autoQueueFolderChanged();
}

bool SettingsStore::AutoHideVideoControls() const {
    return m_settings.value(QStringLiteral("video/autoHideControls"), true).toBool();
}

void SettingsStore::SetAutoHideVideoControls(bool enable) {
    if (AutoHideVideoControls() == enable) {
        return;
    }
    m_settings.setValue(QStringLiteral("video/autoHideControls"), enable);
    Q_EMIT autoHideVideoControlsChanged();
}

bool SettingsStore::CloseToTray() const {
    return m_settings.value(QStringLiteral("app/closeToTray"), false).toBool();
}

void SettingsStore::SetCloseToTray(bool enable) {
    if (CloseToTray() == enable) {
        return;
    }
    m_settings.setValue(QStringLiteral("app/closeToTray"), enable);
    Q_EMIT closeToTrayChanged();
}

QRect SettingsStore::MusicWindowGeometry() const {
    return m_settings.value(QStringLiteral("window/musicGeometry"), QRect(120, 80, 1220, 780)).toRect();
}

void SettingsStore::SaveMusicWindowGeometry(const QRect &rect) {
    if (rect.width() >= 640 && rect.height() >= 480) {
        m_settings.setValue(QStringLiteral("window/musicGeometry"), rect);
    }
}

QRect SettingsStore::VideoWindowGeometry() const {
    return m_settings.value(QStringLiteral("window/videoGeometry"), QRect(160, 100, 1120, 640)).toRect();
}

void SettingsStore::SaveVideoWindowGeometry(const QRect &rect) {
    if (rect.width() >= 480 && rect.height() >= 320) {
        m_settings.setValue(QStringLiteral("window/videoGeometry"), rect);
    }
}

} // namespace dobar::core
