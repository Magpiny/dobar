// /////////////////////////////////////////////////////////////////////////////
// Name:        src/media/mpv_video_item.cpp
// Purpose:     QQuickFramebufferObject rendering zero-copy libmpv video frames
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-15
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

// SPDX-License-Identifier: GPL-3.0-or-later

#include "media/mpv_video_item.hpp"

#if DOBAR_HAS_MPV

#include "media/mpv_engine.hpp"

#include <QGuiApplication>
#include <QMetaObject>
#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>
#include <QPointer>
#include <QQuickOpenGLUtils>
#include <QQuickWindow>

#include <atomic>
#include <vector>

#include <mpv/render_gl.h>

namespace dobar::media {

namespace {

mpv_handle *s_shared_mpv_handle = nullptr;
QPointer<MpvEngine> s_shared_mpv_engine;

void *get_proc_address_mpv(void * /*ctx*/, const char *name) {
    QOpenGLContext *glctx = QOpenGLContext::currentContext();
    if (!glctx) {
        return nullptr;
    }
    return reinterpret_cast<void *>(glctx->getProcAddress(QByteArray(name)));
}

class MpvRenderer final : public QQuickFramebufferObject::Renderer {
public:
    explicit MpvRenderer(MpvVideoItem *item,
                         mpv_handle *mpv,
                         MpvEngine *engine,
                         void *wl_display,
                         void *x11_display)
        : m_item(item)
        , m_mpv(mpv)
        , m_engine(engine)
        , m_wl_display(wl_display)
        , m_x11_display(x11_display) {}

    ~MpvRenderer() override {
        if (m_engine) {
            QMetaObject::invokeMethod(m_engine, "NotifyRenderContextDestroyed", Qt::QueuedConnection);
        }
        if (m_render_ctx) {
            mpv_render_context_set_update_callback(m_render_ctx, nullptr, nullptr);
            mpv_render_context_free(m_render_ctx);
            m_render_ctx = nullptr;
        }
    }

    QOpenGLFramebufferObject *createFramebufferObject(const QSize &size) override {
        if (!m_render_ctx && m_mpv) {
            mpv_opengl_init_params gl_init {
                .get_proc_address = &get_proc_address_mpv,
                .get_proc_address_ctx = nullptr,
            };
            std::vector<mpv_render_param> params;
            params.reserve(5);
            params.push_back({MPV_RENDER_PARAM_API_TYPE, const_cast<char *>(MPV_RENDER_API_TYPE_OPENGL)});
            params.push_back({MPV_RENDER_PARAM_OPENGL_INIT_PARAMS, &gl_init});
            // Pass native Wayland / X11 display so Mesa VA-API activates true zero-copy EGL/DMA-BUF GPU decode
            if (m_wl_display) {
                params.push_back({MPV_RENDER_PARAM_WL_DISPLAY, m_wl_display});
            } else if (m_x11_display) {
                params.push_back({MPV_RENDER_PARAM_X11_DISPLAY, m_x11_display});
            }
            params.push_back({MPV_RENDER_PARAM_INVALID, nullptr});

            if (mpv_render_context_create(&m_render_ctx, m_mpv, params.data()) >= 0) {
                mpv_render_context_set_update_callback(m_render_ctx, &MpvRenderer::OnUpdate, this);
                if (m_engine) {
                    QMetaObject::invokeMethod(m_engine, "NotifyRenderContextReady", Qt::QueuedConnection);
                }
                if (m_item) {
                    QMetaObject::invokeMethod(m_item, "requestRenderUpdate", Qt::QueuedConnection);
                }
            }
        }
        return QQuickFramebufferObject::Renderer::createFramebufferObject(size);
    }

