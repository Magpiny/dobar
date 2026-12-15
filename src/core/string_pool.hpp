// /////////////////////////////////////////////////////////////////////////////
// Name:        src/core/string_pool.hpp
// Purpose:     String interning pool to eliminate duplicate artist/album RAM
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-15
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

#pragma once

// SPDX-License-Identifier: GPL-3.0-or-later

#include <QHash>
#include <QString>

#include <cstddef>
#include <mutex>

namespace dobar::core {

class StringPool {
public:
    StringPool() = default;

    [[nodiscard]] QString Intern(const QString &value) {
        if (value.isEmpty()) {
            return {};
        }
        std::scoped_lock lock(m_mutex);
        auto it = m_pool.find(value);
        if (it != m_pool.end()) {
            return it.value();
        }
        m_pool.insert(value, value);
        return value;
    }

    [[nodiscard]] std::size_t Size() const {
        std::scoped_lock lock(m_mutex);
        return static_cast<std::size_t>(m_pool.size());
    }

    void Clear() {
        std::scoped_lock lock(m_mutex);
        m_pool.clear();
    }

private:
    mutable std::mutex m_mutex;
    QHash<QString, QString> m_pool;
};

} // namespace dobar::core
