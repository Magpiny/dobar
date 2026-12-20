// /////////////////////////////////////////////////////////////////////////////
// Name:        src/ui/mdl_theme.cpp
// Purpose:     Magpiny Design Language (MDL v1.0) reactive theme token provider
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-15
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

// SPDX-License-Identifier: GPL-3.0-or-later

#include "ui/mdl_theme.hpp"

#include <QGuiApplication>
#include <QPalette>
#include <QStyleHints>
#include <QVariantMap>

namespace dobar::ui {

MdlTheme::MdlTheme(QObject *parent)
    : QObject(parent) {
    ApplyPalette();
    if (qobject_cast<QGuiApplication *>(QCoreApplication::instance())) {
        if (auto *hints = QGuiApplication::styleHints()) {
            hints->setColorScheme(m_dark_mode ? Qt::ColorScheme::Dark : Qt::ColorScheme::Light);
            connect(hints, &QStyleHints::colorSchemeChanged, this, [this] {
                if (!m_dark_mode) {
                    ApplyPalette();
                    Q_EMIT themeChanged();
                }
            });
        }
    }
}

void MdlTheme::SetThemeId(const QString &theme_id) {
    if (m_theme_id == theme_id) {
        return;
    }
    m_theme_id = theme_id;
    ApplyPalette();
    Q_EMIT themeChanged();
}

void MdlTheme::SetDarkMode(bool dark) {
    if (m_dark_mode == dark) {
        return;
    }
    m_dark_mode = dark;
    if (qobject_cast<QGuiApplication *>(QCoreApplication::instance())) {
        if (auto *hints = QGuiApplication::styleHints()) {
            hints->setColorScheme(m_dark_mode ? Qt::ColorScheme::Dark : Qt::ColorScheme::Light);
        }
    }
    ApplyPalette();
    Q_EMIT themeChanged();
}

QVariantList MdlTheme::AvailableThemes() {
    return {
        QVariantMap {{QStringLiteral("id"), QStringLiteral("dobar_neon")},
                     {QStringLiteral("name"), QStringLiteral("Dobar Neon Glass")},
                     {QStringLiteral("swatch"), QStringLiteral("#2DE2E6")}},
        QVariantMap {{QStringLiteral("id"), QStringLiteral("obsidian_amber")},
                     {QStringLiteral("name"), QStringLiteral("Obsidian & Amber")},
                     {QStringLiteral("swatch"), QStringLiteral("#E5A00D")}},
        QVariantMap {{QStringLiteral("id"), QStringLiteral("nordic_slate")},
                     {QStringLiteral("name"), QStringLiteral("Nordic Slate")},
                     {QStringLiteral("swatch"), QStringLiteral("#528BFF")}},
        QVariantMap {{QStringLiteral("id"), QStringLiteral("warm_atelier")},
                     {QStringLiteral("name"), QStringLiteral("Warm Atelier")},
                     {QStringLiteral("swatch"), QStringLiteral("#D8845B")}},
        QVariantMap {{QStringLiteral("id"), QStringLiteral("botanical_sage")},
                     {QStringLiteral("name"), QStringLiteral("Botanical Sage")},
                     {QStringLiteral("swatch"), QStringLiteral("#50B88A")}},
        QVariantMap {{QStringLiteral("id"), QStringLiteral("twilight_plum")},
                     {QStringLiteral("name"), QStringLiteral("Twilight Plum")},
                     {QStringLiteral("swatch"), QStringLiteral("#A78BFA")}},
    };
}

QColor MdlTheme::SpecularTop() const {
    return m_dark_mode ? QColor(255, 255, 255, 18) : QColor(255, 255, 255, 140);
}

QColor MdlTheme::HoverOverlay() const {
    QColor c = m_text_primary;
    c.setAlpha(15); // 6% opacity per MDL v1.0 §2.2
    return c;
}

QColor MdlTheme::PressedOverlay() const {
    QColor c = m_text_primary;
    c.setAlpha(30); // 12% opacity per MDL v1.0 §2.2
    return c;
}

void MdlTheme::ApplyPalette() {
    m_ambient_glow = QColor(QStringLiteral("#1D183B"));

    // When Light Mode is enabled, adopt the OS/System Light Palette cleanly across all themes
    if (!m_dark_mode) {
        const bool has_gui = qobject_cast<QGuiApplication *>(QCoreApplication::instance()) != nullptr;
        const QPalette sys = has_gui ? QGuiApplication::palette() : QPalette {};
        const QColor sys_win = sys.color(QPalette::Window);
        const bool os_is_light = has_gui && (sys_win.lightness() > 140);

        m_canvas = os_is_light ? sys_win : QColor(QStringLiteral("#F4F6FA"));
        m_surface = os_is_light ? sys.color(QPalette::Base) : QColor(QStringLiteral("#FFFFFF"));
        m_surface_elev = os_is_light ? sys.color(QPalette::AlternateBase) : QColor(QStringLiteral("#EDF1F7"));
        m_border = os_is_light ? sys.color(QPalette::Mid) : QColor(QStringLiteral("#D2DAE6"));
        m_text_primary = os_is_light ? sys.color(QPalette::WindowText) : QColor(QStringLiteral("#141923"));
        m_text_muted = os_is_light ? sys.color(QPalette::PlaceholderText) : QColor(QStringLiteral("#5A657A"));
        m_accent = os_is_light ? sys.color(QPalette::Highlight) : QColor(QStringLiteral("#0284C7"));
        m_accent_hover = m_accent.darker(112);
        m_accent_text = os_is_light ? sys.color(QPalette::HighlightedText) : QColor(QStringLiteral("#FFFFFF"));
        m_ambient_glow = m_canvas;

        // Preserve signature theme accent tint when user picked a specific palette
        if (m_theme_id == QLatin1StringView("dobar_neon")) {
            m_accent = QColor(QStringLiteral("#0891B2"));
            m_accent_hover = QColor(QStringLiteral("#0E7490"));
            m_accent_text = QColor(QStringLiteral("#FFFFFF"));
        } else if (m_theme_id == QLatin1StringView("warm_atelier")) {
            m_accent = QColor(QStringLiteral("#A85834"));
            m_accent_hover = QColor(QStringLiteral("#8F4828"));
            m_accent_text = QColor(QStringLiteral("#FFFDFB"));
        } else if (m_theme_id == QLatin1StringView("botanical_sage")) {
            m_accent = QColor(QStringLiteral("#2A6F52"));
            m_accent_hover = QColor(QStringLiteral("#215941"));
            m_accent_text = QColor(QStringLiteral("#FBFDFB"));
        } else if (m_theme_id == QLatin1StringView("twilight_plum")) {
            m_accent = QColor(QStringLiteral("#7C3AED"));
            m_accent_hover = QColor(QStringLiteral("#6D28D9"));
            m_accent_text = QColor(QStringLiteral("#FAF8FC"));
        } else if (m_theme_id == QLatin1StringView("obsidian_amber")) {
            m_accent = QColor(QStringLiteral("#B45309"));
            m_accent_hover = QColor(QStringLiteral("#92400E"));
            m_accent_text = QColor(QStringLiteral("#FFFBEB"));
        }
        return;
    }

    if (m_theme_id == QLatin1StringView("dobar_neon")) {
        // Signature Dobar Neon Glass (#0B0F19 obsidian, #2DE2E6 cyan, #D946EF magenta, #FF7B54 coral)
        m_canvas = QColor(QStringLiteral("#0B0F19"));
        m_surface = QColor(QStringLiteral("#11182A"));
        m_surface_elev = QColor(QStringLiteral("#172038"));
        m_border = QColor(QStringLiteral("#293758"));
        m_text_primary = QColor(QStringLiteral("#F4F7FF"));
        m_text_muted = QColor(QStringLiteral("#8FA3C8"));
        m_accent = QColor(QStringLiteral("#2DE2E6"));
        m_accent_hover = QColor(QStringLiteral("#5CEFF2"));
        m_accent_text = QColor(QStringLiteral("#08101C"));
        m_ambient_glow = QColor(QStringLiteral("#1D183B"));
        return;
    }

    if (m_theme_id == QLatin1StringView("nordic_slate")) {
        if (m_dark_mode) {
            m_canvas = QColor(QStringLiteral("#11151E"));
            m_surface = QColor(QStringLiteral("#19202D"));
            m_surface_elev = QColor(QStringLiteral("#222B3B"));
            m_border = QColor(QStringLiteral("#2B3548"));
            m_text_primary = QColor(QStringLiteral("#EEF2F8"));
            m_text_muted = QColor(QStringLiteral("#8D9BB2"));
            m_accent = QColor(QStringLiteral("#528BFF"));
            m_accent_hover = QColor(QStringLiteral("#6B9EFF"));
            m_accent_text = QColor(QStringLiteral("#0B1018"));
        } else {
            m_canvas = QColor(QStringLiteral("#F3F6FA"));
            m_surface = QColor(QStringLiteral("#FBFCFE"));
            m_surface_elev = QColor(QStringLiteral("#F8FAFC"));
            m_border = QColor(QStringLiteral("#DAE2EE"));
            m_text_primary = QColor(QStringLiteral("#141C2B"));
            m_text_muted = QColor(QStringLiteral("#5B687E"));
            m_accent = QColor(QStringLiteral("#2563EB"));
            m_accent_hover = QColor(QStringLiteral("#1D4ED8"));
            m_accent_text = QColor(QStringLiteral("#F8FAFC"));
        }
        return;
    }

    if (m_theme_id == QLatin1StringView("warm_atelier")) {
        if (m_dark_mode) {
            m_canvas = QColor(QStringLiteral("#191513"));
            m_surface = QColor(QStringLiteral("#231E1B"));
            m_surface_elev = QColor(QStringLiteral("#2D2622"));
            m_border = QColor(QStringLiteral("#39302B"));
            m_text_primary = QColor(QStringLiteral("#F3EDE7"));
            m_text_muted = QColor(QStringLiteral("#A4968C"));
            m_accent = QColor(QStringLiteral("#D8845B"));
            m_accent_hover = QColor(QStringLiteral("#E29772"));
            m_accent_text = QColor(QStringLiteral("#191513"));
        } else {
            m_canvas = QColor(QStringLiteral("#F7F3EE"));
            m_surface = QColor(QStringLiteral("#FFFDFB"));
            m_surface_elev = QColor(QStringLiteral("#FAF6F2"));
            m_border = QColor(QStringLiteral("#E4DCD3"));
            m_text_primary = QColor(QStringLiteral("#241C17"));
            m_text_muted = QColor(QStringLiteral("#74665C"));
            m_accent = QColor(QStringLiteral("#A85834"));
            m_accent_hover = QColor(QStringLiteral("#8F4828"));
            m_accent_text = QColor(QStringLiteral("#FFFDFB"));
        }
        return;
    }

    if (m_theme_id == QLatin1StringView("botanical_sage")) {
        if (m_dark_mode) {
            m_canvas = QColor(QStringLiteral("#121815"));
            m_surface = QColor(QStringLiteral("#1A231E"));
            m_surface_elev = QColor(QStringLiteral("#232F28"));
            m_border = QColor(QStringLiteral("#2B3831"));
            m_text_primary = QColor(QStringLiteral("#EAF1EC"));
            m_text_muted = QColor(QStringLiteral("#8CA194"));
            m_accent = QColor(QStringLiteral("#50B88A"));
            m_accent_hover = QColor(QStringLiteral("#68C79D"));
            m_accent_text = QColor(QStringLiteral("#101713"));
        } else {
            m_canvas = QColor(QStringLiteral("#F2F6F3"));
            m_surface = QColor(QStringLiteral("#FBFDFB"));
            m_surface_elev = QColor(QStringLiteral("#F5F9F6"));
            m_border = QColor(QStringLiteral("#D6E1DA"));
            m_text_primary = QColor(QStringLiteral("#16231C"));
            m_text_muted = QColor(QStringLiteral("#586D61"));
            m_accent = QColor(QStringLiteral("#2A6F52"));
            m_accent_hover = QColor(QStringLiteral("#215941"));
            m_accent_text = QColor(QStringLiteral("#FBFDFB"));
        }
        return;
    }

    if (m_theme_id == QLatin1StringView("twilight_plum")) {
        if (m_dark_mode) {
            m_canvas = QColor(QStringLiteral("#15131B"));
            m_surface = QColor(QStringLiteral("#1E1B26"));
            m_surface_elev = QColor(QStringLiteral("#282433"));
            m_border = QColor(QStringLiteral("#342F42"));
            m_text_primary = QColor(QStringLiteral("#F0EDF7"));
            m_text_muted = QColor(QStringLiteral("#9990AD"));
            m_accent = QColor(QStringLiteral("#A78BFA"));
            m_accent_hover = QColor(QStringLiteral("#B9A3FC"));
            m_accent_text = QColor(QStringLiteral("#15131B"));
        } else {
            m_canvas = QColor(QStringLiteral("#F6F4F9"));
            m_surface = QColor(QStringLiteral("#FCFBFE"));
            m_surface_elev = QColor(QStringLiteral("#FAF8FC"));
            m_border = QColor(QStringLiteral("#E1DBE9"));
            m_text_primary = QColor(QStringLiteral("#1C1826"));
            m_text_muted = QColor(QStringLiteral("#665E78"));
            m_accent = QColor(QStringLiteral("#7C3AED"));
            m_accent_hover = QColor(QStringLiteral("#6D28D9"));
            m_accent_text = QColor(QStringLiteral("#FAF8FC"));
        }
        return;
    }

    // Default Signature Theme: Obsidian & Amber (Dark) / Nordic Slate (Light fallback)
    if (!m_dark_mode) {
        m_canvas = QColor(QStringLiteral("#F3F6FA"));
        m_surface = QColor(QStringLiteral("#FBFCFE"));
        m_surface_elev = QColor(QStringLiteral("#F8FAFC"));
        m_border = QColor(QStringLiteral("#DAE2EE"));
        m_text_primary = QColor(QStringLiteral("#141C2B"));
        m_text_muted = QColor(QStringLiteral("#5B687E"));
        m_accent = QColor(QStringLiteral("#B45309"));
        m_accent_hover = QColor(QStringLiteral("#92400E"));
        m_accent_text = QColor(QStringLiteral("#FFFBEB"));
    } else {
        m_canvas = QColor(QStringLiteral("#131315"));
        m_surface = QColor(QStringLiteral("#1C1C20"));
        m_surface_elev = QColor(QStringLiteral("#25252B"));
        m_border = QColor(QStringLiteral("#2F2F37"));
        m_text_primary = QColor(QStringLiteral("#F4F4F6"));
        m_text_muted = QColor(QStringLiteral("#8E8E9A"));
        m_accent = QColor(QStringLiteral("#E5A00D"));
        m_accent_hover = QColor(QStringLiteral("#F5B324"));
        m_accent_text = QColor(QStringLiteral("#131315"));
    }
}

} // namespace dobar::ui
