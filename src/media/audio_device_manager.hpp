// /////////////////////////////////////////////////////////////////////////////
// Name:        src/media/audio_device_manager.hpp
// Purpose:     Hot-swappable audio output (DAC) device monitor and EQ presets
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-15
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

#pragma once

// SPDX-License-Identifier: GPL-3.0-or-later

#include "dobar_config.hpp"

#if !DOBAR_HAS_MPV
#include <QMediaDevices>
#endif
#include <QObject>
#include <QStringList>
#include <QVariantList>

#include <array>

namespace dobar::media {

class AudioDeviceManager : public QObject {
    Q_OBJECT

    Q_PROPERTY(QVariantList devices READ Devices NOTIFY devicesChanged)
    Q_PROPERTY(QString currentDeviceId READ CurrentDeviceId WRITE SetCurrentDeviceId NOTIFY currentDeviceIdChanged)
    Q_PROPERTY(QStringList eqPresetNames READ EqPresetNames CONSTANT)

public:
    explicit AudioDeviceManager(QObject *parent = nullptr);

    [[nodiscard]] QVariantList Devices() const { return m_devices; }
    [[nodiscard]] QString CurrentDeviceId() const { return m_current_device_id; }
    void SetCurrentDeviceId(const QString &device_id);
    void RefreshDevices();

    [[nodiscard]] static QStringList EqPresetNames();
    [[nodiscard]] static std::array<double, 10> PresetBands(const QString &preset_name);
    Q_INVOKABLE QVariantList presetBandsVariant(const QString &preset_name) const;

Q_SIGNALS:
    void devicesChanged();
    void currentDeviceIdChanged(const QString &device_id);

private:
#if !DOBAR_HAS_MPV
    QMediaDevices m_media_devices;
#endif
    QVariantList m_devices;
    QString m_current_device_id {QStringLiteral("auto")};
};

} // namespace dobar::media
