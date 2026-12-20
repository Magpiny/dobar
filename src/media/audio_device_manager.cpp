// /////////////////////////////////////////////////////////////////////////////
// Name:        src/media/audio_device_manager.cpp
// Purpose:     Hot-swappable audio output (DAC) device monitor and EQ presets
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-15
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

// SPDX-License-Identifier: GPL-3.0-or-later

#include "media/audio_device_manager.hpp"

#if DOBAR_HAS_MPV
#include "media/mpv_video_item.hpp"
#include <mpv/client.h>
#include <cstring>
#else
#include <QAudioDevice>
#endif
#include <QVariantMap>

namespace dobar::media {

AudioDeviceManager::AudioDeviceManager(QObject *parent)
    : QObject(parent) {
#if !DOBAR_HAS_MPV
    connect(&m_media_devices, &QMediaDevices::audioOutputsChanged, this, &AudioDeviceManager::RefreshDevices);
#endif
    RefreshDevices();
}

void AudioDeviceManager::SetCurrentDeviceId(const QString &device_id) {
    if (m_current_device_id == device_id) {
        return;
    }
    m_current_device_id = device_id;
    Q_EMIT currentDeviceIdChanged(m_current_device_id);
}

QStringList AudioDeviceManager::EqPresetNames() {
    return {
        QStringLiteral("Flat"),
        QStringLiteral("Rock"),
        QStringLiteral("Jazz"),
        QStringLiteral("Classical"),
        QStringLiteral("Bass Boost"),
        QStringLiteral("Vocal"),
        QStringLiteral("Electronic"),
        QStringLiteral("Acoustic"),
    };
}

std::array<double, 10> AudioDeviceManager::PresetBands(const QString &preset_name) {
    if (preset_name == QLatin1StringView("Rock")) {
        return {4.5, 3.0, 1.5, 0.0, -1.0, 0.5, 2.5, 3.5, 4.0, 3.5};
    }
    if (preset_name == QLatin1StringView("Jazz")) {
        return {2.5, 1.5, 0.5, 1.5, -1.0, -1.0, 0.0, 1.5, 2.5, 3.0};
    }
    if (preset_name == QLatin1StringView("Classical")) {
        return {3.5, 2.5, 1.5, 0.5, -0.5, -0.5, 0.0, 1.5, 2.5, 3.5};
    }
    if (preset_name == QLatin1StringView("Bass Boost")) {
        return {6.0, 5.0, 3.5, 1.5, 0.0, 0.0, 0.0, 0.0, 0.5, 1.0};
    }
    if (preset_name == QLatin1StringView("Vocal")) {
        return {-2.0, -1.5, -0.5, 1.5, 3.5, 4.0, 3.0, 1.5, 0.0, -1.0};
    }
    if (preset_name == QLatin1StringView("Electronic")) {
        return {4.5, 3.5, 1.5, 0.0, -1.5, 1.0, 0.5, 1.5, 3.5, 4.5};
    }
    if (preset_name == QLatin1StringView("Acoustic")) {
        return {3.0, 2.0, 1.0, 0.5, 1.5, 1.5, 2.5, 2.5, 2.0, 1.5};
    }
    return {0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0};
}

QVariantList AudioDeviceManager::presetBandsVariant(const QString &preset_name) const {
    const auto bands = PresetBands(preset_name);
    QVariantList list;
    list.reserve(10);
    for (double b : bands) {
        list.append(b);
    }
    return list;
}

void AudioDeviceManager::RefreshDevices() {
    QVariantList list;
#if DOBAR_HAS_MPV
    if (mpv_handle *mpv = MpvVideoItem::SharedMpvHandle()) {
        mpv_node node {};
        if (mpv_get_property(mpv, "audio-device-list", MPV_FORMAT_NODE, &node) >= 0) {
            if (node.format == MPV_FORMAT_NODE_ARRAY && node.u.list) {
                for (int i = 0; i < node.u.list->num; ++i) {
                    const mpv_node &entry = node.u.list->values[i];
                    if (entry.format != MPV_FORMAT_NODE_MAP || !entry.u.list) {
                        continue;
                    }
                    QString id;
                    QString desc;
                    for (int j = 0; j < entry.u.list->num; ++j) {
                        const char *key = entry.u.list->keys[j];
                        const mpv_node &val = entry.u.list->values[j];
                        if (val.format == MPV_FORMAT_STRING && val.u.string) {
                            if (std::strcmp(key, "name") == 0) {
                                id = QString::fromUtf8(val.u.string);
                            } else if (std::strcmp(key, "description") == 0) {
                                desc = QString::fromUtf8(val.u.string);
                            }
                        }
                    }
                    if (!id.isEmpty()) {
                        const bool is_auto = (id == QLatin1StringView("auto"));
                        list.append(QVariantMap {
                            {QStringLiteral("id"), id},
                            {QStringLiteral("description"), desc.isEmpty() ? id : desc},
                            {QStringLiteral("isDefault"), is_auto},
                        });
                    }
                }
            }
            mpv_free_node_contents(&node);
        }
    }
    if (list.isEmpty()) {
        list.append(QVariantMap {
            {QStringLiteral("id"), QStringLiteral("auto")},
            {QStringLiteral("description"), QStringLiteral("System Default Output")},
            {QStringLiteral("isDefault"), true},
        });
    }
#else
    list.append(QVariantMap {
        {QStringLiteral("id"), QStringLiteral("auto")},
        {QStringLiteral("description"), QStringLiteral("System Default Output")},
        {QStringLiteral("isDefault"), true},
    });

    const auto outputs = QMediaDevices::audioOutputs();
    for (const QAudioDevice &dev : outputs) {
        list.append(QVariantMap {
            {QStringLiteral("id"), QString::fromUtf8(dev.id())},
            {QStringLiteral("description"), dev.description()},
            {QStringLiteral("isDefault"), dev.isDefault()},
        });
    }
#endif

    m_devices = std::move(list);
    Q_EMIT devicesChanged();
}

} // namespace dobar::media
