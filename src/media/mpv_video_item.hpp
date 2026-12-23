// /////////////////////////////////////////////////////////////////////////////
// Name:        src/media/mpv_video_item.hpp
// Purpose:     QQuickFramebufferObject rendering zero-copy libmpv video frames
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-15
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

#pragma once

// SPDX-License-Identifier: GPL-3.0-or-later

#include "dobar_config.hpp"

#include <QQuickFramebufferObject>

#if DOBAR_HAS_MPV
#include <mpv/client.h>
#endif

namespace dobar::media {

#if DOBAR_HAS_MPV
class MpvEngine;
#endif

class MpvVideoItem : public QQuickFramebufferObject {
    Q_OBJECT

public:
    explicit MpvVideoItem(QQuickItem *parent = nullptr);
    ~MpvVideoItem() override = default;

    [[nodiscard]] Renderer *createRenderer() const override;

#if DOBAR_HAS_MPV
    static void SetSharedMpvEngine(MpvEngine *engine);
    [[nodiscard]] static MpvEngine *SharedMpvEngine();
    static void SetSharedMpvHandle(mpv_handle *handle);
    [[nodiscard]] static mpv_handle *SharedMpvHandle();
#endif

protected:
    void geometryChange(const QRectF &new_geometry, const QRectF &old_geometry) override;

public Q_SLOTS:
    void requestRenderUpdate();
};

} // namespace dobar::media
