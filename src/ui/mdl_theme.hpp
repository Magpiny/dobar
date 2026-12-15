// /////////////////////////////////////////////////////////////////////////////
// Name:        src/ui/mdl_theme.hpp
// Purpose:     Magpiny Design Language (MDL v1.0) reactive theme token provider
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-15
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

#pragma once

// SPDX-License-Identifier: GPL-3.0-or-later

#include <QColor>
#include <QObject>
#include <QString>
#include <QVariantList>

namespace dobar::ui {

class MdlTheme : public QObject {
    Q_OBJECT

    Q_PROPERTY(QString themeId READ ThemeId WRITE SetThemeId NOTIFY themeChanged)
    Q_PROPERTY(bool darkMode READ DarkMode WRITE SetDarkMode NOTIFY themeChanged)
    Q_PROPERTY(QVariantList availableThemes READ AvailableThemes CONSTANT)

    // Color tokens (MDL v1.0 §4)
    Q_PROPERTY(QColor canvas READ Canvas NOTIFY themeChanged)
    Q_PROPERTY(QColor surface READ Surface NOTIFY themeChanged)
    Q_PROPERTY(QColor surfaceElev READ SurfaceElev NOTIFY themeChanged)
    Q_PROPERTY(QColor border READ Border NOTIFY themeChanged)
    Q_PROPERTY(QColor textPrimary READ TextPrimary NOTIFY themeChanged)
    Q_PROPERTY(QColor textMuted READ TextMuted NOTIFY themeChanged)
    Q_PROPERTY(QColor accent READ Accent NOTIFY themeChanged)
    Q_PROPERTY(QColor accentHover READ AccentHover NOTIFY themeChanged)
    Q_PROPERTY(QColor accentText READ AccentText NOTIFY themeChanged)
    Q_PROPERTY(QColor neonCyan READ NeonCyan CONSTANT)
    Q_PROPERTY(QColor neonMagenta READ NeonMagenta CONSTANT)
    Q_PROPERTY(QColor neonCoral READ NeonCoral CONSTANT)
    Q_PROPERTY(QColor ambientGlow READ AmbientGlow NOTIFY themeChanged)
    Q_PROPERTY(QColor specularTop READ SpecularTop NOTIFY themeChanged)
    Q_PROPERTY(QColor hoverOverlay READ HoverOverlay NOTIFY themeChanged)
    Q_PROPERTY(QColor pressedOverlay READ PressedOverlay NOTIFY themeChanged)
    Q_PROPERTY(QColor danger READ Danger NOTIFY themeChanged)
    Q_PROPERTY(QString displayFont READ DisplayFont CONSTANT)
    Q_PROPERTY(QString bodyFont READ BodyFont CONSTANT)

    // Spatial & Geometry tokens (MDL v1.0 §1–§3)
    Q_PROPERTY(int space1 READ Space1 CONSTANT)
    Q_PROPERTY(int space2 READ Space2 CONSTANT)
    Q_PROPERTY(int space3 READ Space3 CONSTANT)
    Q_PROPERTY(int space4 READ Space4 CONSTANT)
    Q_PROPERTY(int space5 READ Space5 CONSTANT)
    Q_PROPERTY(int space6 READ Space6 CONSTANT)
    Q_PROPERTY(int space8 READ Space8 CONSTANT)

    Q_PROPERTY(int radiusXs READ RadiusXs CONSTANT)
    Q_PROPERTY(int radiusSm READ RadiusSm CONSTANT)
    Q_PROPERTY(int radiusMd READ RadiusMd CONSTANT)
    Q_PROPERTY(int radiusLg READ RadiusLg CONSTANT)

    Q_PROPERTY(int animMicro READ AnimMicro CONSTANT)
    Q_PROPERTY(int animStandard READ AnimStandard CONSTANT)
    Q_PROPERTY(int animPanel READ AnimPanel CONSTANT)

public:
    explicit MdlTheme(QObject *parent = nullptr);

    [[nodiscard]] QString ThemeId() const { return m_theme_id; }
    void SetThemeId(const QString &theme_id);

    [[nodiscard]] bool DarkMode() const { return m_dark_mode; }
    void SetDarkMode(bool dark);

    [[nodiscard]] static QVariantList AvailableThemes();

    [[nodiscard]] QColor Canvas() const { return m_canvas; }
    [[nodiscard]] QColor Surface() const { return m_surface; }
    [[nodiscard]] QColor SurfaceElev() const { return m_surface_elev; }
    [[nodiscard]] QColor Border() const { return m_border; }
    [[nodiscard]] QColor TextPrimary() const { return m_text_primary; }
    [[nodiscard]] QColor TextMuted() const { return m_text_muted; }
    [[nodiscard]] QColor Accent() const { return m_accent; }
    [[nodiscard]] QColor AccentHover() const { return m_accent_hover; }
    [[nodiscard]] QColor AccentText() const { return m_accent_text; }
    [[nodiscard]] QColor NeonCyan() const { return QColor(QStringLiteral("#2DE2E6")); }
    [[nodiscard]] QColor NeonMagenta() const { return QColor(QStringLiteral("#D946EF")); }
    [[nodiscard]] QColor NeonCoral() const { return QColor(QStringLiteral("#FF7B54")); }
    [[nodiscard]] QColor AmbientGlow() const { return m_ambient_glow; }
    [[nodiscard]] QColor SpecularTop() const;
    [[nodiscard]] QColor HoverOverlay() const;
    [[nodiscard]] QColor PressedOverlay() const;
    [[nodiscard]] QColor Danger() const { return m_dark_mode ? QColor(QStringLiteral("#EF4444")) : QColor(QStringLiteral("#DC2626")); }
    [[nodiscard]] QString DisplayFont() const { return QStringLiteral("Exo 2"); }
    [[nodiscard]] QString BodyFont() const { return QStringLiteral("Inter"); }

    [[nodiscard]] int Space1() const { return 4; }
    [[nodiscard]] int Space2() const { return 8; }
    [[nodiscard]] int Space3() const { return 12; }
    [[nodiscard]] int Space4() const { return 16; }
    [[nodiscard]] int Space5() const { return 20; }
    [[nodiscard]] int Space6() const { return 24; }
    [[nodiscard]] int Space8() const { return 32; }

    [[nodiscard]] int RadiusXs() const { return 4; }
    [[nodiscard]] int RadiusSm() const { return 7; }
    [[nodiscard]] int RadiusMd() const { return 12; }
    [[nodiscard]] int RadiusLg() const { return 16; }

    [[nodiscard]] int AnimMicro() const { return 120; }
    [[nodiscard]] int AnimStandard() const { return 200; }
    [[nodiscard]] int AnimPanel() const { return 280; }

Q_SIGNALS:
    void themeChanged();

private:
    void ApplyPalette();

    QString m_theme_id {QStringLiteral("dobar_neon")};
    bool m_dark_mode {true};

    QColor m_canvas;
    QColor m_surface;
    QColor m_surface_elev;
    QColor m_border;
    QColor m_text_primary;
    QColor m_text_muted;
    QColor m_accent;
    QColor m_accent_hover;
    QColor m_accent_text;
    QColor m_ambient_glow;
};

} // namespace dobar::ui
