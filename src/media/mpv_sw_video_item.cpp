// /////////////////////////////////////////////////////////////////////////////
// Name:        src/media/mpv_sw_video_item.cpp
// Purpose:     CPU software-rendered libmpv video surface for GPU-less/VM hosts
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-23
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

// SPDX-License-Identifier: GPL-3.0-or-later

#include "media/mpv_sw_video_item.hpp"

#include "media/mpv_video_item.hpp"

#include <QPainter>
#include <QQuickWindow>

#if DOBAR_HAS_MPV
#include "media/mpv_engine.hpp"
#include <QMetaObject>
#include <algorithm>
#endif

namespace dobar::media {

#if DOBAR_HAS_MPV

MpvSwVideoItem::MpvSwVideoItem(QQuickItem *parent)
    : QQuickPaintedItem(parent) {
    setOpaquePainting(true);
    setRenderTarget(QQuickPaintedItem::Image);
    setAntialiasing(false);
}

MpvSwVideoItem::~MpvSwVideoItem() {
    DestroyRenderContext();
}

void MpvSwVideoItem::EnsureRenderContext() {
    if (m_render_ctx) {
        return;
    }
    mpv_handle *mpv = MpvVideoItem::SharedMpvHandle();
    if (!mpv) {
        return;
    }

    mpv_render_param params[] = {
        {MPV_RENDER_PARAM_API_TYPE, const_cast<char *>(MPV_RENDER_API_TYPE_SW)},
        {MPV_RENDER_PARAM_INVALID, nullptr},
    };
    if (mpv_render_context_create(&m_render_ctx, mpv, params) >= 0) {
        mpv_render_context_set_update_callback(m_render_ctx, &MpvSwVideoItem::OnUpdate, this);
        if (MpvEngine *engine = MpvVideoItem::SharedMpvEngine()) {
            QMetaObject::invokeMethod(engine, "NotifyRenderContextReady", Qt::QueuedConnection);
        }
        QMetaObject::invokeMethod(this, "requestRenderUpdate", Qt::QueuedConnection);
    }
}

void MpvSwVideoItem::DestroyRenderContext() {
    if (MpvEngine *engine = MpvVideoItem::SharedMpvEngine()) {
        QMetaObject::invokeMethod(engine, "NotifyRenderContextDestroyed", Qt::QueuedConnection);
    }
    if (m_render_ctx) {
        mpv_render_context_set_update_callback(m_render_ctx, nullptr, nullptr);
        mpv_render_context_free(m_render_ctx);
        m_render_ctx = nullptr;
    }
}

void MpvSwVideoItem::paint(QPainter *painter) {
    m_update_pending.store(false, std::memory_order_release);
    if (!painter) {
        return;
    }

    EnsureRenderContext();
    if (!m_render_ctx) {
        painter->fillRect(boundingRect(), Qt::black);
        return;
    }

    const qreal dpr = window() ? window()->effectiveDevicePixelRatio() : 1.0;
    const int target_w = std::clamp(static_cast<int>(width() * dpr), 2, 1920);
    const int target_h = std::clamp(static_cast<int>(height() * dpr), 2, 1080);

    if (m_frame.width() != target_w || m_frame.height() != target_h) {
        m_frame = QImage(target_w, target_h, QImage::Format_RGB32);
        m_frame.fill(Qt::black);
    }

    const std::uint64_t flags = mpv_render_context_update(m_render_ctx);
    Q_UNUSED(flags)

    int sw_size[2] = {m_frame.width(), m_frame.height()};
    std::size_t stride = static_cast<std::size_t>(m_frame.bytesPerLine());
    char format[] = "bgr0";
    mpv_render_param params[] = {
        {MPV_RENDER_PARAM_SW_SIZE, sw_size},
        {MPV_RENDER_PARAM_SW_FORMAT, format},
        {MPV_RENDER_PARAM_SW_STRIDE, &stride},
        {MPV_RENDER_PARAM_SW_POINTER, m_frame.bits()},
        {MPV_RENDER_PARAM_INVALID, nullptr},
    };
    mpv_render_context_render(m_render_ctx, params);
    painter->drawImage(boundingRect(), m_frame);
}

void MpvSwVideoItem::OnUpdate(void *ctx) {
    auto *self = static_cast<MpvSwVideoItem *>(ctx);
    if (!self->m_update_pending.exchange(true, std::memory_order_acq_rel)) {
        QMetaObject::invokeMethod(self, "requestRenderUpdate", Qt::QueuedConnection);
    }
}

void MpvSwVideoItem::requestRenderUpdate() {
    update();
}

#else

MpvSwVideoItem::MpvSwVideoItem(QQuickItem *parent)
    : QQuickPaintedItem(parent) {}

MpvSwVideoItem::~MpvSwVideoItem() = default;

void MpvSwVideoItem::paint(QPainter *painter) {
    if (painter) {
        painter->fillRect(boundingRect(), Qt::black);
    }
}

void MpvSwVideoItem::requestRenderUpdate() {}

#endif // DOBAR_HAS_MPV

} // namespace dobar::media
