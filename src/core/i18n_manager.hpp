// /////////////////////////////////////////////////////////////////////////////
// Name:        src/core/i18n_manager.hpp
// Purpose:     Live hot-switching 11-language internationalization manager
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-15
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

#pragma once

// SPDX-License-Identifier: GPL-3.0-or-later

#include <QHash>
#include <QObject>
#include <QString>
#include <QVariantList>

namespace dobar::core {

class I18nManager : public QObject {
    Q_OBJECT

    Q_PROPERTY(QString language READ Language WRITE SetLanguage NOTIFY languageChanged)
    Q_PROPERTY(bool isRtl READ IsRtl NOTIFY languageChanged)
    Q_PROPERTY(int rev READ Revision NOTIFY languageChanged)
    Q_PROPERTY(QVariantList availableLanguages READ AvailableLanguages CONSTANT)

public:
    explicit I18nManager(QObject *parent = nullptr);

    [[nodiscard]] QString Language() const { return m_language; }
    void SetLanguage(const QString &code);

    [[nodiscard]] bool IsRtl() const { return m_language == QLatin1StringView("ar"); }
    [[nodiscard]] int Revision() const { return m_revision; }
    [[nodiscard]] static QVariantList AvailableLanguages();

    // Pass `rev` as optional second arg in QML bindings so Qt tracks reactivity cleanly
    Q_INVOKABLE QString tr(const QString &key, int rev = 0) const;

Q_SIGNALS:
    void languageChanged();

private:
    void LoadCatalog(const QString &code);

    QString m_language {QStringLiteral("en")};
    int m_revision {0};
    QHash<QString, QString> m_fallback;
    QHash<QString, QString> m_active;
};

} // namespace dobar::core
