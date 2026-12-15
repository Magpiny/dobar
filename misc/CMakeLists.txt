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
