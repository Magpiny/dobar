# /////////////////////////////////////////////////////////////////////////////
# Name:        src/CMakeLists.txt
# Purpose:     Dobar core library and pure-Qt6 QML executable targets
# Author:      Wanjare S<samuelwanjare@protonmail.com>
# Created:     2026-12-15
# Copyright:   (c) 2026 Magpiny. All rights reserved.
# Licence:     GPL-3.0-or-later
# /////////////////////////////////////////////////////////////////////////////

add_library(dobar_core STATIC
    core/app_info.hpp
    core/format_utils.hpp
    core/jthread_compat.hpp
    core/i18n_manager.hpp
    core/i18n_manager.cpp
    core/string_pool.hpp
    core/media_url_validator.hpp
    core/media_url_validator.cpp
    core/media_classifier.hpp
    core/media_classifier.cpp
    core/settings_store.hpp
    core/settings_store.cpp
    media/i_playback_engine.hpp
    media/mpv_engine.hpp
    media/mpv_engine.cpp
    media/mpv_video_item.hpp
    media/mpv_video_item.cpp
    media/mpv_sw_video_item.hpp
    media/mpv_sw_video_item.cpp
    media/play_queue_model.hpp
    media/play_queue_model.cpp
    media/playlist_io.hpp
    media/playlist_io.cpp
    media/audio_device_manager.hpp
    media/audio_device_manager.cpp
    media/lyrics_engine.hpp
    media/lyrics_engine.cpp
    library/library_database.hpp
    library/library_database.cpp
    library/library_scanner.hpp
    library/library_scanner.cpp
    library/library_models.hpp
    library/library_models.cpp
    platform/i_media_session.hpp
    platform/mpris2_session.hpp
    platform/mpris2_session.cpp
    platform/sleep_inhibitor.hpp
    platform/sleep_inhibitor.cpp
    platform/tray_controller.hpp
    platform/tray_controller.cpp
    ui/mdl_theme.hpp
    ui/mdl_theme.cpp
    ui/app_controller.hpp
    ui/app_controller.cpp
)

target_include_directories(dobar_core PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_BINARY_DIR}"
)

target_link_libraries(dobar_core
    PUBLIC
        Qt6::Core
        Qt6::Gui
        Qt6::Network
        Qt6::OpenGL
        Qt6::Qml
        Qt6::Quick
        Qt6::QuickControls2
        ${DOBAR_SQLITE3_TARGET}
        dobar_compiler_flags
)

if(NOT DOBAR_HAS_MPV)
    target_sources(dobar_core PRIVATE
        media/qt_multimedia_engine.hpp
        media/qt_multimedia_engine.cpp
    )
    target_link_libraries(dobar_core PUBLIC Qt6::Multimedia)
endif()

if(TARGET PkgConfig::TAGLIB)
    target_link_libraries(dobar_core PUBLIC PkgConfig::TAGLIB)
else()
    target_link_libraries(dobar_core PUBLIC TagLib::tag)
endif()

if(DOBAR_HAS_MPV)
    if(TARGET PkgConfig::MPV)
        target_link_libraries(dobar_core PUBLIC PkgConfig::MPV)
    elseif(TARGET MPV::mpv)
        target_link_libraries(dobar_core PUBLIC MPV::mpv)
    elseif(MPV_INCLUDE_DIR AND MPV_LIBRARY)
        target_include_directories(dobar_core PUBLIC "${MPV_INCLUDE_DIR}")
        target_link_libraries(dobar_core PUBLIC "${MPV_LIBRARY}")
    endif()
endif()

if(UNIX AND NOT APPLE)
    target_link_libraries(dobar_core PUBLIC Qt6::DBus)
elseif(APPLE)
    target_link_libraries(dobar_core PUBLIC "-framework IOKit" "-framework CoreFoundation")
endif()

qt_add_executable(dobar
    main.cpp
)

if(WIN32 AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/assets/dobar.ico")
    target_sources(dobar PRIVATE dobar.rc)
endif()

if(APPLE AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/assets/dobar.icns")
    set(DOBAR_MACOS_ICON "${CMAKE_CURRENT_SOURCE_DIR}/assets/dobar.icns")
    set_source_files_properties("${DOBAR_MACOS_ICON}" PROPERTIES
        MACOSX_PACKAGE_LOCATION "Resources"
    )
    target_sources(dobar PRIVATE "${DOBAR_MACOS_ICON}")
    set_target_properties(dobar PROPERTIES
        MACOSX_BUNDLE_ICON_FILE "dobar.icns"
        MACOSX_BUNDLE_BUNDLE_NAME "Dobar"
        MACOSX_BUNDLE_GUI_IDENTIFIER "org.magpiny.dobar"
    )
endif()

qt_add_resources(dobar "dobar_assets"
    PREFIX "/"
    FILES
        assets/dobar-icon.png
        assets/dobar-logo.png
)

set(DOBAR_QML_FILES
    qml/Main.qml
    qml/WelcomeShell.qml
    qml/MusicShell.qml
    qml/VideoShell.qml
    qml/MiniPlayerWindow.qml
    qml/components/AboutDialog.qml
    qml/components/ErrorDialog.qml
    qml/components/MdlButton.qml
    qml/components/MdlIcon.qml
    qml/components/MdlSeekSlider.qml
    qml/components/EqualizerPopup.qml
    qml/components/AudioDevicePopup.qml
    qml/components/LyricsPanel.qml
    qml/components/SettingsDialog.qml
    qml/components/ShortcutsDialog.qml
)
if(NOT DOBAR_HAS_MPV)
    list(APPEND DOBAR_QML_FILES qml/QtVideoSurface.qml)
endif()

qt_add_qml_module(dobar
    URI org.magpiny.dobar
    VERSION 1.0
    QML_FILES ${DOBAR_QML_FILES}
)

target_link_libraries(dobar PRIVATE dobar_core)

set_target_properties(dobar PROPERTIES
    WIN32_EXECUTABLE TRUE
    MACOSX_BUNDLE TRUE
)

install(TARGETS dobar
    BUNDLE DESTINATION .
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
)

if(WIN32)
    set_property(INSTALL "${CMAKE_INSTALL_BINDIR}/$<TARGET_FILE_NAME:dobar>"
        PROPERTY CPACK_DESKTOP_SHORTCUTS "Dobar"
    )
endif()