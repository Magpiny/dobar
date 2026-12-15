// /////////////////////////////////////////////////////////////////////////////
// Name:        src/core/app_info.hpp
// Purpose:     Application identity and compile-time metadata constants
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-15
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

#pragma once

// SPDX-License-Identifier: GPL-3.0-or-later

#include "dobar_config.hpp"

#include <QLatin1StringView>

namespace dobar::core {

inline constexpr QLatin1StringView APP_NAME {"Dobar"};
inline constexpr QLatin1StringView APP_BINARY {"dobar"};
inline constexpr QLatin1StringView APP_ORG_NAME {"Magpiny"};
inline constexpr QLatin1StringView APP_ORG_DOMAIN {"magpiny.org"};
inline constexpr QLatin1StringView APP_ID {"org.magpiny.dobar"};
inline constexpr QLatin1StringView APP_VERSION {DOBAR_VERSION_STRING};
inline constexpr QLatin1StringView APP_HOMEPAGE {"https://github.com/Magpiny/dobar"};
inline constexpr QLatin1StringView MPRIS_SERVICE_NAME {"org.mpris.MediaPlayer2.dobar"};
inline constexpr QLatin1StringView MPRIS_TRACK_PREFIX {"/org/magpiny/dobar/track/"};

} // namespace dobar::core