    void render() override {
        m_update_pending.store(false, std::memory_order_release);
        if (!m_render_ctx) {
            return;
        }
        auto *fbo = framebufferObject();
        if (!fbo) {
            return;
        }

        const std::uint64_t update_flags = mpv_render_context_update(m_render_ctx);
        Q_UNUSED(update_flags)

        mpv_opengl_fbo mpv_fbo {
            .fbo = static_cast<int>(fbo->handle()),
            .w = fbo->width(),
            .h = fbo->height(),
            .internal_format = 0,
        };
        int flip_y = 1;
        mpv_render_param params[] = {
            {MPV_RENDER_PARAM_OPENGL_FBO, &mpv_fbo},
            {MPV_RENDER_PARAM_FLIP_Y, &flip_y},
            {MPV_RENDER_PARAM_INVALID, nullptr},
        };
        mpv_render_context_render(m_render_ctx, params);
        mpv_render_context_report_swap(m_render_ctx);
        QQuickOpenGLUtils::resetOpenGLState();
    }

private:
    static void OnUpdate(void *ctx) {
        auto *self = static_cast<MpvRenderer *>(ctx);
        // Coalesce frame updates atomically so Qt's event queue never backs up on 60fps 4K/8K playback
        if (self->m_item && !self->m_update_pending.exchange(true, std::memory_order_acq_rel)) {
            QMetaObject::invokeMethod(self->m_item, "requestRenderUpdate", Qt::QueuedConnection);
        }
    }

    QPointer<MpvVideoItem> m_item;
    mpv_handle *m_mpv {nullptr};
    QPointer<MpvEngine> m_engine;
    void *m_wl_display {nullptr};
    void *m_x11_display {nullptr};
    mpv_render_context *m_render_ctx {nullptr};
    std::atomic<bool> m_update_pending {false};
};

} // namespace

MpvVideoItem::MpvVideoItem(QQuickItem *parent)
    : QQuickFramebufferObject(parent) {
    setMirrorVertically(true);
    setTextureFollowsItemSize(true);
}

QQuickFramebufferObject::Renderer *MpvVideoItem::createRenderer() const {
    void *wl_display = nullptr;
    void *x11_display = nullptr;
    if (auto *gui_app = qobject_cast<QGuiApplication *>(QCoreApplication::instance())) {
#if defined(Q_OS_UNIX) && !defined(Q_OS_DARWIN)
#if QT_CONFIG(wayland)
        if (auto *wl = gui_app->nativeInterface<QNativeInterface::QWaylandApplication>()) {
            wl_display = wl->display();
        }
#endif
#if QT_CONFIG(xcb)
        if (!wl_display) {
            if (auto *x11 = gui_app->nativeInterface<QNativeInterface::QX11Application>()) {
                x11_display = x11->display();
            }
        }
#endif
#endif
    }
    return new MpvRenderer(
        const_cast<MpvVideoItem *>(this), s_shared_mpv_handle, s_shared_mpv_engine, wl_display, x11_display);
}

void MpvVideoItem::geometryChange(const QRectF &new_geometry, const QRectF &old_geometry) {
    QQuickFramebufferObject::geometryChange(new_geometry, old_geometry);
    if (new_geometry.size() != old_geometry.size()) {
        update();
    }
}

void MpvVideoItem::SetSharedMpvEngine(MpvEngine *engine) {
    s_shared_mpv_engine = engine;
}

MpvEngine *MpvVideoItem::SharedMpvEngine() {
    return s_shared_mpv_engine.data();
}

void MpvVideoItem::SetSharedMpvHandle(mpv_handle *handle) {
    s_shared_mpv_handle = handle;
}

mpv_handle *MpvVideoItem::SharedMpvHandle() {
    return s_shared_mpv_handle;
}

void MpvVideoItem::requestRenderUpdate() {
    update();
}

} // namespace dobar::media

#else

namespace dobar::media {

MpvVideoItem::MpvVideoItem(QQuickItem *parent)
    : QQuickFramebufferObject(parent) {}

QQuickFramebufferObject::Renderer *MpvVideoItem::createRenderer() const {
    return nullptr;
}

void MpvVideoItem::geometryChange(const QRectF &new_geometry, const QRectF &old_geometry) {
    QQuickFramebufferObject::geometryChange(new_geometry, old_geometry);
}

void MpvVideoItem::requestRenderUpdate() {}

} // namespace dobar::media

#endif // DOBAR_HAS_MPV
