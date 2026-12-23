# /////////////////////////////////////////////////////////////////////////////
# Name:        CMakeLists.txt
# Purpose:     Root CMake build configuration for Dobar (100% Pure Qt6 + C++23)
# Author:      Wanjare S<samuelwanjare@protonmail.com>
# Created:     2026-12-15
# Copyright:   (c) 2026 Magpiny. All rights reserved.
# Licence:     GPL-3.0-or-later
# /////////////////////////////////////////////////////////////////////////////

cmake_minimum_required(VERSION 3.28)

project(Dobar
    VERSION 1.1.4
    DESCRIPTION "Lightweight cross-platform Music Library & Video Player"
    HOMEPAGE_URL "https://github.com/Magpiny/dobar"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

include(GNUInstallDirs)
include(CTest)
include(FeatureSummary)
include(CheckIPOSupported)

option(DOBAR_ENABLE_MPV "Enable libmpv primary playback engine when available" ON)
option(DOBAR_ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

# Core native libraries (SQLite3, TagLib, optional libmpv) — detect libmpv BEFORE Qt6 so
# we avoid linking Qt6::Multimedia (and bundling a duplicate FFmpeg) when libmpv is active.
find_package(PkgConfig QUIET)
find_package(SQLite3 QUIET)
if(NOT SQLite3_FOUND AND WIN32)
    find_package(unofficial-sqlite3 CONFIG QUIET)
endif()

if(TARGET SQLite3::SQLite3)
    set(DOBAR_SQLITE3_TARGET SQLite3::SQLite3)
elseif(TARGET SQLite::SQLite3)
    set(DOBAR_SQLITE3_TARGET SQLite::SQLite3)
elseif(TARGET unofficial::sqlite3::sqlite3)
    set(DOBAR_SQLITE3_TARGET unofficial::sqlite3::sqlite3)
else()
    message(FATAL_ERROR
        "SQLite3 development library not found.\n"
        "Install build dependencies for your OS:\n"
        "  Ubuntu/Debian: sudo apt install cmake ninja-build pkg-config libsqlite3-dev libtag-dev libmpv-dev qt6-base-dev qt6-declarative-dev libgl1-mesa-dev\n"
        "  Arch/CachyOS:  sudo pacman -S cmake ninja pkgconf sqlite taglib mpv qt6-base qt6-declarative\n"
        "  Fedora:        sudo dnf install cmake ninja-build pkgconf-pkg-config sqlite-devel taglib-devel mpv-libs-devel qt6-qtbase-devel qt6-qtdeclarative-devel\n"
        "  macOS:         brew install cmake ninja pkg-config taglib mpv qt@6"
    )
endif()

if(PkgConfig_FOUND)
    pkg_check_modules(TAGLIB QUIET IMPORTED_TARGET taglib)
    if(NOT TAGLIB_FOUND)
        message(FATAL_ERROR
            "TagLib development library not found.\n"
            "  Ubuntu/Debian: sudo apt install libtag-dev  (or libtag1-dev on Ubuntu 24.04)\n"
            "  Arch/CachyOS:  sudo pacman -S taglib\n"
            "  Fedora:        sudo dnf install taglib-devel"
        )
    endif()
    if(DOBAR_ENABLE_MPV AND NOT (MPV_INCLUDE_DIR AND MPV_LIBRARY))
        pkg_check_modules(MPV QUIET IMPORTED_TARGET GLOBAL mpv)
    endif()
else()
    find_package(taglib REQUIRED)
endif()

# Direct path / fallback for Windows MSVC, macOS Homebrew, or incomplete pkg-config mpv
if(DOBAR_ENABLE_MPV AND NOT MPV_FOUND)
    find_path(MPV_INCLUDE_DIR NAMES mpv/client.h
        HINTS /opt/homebrew/include /usr/local/include
    )
    find_library(MPV_LIBRARY NAMES mpv libmpv libmpv-2
        HINTS /opt/homebrew/lib /usr/local/lib
    )
    if(MPV_INCLUDE_DIR AND MPV_LIBRARY)
        add_library(PkgConfig::MPV UNKNOWN IMPORTED GLOBAL)
        set_target_properties(PkgConfig::MPV PROPERTIES
            IMPORTED_LOCATION "${MPV_LIBRARY}"
            INTERFACE_INCLUDE_DIRECTORIES "${MPV_INCLUDE_DIR}"
        )
        set(MPV_FOUND TRUE)
        set(MPV_VERSION "custom")
    endif()
endif()

# Guarantee PkgConfig::MPV exposes both headers and library even if pkg-config returned partial metadata
if(MPV_FOUND AND TARGET PkgConfig::MPV)
    get_target_property(_mpv_inc PkgConfig::MPV INTERFACE_INCLUDE_DIRECTORIES)
    if(NOT _mpv_inc)
        find_path(MPV_INCLUDE_DIR NAMES mpv/client.h
            HINTS /opt/homebrew/include /usr/local/include
        )
        if(MPV_INCLUDE_DIR)
            set_property(TARGET PkgConfig::MPV APPEND PROPERTY
                INTERFACE_INCLUDE_DIRECTORIES "${MPV_INCLUDE_DIR}"
            )
        endif()
    endif()
    get_target_property(_mpv_loc PkgConfig::MPV IMPORTED_LOCATION)
    get_target_property(_mpv_libs PkgConfig::MPV INTERFACE_LINK_LIBRARIES)
    if(NOT _mpv_loc AND NOT _mpv_libs)
        find_library(MPV_LIBRARY NAMES mpv libmpv libmpv-2
            HINTS /opt/homebrew/lib /usr/local/lib
        )
        if(MPV_LIBRARY)
            set_property(TARGET PkgConfig::MPV APPEND PROPERTY
                INTERFACE_LINK_LIBRARIES "${MPV_LIBRARY}"
            )
        endif()
    endif()
endif()

if(MPV_FOUND)
    set(DOBAR_HAS_MPV 1)
    get_target_property(_mpv_final_inc PkgConfig::MPV INTERFACE_INCLUDE_DIRECTORIES)
    get_target_property(_mpv_final_lib PkgConfig::MPV IMPORTED_LOCATION)
    if(NOT _mpv_final_lib)
        get_target_property(_mpv_final_lib PkgConfig::MPV INTERFACE_LINK_LIBRARIES)
    endif()
    message(STATUS "Dobar: libmpv ${MPV_VERSION} found (inc: ${_mpv_final_inc}, lib: ${_mpv_final_lib}) — enabling LibMpvEngine primary backend (zero QtMultimedia overhead)")
else()
    set(DOBAR_HAS_MPV 0)
    message(STATUS "Dobar: libmpv not found — using QtMultimediaEngine backend")
endif()

# Qt6 (100% pure Qt6 — zero KDE Frameworks, zero Qt6::Widgets, zero unused Qt6::Sql)
set(QT_MIN_VERSION "6.8.0")
set(DOBAR_QT_COMPONENTS
    Core
    Gui
    Network
    OpenGL
    Qml
    Quick
    QuickControls2
)

if(NOT DOBAR_HAS_MPV)
    list(APPEND DOBAR_QT_COMPONENTS Multimedia)
endif()

if(UNIX AND NOT APPLE)
    list(APPEND DOBAR_QT_COMPONENTS DBus)
endif()

if(BUILD_TESTING)
    list(APPEND DOBAR_QT_COMPONENTS Test)
endif()

find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS ${DOBAR_QT_COMPONENTS})
qt_standard_project_setup(REQUIRES ${QT_MIN_VERSION})

set(MPV_DLL_PATH "" CACHE FILEPATH "Optional path to libmpv-2.dll to bundle on Windows")
if(WIN32 AND MPV_DLL_PATH AND EXISTS "${MPV_DLL_PATH}")
    install(FILES "${MPV_DLL_PATH}" DESTINATION "${CMAKE_INSTALL_BINDIR}")
endif()

set(DOBAR_WIN_RUNTIME_DIR "" CACHE PATH "Optional windeployqt runtime directory to bundle in CPack installers")
if(WIN32 AND DOBAR_WIN_RUNTIME_DIR AND EXISTS "${DOBAR_WIN_RUNTIME_DIR}")
    install(DIRECTORY "${DOBAR_WIN_RUNTIME_DIR}/" DESTINATION "${CMAKE_INSTALL_BINDIR}")
endif()

# Hardened compiler warnings & sanitizer support
add_library(dobar_compiler_flags INTERFACE)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(dobar_compiler_flags INTERFACE
        -Wall
        -Wextra
        -Wpedantic
        -Wshadow
        -Wnon-virtual-dtor
        -Woverloaded-virtual
        -Wformat=2
    )
    if(DOBAR_ENABLE_SANITIZERS)
        target_compile_options(dobar_compiler_flags INTERFACE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(dobar_compiler_flags INTERFACE -fsanitize=address,undefined)
    elseif(CMAKE_BUILD_TYPE STREQUAL "Release")
        target_compile_options(dobar_compiler_flags INTERFACE -ffunction-sections -fdata-sections)
        if(APPLE)
            target_link_options(dobar_compiler_flags INTERFACE -Wl,-dead_strip)
        else()
            target_link_options(dobar_compiler_flags INTERFACE -Wl,--gc-sections)
        endif()
    endif()
elseif(MSVC)
    target_compile_options(dobar_compiler_flags INTERFACE /W4 /permissive- /Zc:__cplusplus)
    target_link_options(dobar_compiler_flags INTERFACE $<$<CONFIG:Release>:/OPT:REF /OPT:ICF>)
endif()

# Enable LTO in Release builds for smaller, faster native binaries
if(CMAKE_BUILD_TYPE STREQUAL "Release" AND NOT DOBAR_ENABLE_SANITIZERS)
    check_ipo_supported(RESULT _ipo_supported OUTPUT _ipo_err)
    if(_ipo_supported)
        set(CMAKE_INTERPROCEDURAL_OPTIMIZATION ON)
    endif()
endif()

configure_file(config.h.in "${CMAKE_CURRENT_BINARY_DIR}/dobar_config.hpp" @ONLY)

add_subdirectory(src)
if(UNIX AND NOT APPLE)
    add_subdirectory(misc)
endif()

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

# Cross-platform packaging via CPack (Windows ZIP / NSIS .exe / WiX .msi)
set(CPACK_PACKAGE_NAME "Dobar")
set(CPACK_PACKAGE_VENDOR "Magpiny")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Lightweight cross-platform Music Library and Video Player")
set(CPACK_PACKAGE_HOMEPAGE_URL "https://github.com/Magpiny/dobar")
set(CPACK_PACKAGE_CONTACT "Wanjare Samuel <samuelwanjare@protonmail.com>")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")

# WiX requires a license file with an extension (.txt or .rtf)
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/LICENSE" "${CMAKE_CURRENT_BINARY_DIR}/LICENSE.txt" COPYONLY)
set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_CURRENT_BINARY_DIR}/LICENSE.txt")

set(CPACK_PACKAGE_INSTALL_DIRECTORY "Dobar")
if(WIN32)
    set(CPACK_GENERATOR "ZIP;NSIS;WIX")
    set(CPACK_PACKAGE_EXECUTABLES "dobar" "Dobar")

    set(CPACK_NSIS_DISPLAY_NAME "Dobar Multimedia Player")
    set(CPACK_NSIS_COMPRESSOR "/SOLID lzma")
    set(CPACK_NSIS_ENABLE_UNINSTALL_BEFORE_INSTALL ON)
    set(CPACK_NSIS_INSTALLED_ICON_NAME "bin\\\\dobar.exe")
    set(CPACK_NSIS_CREATE_ICONS_EXTRA
        "CreateShortCut '$DESKTOP\\\\Dobar.lnk' '$INSTDIR\\\\bin\\\\dobar.exe'"
    )
    set(CPACK_NSIS_DELETE_ICONS_EXTRA
        "Delete '$DESKTOP\\\\Dobar.lnk'"
    )

    set(CPACK_WIX_UPGRADE_GUID "8F4E2D1A-9C3B-4A7E-B61F-2E8D5C4A9B01")
    set(CPACK_WIX_PRODUCT_GUID "D2A7C5E8-4B1F-4E9A-8D3C-7A6B5C4D3E2F")

    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src/assets/dobar.ico")
        set(CPACK_NSIS_MUI_ICON "${CMAKE_CURRENT_SOURCE_DIR}/src/assets/dobar.ico")
        set(CPACK_NSIS_MUI_UNIICON "${CMAKE_CURRENT_SOURCE_DIR}/src/assets/dobar.ico")
        set(CPACK_WIX_PRODUCT_ICON "${CMAKE_CURRENT_SOURCE_DIR}/src/assets/dobar.ico")
    endif()
endif()
include(CPack)

feature_summary(WHAT ALL FATAL_ON_MISSING_REQUIRED_PACKAGES)