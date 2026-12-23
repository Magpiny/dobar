// /////////////////////////////////////////////////////////////////////////////
// Name:        src/media/mpv_sw_video_item.hpp
// Purpose:     CPU software-rendered libmpv video surface for GPU-less/VM hosts
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-23
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

#pragma once

// SPDX-License-Identifier: GPL-3.0-or-later

#include "dobar_config.hpp"

#include <QImage>
#include <QQuickPaintedItem>

#include <atomic>

#if DOBAR_HAS_MPV
#include <mpv/render.h>
#endif

namespace dobar::media {

class MpvSwVideoItem : public QQuickPaintedItem {
    Q_OBJECT

public:
    explicit MpvSwVideoItem(QQuickItem *parent = nullptr);
    ~MpvSwVideoItem() override;

    void paint(QPainter *painter) override;

public Q_SLOTS:
    void requestRenderUpdate();

private:
#if DOBAR_HAS_MPV
    static void OnUpdate(void *ctx);
    void EnsureRenderContext();
    void DestroyRenderContext();

    mpv_render_context *m_render_ctx {nullptr};
    QImage m_frame;
    std::atomic<bool> m_update_pending {false};
#endif
};

} // namespace dobar::media
