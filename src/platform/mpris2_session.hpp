// /////////////////////////////////////////////////////////////////////////////
// Name:        src/platform/mpris2_session.hpp
// Purpose:     Hardened C++23 Linux MPRIS2 D-Bus session (zero Seeked flood)
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-15
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

#pragma once

// SPDX-License-Identifier: GPL-3.0-or-later

#include "media/i_playback_engine.hpp"
#include "media/play_queue_model.hpp"
#include "platform/i_media_session.hpp"

#include <memory>

namespace dobar::platform {

class Mpris2Session final : public IMediaSession {
    Q_OBJECT

public:
    explicit Mpris2Session(media::IPlaybackEngine *engine,
                           media::PlayQueueModel *queue,
                           QObject *parent = nullptr);
    ~Mpris2Session() override;

    void SetFullscreenState(bool fullscreen) override;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

[[nodiscard]] std::unique_ptr<IMediaSession> create_platform_media_session(
    media::IPlaybackEngine *engine,
    media::PlayQueueModel *queue,
    QObject *parent = nullptr);

} // namespace dobar::platform
