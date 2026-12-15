install(FILES org.magpiny.dobar.desktop DESTINATION "${CMAKE_INSTALL_DATADIR}/applications")
install(FILES org.magpiny.dobar.appdata.xml DESTINATION "${CMAKE_INSTALL_DATADIR}/metainfo")

foreach(size 16 22 32 48 64 128 256)
    install(FILES "icons/${size}-apps-dobar.png"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/${size}x${size}/apps"
        RENAME "org.magpiny.dobar.png"
    )
endforeach()

install(FILES dobar-icon.svg
    DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps"
    RENAME "org.magpiny.dobar.svg"
)

# Refresh desktop/icon caches on direct user installs (e.g. --prefix ~/.local);
# skipped during DESTDIR staging (AUR makepkg / AppImage / Flatpak).
install(CODE "
    if(DEFINED ENV{DESTDIR} AND NOT \"\$ENV{DESTDIR}\" STREQUAL \"\")
        return()
    endif()
    set(_icon_dir \"\${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_DATADIR}/icons/hicolor\")
    set(_app_dir  \"\${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_DATADIR}/applications\")
    if(EXISTS \"\${_icon_dir}/index.theme\")
        find_program(_gtk_cache gtk-update-icon-cache)
        if(_gtk_cache)
            execute_process(COMMAND \"\${_gtk_cache}\" -f -t \"\${_icon_dir}\" ERROR_QUIET)
        endif()
    elseif(EXISTS \"\${_icon_dir}/icon-theme.cache\")
        # Stale cache without index.theme hides newly installed ~/.local icons in KDE/GTK
        file(REMOVE \"\${_icon_dir}/icon-theme.cache\")
    endif()
    find_program(_update_desktop update-desktop-database)
    if(_update_desktop)
        execute_process(COMMAND \"\${_update_desktop}\" \"\${_app_dir}\" ERROR_QUIET)
    endif()
    find_program(_kbuildsycoca kbuildsycoca6)
    if(_kbuildsycoca)
        execute_process(COMMAND \"\${_kbuildsycoca}\" ERROR_QUIET)
    endif()
")
