// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Dialogs as Dialogs
import QtQuick.Layouts
import QtQuick.Window

import "components"

Rectangle {
    id: root
    color: MdlTheme.canvas

    // "focused" = Elisa Party / Now-Playing Ambient View (Screenshot 1)
    // "library" = Full 3-pane Library Browser (Elisa Sidebar + Views)
    property string viewMode: "focused"
    property string focusedTab: "lyrics"       // "playlist" | "lyrics"
    property string librarySection: "tracks"   // "recent" | "frequent" | "albums" | "artists" | "tracks" | "files" | "radio" | "genre"
    property bool showOnlineRadio: false
    property var editingStationId: 0

    Shortcut {
        sequence: "Ctrl+K"
        onActivated: {
            root.viewMode = "library"
            searchField.forceActiveFocus()
        }
    }

    // Zero-CPU Pre-Blurred Ambient Album-Art Backdrop (0% CPU, ~4 KB VRAM)
    Image {
        anchors.fill: parent
        visible: root.viewMode === "focused" && Dobar.ambientBackdropUrl.length > 0
        source: Dobar.ambientBackdropUrl
        fillMode: Image.PreserveAspectCrop
        smooth: true
        asynchronous: true
    }

    // Soft atmospheric gradient scrim for crisp readable text on any album art
    Rectangle {
        anchors.fill: parent
        visible: root.viewMode === "focused"
        gradient: Gradient {
            GradientStop { position: 0.0; color: Qt.alpha(MdlTheme.canvas, Dobar.ambientBackdropUrl.length > 0 ? 0.58 : 0.95) }
            GradientStop { position: 0.5; color: Qt.alpha(MdlTheme.canvas, Dobar.ambientBackdropUrl.length > 0 ? 0.50 : 0.98) }
            GradientStop { position: 1.0; color: Qt.alpha(MdlTheme.canvas, Dobar.ambientBackdropUrl.length > 0 ? 0.72 : 1.0) }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // Slim Top Header (Elisa Focused Bar OR Library Search Bar)
        Item {
            Layout.fillWidth: true
            height: 48

            // Focused Mode Header (Matches Elisa Party View)
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: MdlTheme.space4
                anchors.rightMargin: MdlTheme.space4
                visible: root.viewMode === "focused"
                spacing: MdlTheme.space2

                MdlButton {
                    text: I18n.tr("library", I18n.rev)
                    compact: true
                    variant: "ghost"
                    onClicked: root.viewMode = "library"
                }
                MdlButton {
                    text: I18n.tr("open", I18n.rev)
                    compact: true
                    variant: "ghost"
                    onClicked: appWindow.openFilePicker()
                }

                Item { Layout.fillWidth: true }

                // Centered Playlist | Lyrics Toggle Pills (Exact Elisa Placement)
                RowLayout {
                    spacing: MdlTheme.space1
                    MdlButton {
                        text: I18n.tr("playlist", I18n.rev)
                        compact: true
                        variant: "ghost"
                        active: root.focusedTab === "playlist"
                        onClicked: root.focusedTab = "playlist"
                    }
                    MdlButton {
                        text: I18n.tr("lyrics", I18n.rev)
                        compact: true
                        variant: "ghost"
                        active: root.focusedTab === "lyrics"
                        onClicked: root.focusedTab = "lyrics"
                    }
                }

                Item { Layout.fillWidth: true }

                MdlButton {
                    text: "EQ"
                    compact: true
                    variant: "ghost"
                    active: Dobar.settings.eqPreset !== "Flat"
                    onClicked: appWindow.openEqualizer()
                }
                MdlButton {
                    text: "DAC"
                    compact: true
                    variant: "ghost"
                    onClicked: appWindow.openAudioDevices()
                }
                MdlButton {
                    iconName: appWindow.visibility === Window.FullScreen ? "exit-fullscreen" : "fullscreen"
                    tooltipText: appWindow.visibility === Window.FullScreen ? I18n.tr("exit_fullscreen", I18n.rev) : I18n.tr("fullscreen", I18n.rev)
                    compact: true
                    variant: "ghost"
                    onClicked: appWindow.toggleFullscreen()
                }
                MdlButton {
                    id: audioOverflowBtn
                    iconName: "menu"
                    tooltipText: I18n.tr("more_options", I18n.rev)
                    compact: true
                    variant: "ghost"
                    onClicked: audioOverflowMenu.visible ? audioOverflowMenu.close() : audioOverflowMenu.open()
                }
            }

            // Library Browser Header
            Rectangle {
                anchors.fill: parent
                visible: root.viewMode === "library"
                color: MdlTheme.surface

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: MdlTheme.space4
                    anchors.rightMargin: MdlTheme.space4
                    spacing: MdlTheme.space2

                    MdlButton {
                        text: "Now Playing"
                        compact: true
                        variant: "primary"
                        onClicked: root.viewMode = "focused"
                    }
                    MdlButton {
                        text: "Home"
                        compact: true
                        variant: "ghost"
                        onClicked: Dobar.returnToWelcome()
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.maximumWidth: 380
                        height: 30
                        radius: MdlTheme.radiusSm
                        color: MdlTheme.canvas
                        border.width: 1
                        border.color: searchField.activeFocus ? MdlTheme.accent : MdlTheme.border

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: MdlTheme.space3
                            anchors.rightMargin: MdlTheme.space2

                            QQC2.TextField {
                                id: searchField
                                Layout.fillWidth: true
                                placeholderText: "Search tracks, albums, artists… (Ctrl+K)"
                                placeholderTextColor: MdlTheme.textMuted
                                color: MdlTheme.textPrimary
                                font.pixelSize: 13
                                background: Item {}
                                text: Dobar.searchQuery
                                onTextChanged: Dobar.searchQuery = text
                            }

                            MdlButton {
                                visible: searchField.text.length > 0
                                text: "×"
                                compact: true
                                variant: "ghost"
                                onClicked: {
                                    searchField.text = ""
                                    Dobar.clearLibraryFilters()
                                }
                            }
                        }
                    }

                    Item { Layout.fillWidth: true }

                    MdlButton {
                        id: libraryOverflowBtn
                        iconName: "menu"
                        tooltipText: I18n.tr("more_options", I18n.rev)
                        compact: true
                        variant: "ghost"
                        onClicked: libraryOverflowMenu.visible ? libraryOverflowMenu.close() : libraryOverflowMenu.open()
                    }
                }

                Rectangle {
                    anchors.bottom: parent.bottom
                    anchors.left: parent.left
                    anchors.right: parent.right
                    height: 1
                    color: MdlTheme.border
                }
            }
        }

        // =====================================================================
        // MODE 1: ELISA FOCUSED / PARTY AMBIENT STAGE (Left Cover + Right Lyrics/Playlist)
        // =====================================================================
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: MdlTheme.space6
            Layout.rightMargin: MdlTheme.space6
            Layout.topMargin: MdlTheme.space2
            Layout.bottomMargin: MdlTheme.space4
            visible: root.viewMode === "focused"
            spacing: MdlTheme.space6

            // Left Half: Giant Crisp Square Album Art
            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: 1

                readonly property real artSize: Math.min(width - MdlTheme.space4, height - MdlTheme.space4, 540)

                Rectangle {
                    anchors.centerIn: parent
                    width: Math.max(200, parent.artSize)
                    height: width
                    radius: MdlTheme.radiusMd
                    color: Qt.alpha(MdlTheme.surfaceElev, 0.72)
                    border.width: 1
                    border.color: Qt.rgba(1, 1, 1, 0.14)
                    clip: true

                    Image {
                        anchors.fill: parent
                        source: Dobar.coverArtUrl
                        fillMode: Image.PreserveAspectCrop
                        sourceSize: Qt.size(512, 512)
                        smooth: true
                        asynchronous: true
                        visible: Dobar.coverArtUrl.length > 0
                    }

                    ColumnLayout {
                        anchors.centerIn: parent
                        visible: Dobar.coverArtUrl.length === 0
                        spacing: MdlTheme.space2
                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: "♫"
                            font.pixelSize: 88
                            color: Qt.alpha(MdlTheme.accent, 0.65)
                        }
                        MdlButton {
                            Layout.alignment: Qt.AlignHCenter
                            visible: Dobar.title.length === 0
                            text: "Browse Music Library"
                            variant: "primary"
                            onClicked: root.viewMode = "library"
                        }
                    }
                }
            }

            // Right Half: Track Title/Artist + Centered Fading Lyrics OR Translucent Playlist
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: 1
                spacing: MdlTheme.space3

                // Track Title, Artist & Audio Spec Header
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: MdlTheme.space2
                    spacing: 4

                    Text {
                        Layout.fillWidth: true
                        text: Dobar.title.length > 0 ? Dobar.title : "Nothing playing"
                        font.pixelSize: 20
                        font.weight: Font.DemiBold
                        color: "#F7F4EF"
                        elide: Text.ElideRight
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: MdlTheme.space3

                        Text {
                            text: {
                                if (Dobar.artist.length > 0 && Dobar.album.length > 0) {
                                    return Dobar.artist + " — " + Dobar.album
                                }
                                return Dobar.artist.length > 0 ? Dobar.artist : "Select a song from Library or Playlist"
                            }
                            font.pixelSize: 14
                            color: Qt.rgba(0.95, 0.93, 0.90, 0.78)
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }

                        Rectangle {
                            visible: Dobar.audioBadge.length > 0
                            implicitWidth: specLabel.implicitWidth + 14
                            height: 22
                            radius: 11
                            color: Qt.rgba(1, 1, 1, 0.10)
                            border.width: 1
                            border.color: Qt.rgba(1, 1, 1, 0.18)

                            Text {
                                id: specLabel
                                anchors.centerIn: parent
                                text: Dobar.audioBadge
                                font.pixelSize: 10
                                font.family: "monospace"
                                color: "#F7F4EF"
                            }
                        }
                    }
                }

                // Centered Vertically-Fading Lyrics Stage (Default)
                LyricsPanel {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    visible: root.focusedTab === "lyrics"
                    centeredStyle: true
                }

                // Translucent Elisa Playlist Stage
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    visible: root.focusedTab === "playlist"
                    spacing: MdlTheme.space2

                    ListView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: 4
                        model: Dobar.queue
                        QQC2.ScrollBar.vertical: QQC2.ScrollBar { policy: QQC2.ScrollBar.AsNeeded }

                        delegate: Rectangle {
                            required property int index
                            required property string title
                            required property string artist
                            required property string durationText
                            required property bool isCurrent

                            width: ListView.view.width
                            height: 46
                            radius: MdlTheme.radiusSm
                            color: isCurrent
                                   ? Qt.alpha(MdlTheme.accent, 0.22)
                                   : (plHover.hovered ? Qt.rgba(1, 1, 1, 0.08) : Qt.rgba(0, 0, 0, 0.14))
                            border.width: isCurrent ? 1 : 0
                            border.color: Qt.alpha(MdlTheme.accent, 0.55)

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: MdlTheme.space3
                                anchors.rightMargin: MdlTheme.space3
                                spacing: MdlTheme.space3

                                Text {
                                    text: isCurrent ? "▶" : (index + 1).toString()
                                    font.pixelSize: 11
                                    font.family: "monospace"
                                    color: isCurrent ? MdlTheme.accent : Qt.rgba(0.95, 0.93, 0.90, 0.65)
                                    Layout.preferredWidth: 24
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 1
                                    Text {
                                        text: title
                                        font.pixelSize: 13
                                        font.weight: isCurrent ? Font.DemiBold : Font.Normal
                                        color: "#F7F4EF"
                                        elide: Text.ElideRight
                                        Layout.fillWidth: true
                                    }
                                    Text {
                                        visible: artist.length > 0
                                        text: artist
                                        font.pixelSize: 11
                                        color: Qt.rgba(0.95, 0.93, 0.90, 0.68)
                                        elide: Text.ElideRight
                                        Layout.fillWidth: true
                                    }
                                }

                                Text {
                                    text: durationText
                                    font.pixelSize: 12
                                    font.family: "monospace"
                                    color: Qt.rgba(0.95, 0.93, 0.90, 0.72)
                                }
                            }

                            HoverHandler { id: plHover; cursorShape: Qt.PointingHandCursor }
                            TapHandler { onTapped: Dobar.playQueueIndex(index) }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: MdlTheme.space2
                        MdlButton { text: "Save M3U8"; compact: true; variant: "ghost"; onClicked: appWindow.openSavePlaylistPicker() }
                        MdlButton { text: "Clear Queue"; compact: true; variant: "ghost"; onClicked: Dobar.queue.clear() }
                        Item { Layout.fillWidth: true }
                        Text {
                            text: Dobar.queue.count + " tracks in queue"
                            font.pixelSize: 11
                            color: Qt.rgba(0.95, 0.93, 0.90, 0.68)
                        }
                    }
                }
            }
        }

        // =====================================================================
        // MODE 2: FULL LIBRARY BROWSER (Elisa Sidebar + Views)
        // =====================================================================
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: root.viewMode === "library"
            spacing: 0

            // Elisa-Style Left Navigation Sidebar
            Rectangle {
                Layout.preferredWidth: 236
                Layout.fillHeight: true
                color: MdlTheme.surface

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: MdlTheme.space2
                    spacing: 2

                    Flickable {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        contentWidth: width
                        contentHeight: sidebarCol.implicitHeight
                        clip: true
                        boundsBehavior: Flickable.StopAtBounds

                        QQC2.ScrollBar.vertical: QQC2.ScrollBar { policy: QQC2.ScrollBar.AsNeeded }

                        ColumnLayout {
                            id: sidebarCol
                            width: parent.width
                            spacing: 2

                            // Primary Elisa Navigation Items
                            Repeater {
                                model: [
                                    { id: "now_playing", icon: "now-playing", label: "Now Playing" },
                                    { id: "recent",      icon: "recent",      label: "Recently Played" },
                                    { id: "frequent",    icon: "frequent",    label: "Frequently Played" },
                                    { id: "albums",      icon: "albums",      label: "Albums" },
                                    { id: "artists",     icon: "artists",     label: "Artists" },
                                    { id: "tracks",      icon: "tracks",      label: "Tracks" },
                                    { id: "files",       icon: "folder-open", label: "Files" },
                                    { id: "radio",       icon: "radio",       label: "Radio Stations" }
                                ]
                                delegate: Rectangle {
                                    required property var modelData
                                    readonly property bool isSelected: root.librarySection === modelData.id

                                    Layout.fillWidth: true
                                    height: 36
                                    radius: MdlTheme.radiusSm
                                    color: isSelected
                                        ? Qt.alpha(MdlTheme.accent, 0.24)
                                        : (navHover.hovered ? Qt.alpha(MdlTheme.surfaceHover, 0.85) : "transparent")
                                    border.width: isSelected ? 1 : 0
                                    border.color: Qt.alpha(MdlTheme.accent, 0.65)

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: MdlTheme.space3
                                        anchors.rightMargin: MdlTheme.space3
                                        spacing: MdlTheme.space3

                                        MdlIcon {
                                            name: modelData.icon
                                            iconSize: 16
                                            color: isSelected ? MdlTheme.accent : MdlTheme.textMuted
                                        }
                                        Text {
                                            Layout.fillWidth: true
                                            text: modelData.label
                                            font.pixelSize: 13
                                            font.weight: isSelected ? Font.DemiBold : Font.Normal
                                            color: isSelected ? MdlTheme.textPrimary : MdlTheme.textPrimary
                                            elide: Text.ElideRight
                                        }
                                    }

                                    HoverHandler { id: navHover; cursorShape: Qt.PointingHandCursor }
                                    TapHandler {
                                        onTapped: {
                                            if (modelData.id === "now_playing") {
                                                root.viewMode = "focused"
                                                return
                                            }
                                            root.librarySection = modelData.id
                                            if (modelData.id === "recent") {
                                                Dobar.setTrackListMode("recent")
                                            } else if (modelData.id === "frequent") {
                                                Dobar.setTrackListMode("frequent")
                                            } else if (modelData.id === "tracks") {
                                                Dobar.setTrackListMode("all")
                                            } else if (modelData.id === "files") {
                                                Dobar.browseDirectory(Dobar.currentBrowseDir)
                                            }
                                        }
                                    }
                                }
                            }

                            // Genres Section Divider (Elisa Style)
                            RowLayout {
                                Layout.fillWidth: true
                                Layout.topMargin: MdlTheme.space3
                                Layout.bottomMargin: MdlTheme.space1
                                Layout.leftMargin: MdlTheme.space2
                                Layout.rightMargin: MdlTheme.space2
                                spacing: MdlTheme.space2

                                Text {
                                    text: "Genres"
                                    font.pixelSize: 12
                                    font.weight: Font.DemiBold
                                    color: MdlTheme.textMuted
                                }
                                Rectangle {
                                    Layout.fillWidth: true
                                    height: 1
                                    color: MdlTheme.border
                                }
                            }

                            Text {
                                visible: Dobar.genres.length === 0
                                Layout.leftMargin: MdlTheme.space3
                                text: "No genres indexed yet"
                                font.pixelSize: 11
                                color: MdlTheme.textMuted
                            }

                            Repeater {
                                model: Dobar.genres
                                delegate: Rectangle {
                                    required property var modelData
                                    readonly property bool isSelected: root.librarySection === "genre" && Dobar.activeGenre === modelData.name

                                    Layout.fillWidth: true
                                    height: 34
                                    radius: MdlTheme.radiusSm
                                    color: isSelected
                                        ? Qt.alpha(MdlTheme.accent, 0.24)
                                        : (gHover.hovered ? Qt.alpha(MdlTheme.surfaceHover, 0.85) : "transparent")
                                    border.width: isSelected ? 1 : 0
                                    border.color: Qt.alpha(MdlTheme.accent, 0.65)

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: MdlTheme.space3
                                        anchors.rightMargin: MdlTheme.space3
                                        spacing: MdlTheme.space2

                                        MdlIcon {
                                            name: "genre-star"
                                            iconSize: 15
                                            color: isSelected ? MdlTheme.accent : MdlTheme.textMuted
                                        }
                                        Text {
                                            Layout.fillWidth: true
                                            text: modelData.name
                                            font.pixelSize: 12
                                            font.weight: isSelected ? Font.DemiBold : Font.Normal
                                            color: MdlTheme.textPrimary
                                            elide: Text.ElideRight
                                        }
                                        Text {
                                            text: modelData.trackCount.toString()
                                            font.pixelSize: 10
                                            font.family: "monospace"
                                            color: MdlTheme.textMuted
                                        }
                                    }

                                    HoverHandler { id: gHover; cursorShape: Qt.PointingHandCursor }
                                    TapHandler {
                                        onTapped: {
                                            root.librarySection = "genre"
                                            Dobar.filterByGenre(modelData.name)
                                        }
                                    }
                                }
                            }
                        }
                    }

                    Rectangle { Layout.fillWidth: true; height: 1; color: MdlTheme.border }

                    Text {
                        Layout.leftMargin: MdlTheme.space2
                        text: Dobar.scanner.scanning
                              ? ("Indexing… " + Dobar.scanner.scannedCount)
                              : (Dobar.totalTracks + (Dobar.totalTracks === 1 ? " track" : " tracks")
                                 + " · " + Dobar.totalAlbums + (Dobar.totalAlbums === 1 ? " album" : " albums"))
                        font.pixelSize: 11
                        color: MdlTheme.textMuted
                        Layout.topMargin: MdlTheme.space1
                    }
                    MdlButton {
                        Layout.fillWidth: true
                        text: Dobar.scanner.scanning ? "Scanning…" : "Rescan Library"
                        compact: true
                        variant: "secondary"
                        onClicked: Dobar.rescanLibrary()
                    }
                }

                Rectangle {
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    anchors.right: parent.right
                    width: 1
                    color: MdlTheme.border
                }
            }

            // Library Content Area
            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true

                GridView {
                    anchors.fill: parent
                    anchors.margins: MdlTheme.space4
                    visible: root.librarySection === "albums"
                    clip: true
                    cellWidth: 184
                    cellHeight: 228
                    model: Dobar.albumModel

                    delegate: Item {
                        required property string album
                        required property string artist
                        required property int trackCount
                        required property string coverArtUrl

                        width: 172
                        height: 216

                        Rectangle {
                            anchors.fill: parent
                            radius: MdlTheme.radiusMd
                            color: albHover.hovered ? MdlTheme.surfaceElev : MdlTheme.surface
                            border.width: 1
                            border.color: albHover.hovered ? MdlTheme.accent : MdlTheme.border

                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: MdlTheme.space2
                                spacing: MdlTheme.space2

                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 146
                                    radius: MdlTheme.radiusSm
                                    color: MdlTheme.canvas
                                    clip: true

                                    Image {
                                        anchors.fill: parent
                                        source: coverArtUrl
                                        fillMode: Image.PreserveAspectCrop
                                        sourceSize: Qt.size(160, 160)
                                        asynchronous: true
                                        visible: coverArtUrl.length > 0
                                    }
                                    Text {
                                        anchors.centerIn: parent
                                        visible: coverArtUrl.length === 0
                                        text: "♫"
                                        font.pixelSize: 36
                                        color: Qt.alpha(MdlTheme.textMuted, 0.4)
                                    }
                                }
                                Text {
                                    Layout.fillWidth: true
                                    text: album
                                    font.pixelSize: 13
                                    font.weight: Font.DemiBold
                                    color: MdlTheme.textPrimary
                                    elide: Text.ElideRight
                                }
                                Text {
                                    Layout.fillWidth: true
                                    text: artist + " · " + trackCount
                                    font.pixelSize: 11
                                    color: MdlTheme.textMuted
                                    elide: Text.ElideRight
                                }
                            }

                            HoverHandler { id: albHover; cursorShape: Qt.PointingHandCursor }
                            TapHandler {
                                onTapped: {
                                    Dobar.playAlbum(album)
                                    root.viewMode = "focused"
                                }
                            }
                        }
                    }
                }

                ListView {
                    anchors.fill: parent
                    anchors.margins: MdlTheme.space4
                    visible: root.librarySection === "artists"
                    clip: true
                    spacing: MdlTheme.space2
                    model: Dobar.artistModel

                    delegate: Rectangle {
                        required property string artist
                        required property int albumCount
                        required property int trackCount

                        width: ListView.view.width
                        height: 52
                        radius: MdlTheme.radiusSm
                        color: artHover.hovered ? MdlTheme.surfaceElev : MdlTheme.surface
                        border.width: 1
                        border.color: MdlTheme.border

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: MdlTheme.space4
                            anchors.rightMargin: MdlTheme.space4

                            Text {
                                text: artist
                                font.pixelSize: 14
                                font.weight: Font.DemiBold
                                color: MdlTheme.textPrimary
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                            }
                            Text {
                                text: albumCount + " albums · " + trackCount + " tracks"
                                font.pixelSize: 12
                                color: MdlTheme.textMuted
                            }
                            MdlButton {
                                text: "Play"
                                compact: true
                                variant: "primary"
                                onClicked: {
                                    Dobar.playArtist(artist)
                                    root.viewMode = "focused"
                                }
                            }
                        }

                        HoverHandler { id: artHover; cursorShape: Qt.PointingHandCursor }
                        TapHandler {
                            onTapped: {
                                Dobar.filterByArtist(artist)
                                root.librarySection = "tracks"
                            }
                        }
                    }
                }

                // Tracks / Recently Played / Frequently Played / Genre View
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: MdlTheme.space4
                    visible: root.librarySection === "tracks"
                          || root.librarySection === "recent"
                          || root.librarySection === "frequent"
                          || root.librarySection === "genre"
                    spacing: MdlTheme.space2

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: MdlTheme.space3

                        Text {
                            text: root.librarySection === "recent" ? "Recently Played"
                                : root.librarySection === "frequent" ? "Frequently Played"
                                : root.librarySection === "genre" ? ("Genre: " + Dobar.activeGenre)
                                : "All Tracks"
                            font.family: MdlTheme.displayFont
                            font.pixelSize: 16
                            font.weight: Font.Bold
                            color: MdlTheme.textPrimary
                        }
                        Text {
                            text: "(" + Dobar.trackModel.count + ")"
                            font.pixelSize: 12
                            font.family: "monospace"
                            color: MdlTheme.textMuted
                        }
                        Item { Layout.fillWidth: true }
                        MdlButton {
                            visible: Dobar.trackModel.count > 0
                            text: "Play All"
                            compact: true
                            variant: "primary"
                            onClicked: {
                                Dobar.playTrackAt(0)
                                root.viewMode = "focused"
                            }
                        }
                    }

                    Text {
                        visible: Dobar.trackModel.count === 0
                        Layout.topMargin: MdlTheme.space4
                        text: root.librarySection === "recent" || root.librarySection === "frequent"
                              ? "Play some tracks from your library and they will appear here automatically."
                              : "No matching tracks found."
                        font.pixelSize: 13
                        color: MdlTheme.textMuted
                    }

                    ListView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: 2
                        model: Dobar.trackModel

                        QQC2.ScrollBar.vertical: QQC2.ScrollBar { policy: QQC2.ScrollBar.AsNeeded }

                        delegate: Rectangle {
                            required property int index
                            required property string title
                            required property string artist
                            required property string album
                            required property string durationText
                            required property string audioBadge
                            required property int playCount

                            width: ListView.view.width
                            height: 44
                            radius: MdlTheme.radiusSm
                            color: trkHover.hovered ? MdlTheme.surfaceElev : "transparent"

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: MdlTheme.space3
                                anchors.rightMargin: MdlTheme.space3
                                spacing: MdlTheme.space3

                                Text {
                                    text: (index + 1).toString()
                                    font.pixelSize: 12
                                    font.family: "monospace"
                                    color: MdlTheme.textMuted
                                    Layout.preferredWidth: 32
                                }
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 1
                                    Text {
                                        text: title
                                        font.pixelSize: 13
                                        font.weight: Font.Medium
                                        color: MdlTheme.textPrimary
                                        elide: Text.ElideRight
                                        Layout.fillWidth: true
                                    }
                                    Text {
                                        text: artist + " — " + album
                                        font.pixelSize: 11
                                        color: MdlTheme.textMuted
                                        elide: Text.ElideRight
                                        Layout.fillWidth: true
                                    }
                                }
                                Text {
                                    visible: root.librarySection === "frequent" && playCount > 0
                                    text: playCount + "×"
                                    font.pixelSize: 11
                                    font.family: "monospace"
                                    font.weight: Font.Bold
                                    color: MdlTheme.accent
                                }
                                Text {
                                    text: audioBadge
                                    font.pixelSize: 10
                                    font.family: "monospace"
                                    color: MdlTheme.textMuted
                                }
                                Text {
                                    text: durationText
                                    font.pixelSize: 12
                                    font.family: "monospace"
                                    color: MdlTheme.textMuted
                                }
                            }

                            HoverHandler { id: trkHover; cursorShape: Qt.PointingHandCursor }
                            TapHandler {
                                onTapped: {
                                    Dobar.playTrackAt(index)
                                    root.viewMode = "focused"
                                }
                            }
                        }
                    }
                }

                // Files Browser View (Music Folders, Home, External USB/HDD Drives)
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: MdlTheme.space4
                    visible: root.librarySection === "files"
                    spacing: MdlTheme.space3

                    // Quick Root Chips (Music / Home / External Drives)
                    Flow {
                        Layout.fillWidth: true
                        spacing: MdlTheme.space2

                        Repeater {
                            model: Dobar.fileRoots
                            delegate: MdlButton {
                                required property var modelData
                                text: modelData.label
                                iconName: modelData.kind === "drive" ? "drive" : "folder-open"
                                iconSize: 14
                                compact: true
                                variant: "secondary"
                                active: Dobar.currentBrowseDir === modelData.path
                                onClicked: Dobar.browseDirectory(modelData.path)
                            }
                        }
                    }

                    // Breadcrumb + Up + Play Folder bar
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: MdlTheme.space2

                        MdlButton {
                            text: "↑ Up"
                            compact: true
                            variant: "secondary"
                            onClicked: Dobar.browseParentDirectory()
                        }
                        Text {
                            Layout.fillWidth: true
                            text: Dobar.currentBrowseDir
                            font.pixelSize: 12
                            font.family: "monospace"
                            color: MdlTheme.textMuted
                            elide: Text.ElideMiddle
                        }
                        MdlButton {
                            text: "Play Folder"
                            iconName: "play"
                            iconSize: 14
                            compact: true
                            variant: "primary"
                            onClicked: {
                                Dobar.playFolder(Dobar.currentBrowseDir)
                                root.viewMode = "focused"
                            }
                        }
                    }

                    ListView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: 2
                        model: Dobar.fileEntries

                        QQC2.ScrollBar.vertical: QQC2.ScrollBar { policy: QQC2.ScrollBar.AsNeeded }

                        delegate: Rectangle {
                            required property var modelData

                            width: ListView.view.width
                            height: 40
                            radius: MdlTheme.radiusSm
                            color: fHover.hovered ? MdlTheme.surfaceElev : "transparent"

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: MdlTheme.space3
                                anchors.rightMargin: MdlTheme.space3
                                spacing: MdlTheme.space3

                                MdlIcon {
                                    name: modelData.isDir ? "folder-open" : (modelData.isVideo ? "play" : "tracks")
                                    iconSize: 16
                                    color: modelData.isDir ? MdlTheme.accent : MdlTheme.textMuted
                                }
                                Text {
                                    Layout.fillWidth: true
                                    text: modelData.name
                                    font.pixelSize: 13
                                    font.weight: modelData.isDir ? Font.Medium : Font.Normal
                                    color: MdlTheme.textPrimary
                                    elide: Text.ElideRight
                                }
                                Text {
                                    text: modelData.sizeText
                                    font.pixelSize: 11
                                    font.family: "monospace"
                                    color: MdlTheme.textMuted
                                }
                            }

                            HoverHandler { id: fHover; cursorShape: Qt.PointingHandCursor }
                            TapHandler {
                                onTapped: {
                                    if (modelData.isDir) {
                                        Dobar.browseDirectory(modelData.path)
                                    } else {
                                        Dobar.openUserInput(modelData.path)
                                        if (modelData.isAudio) {
                                            root.viewMode = "focused"
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                // Radio Stations View (Saved Stations + Import + Live Radio Browser Search)
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: MdlTheme.space4
                    visible: root.librarySection === "radio"
                    spacing: MdlTheme.space3

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: MdlTheme.space2

                        Text {
                            text: "Radio Stations"
                            font.family: MdlTheme.displayFont
                            font.pixelSize: 16
                            font.weight: Font.Bold
                            color: MdlTheme.textPrimary
                        }
                        Item { Layout.fillWidth: true }
                        MdlButton {
                            text: "+ Add Station"
                            compact: true
                            variant: "primary"
                            onClicked: {
                                root.editingStationId = 0
                                radioNameField.text = ""
                                radioUrlField.text = ""
                                radioGenreField.text = ""
                                radioEditorDialog.open()
                            }
                        }
                        MdlButton {
                            text: "Import (.pls/.m3u/.xspf)"
                            compact: true
                            variant: "secondary"
                            onClicked: radioImportDialog.open()
                        }
                        MdlButton {
                            text: root.showOnlineRadio ? "Hide Online Search" : "Discover Online"
                            compact: true
                            variant: "secondary"
                            active: root.showOnlineRadio
                            onClicked: root.showOnlineRadio = !root.showOnlineRadio
                        }
                    }

                    // Optional Live Radio Browser Search Panel
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: root.showOnlineRadio ? 220 : 0
                        visible: root.showOnlineRadio
                        radius: MdlTheme.radiusMd
                        color: Qt.alpha(MdlTheme.surface, 0.9)
                        border.width: 1
                        border.color: Qt.alpha(MdlTheme.accent, 0.4)

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: MdlTheme.space3
                            spacing: MdlTheme.space2

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: MdlTheme.space2

                                QQC2.TextField {
                                    id: onlineRadioField
                                    Layout.fillWidth: true
                                    placeholderText: "Search thousands of stations (e.g. Jazz, Reggae, BBC, Kenya, Lo-Fi)…"
                                    color: MdlTheme.textPrimary
                                    placeholderTextColor: MdlTheme.textMuted
                                    background: Rectangle {
                                        radius: MdlTheme.radiusSm
                                        color: MdlTheme.canvas
                                        border.width: 1
                                        border.color: onlineRadioField.activeFocus ? MdlTheme.accent : MdlTheme.border
                                    }
                                    onAccepted: Dobar.searchOnlineRadio(text)
                                }
                                MdlButton {
                                    text: Dobar.radioSearching ? "Searching…" : "Search"
                                    compact: true
                                    variant: "primary"
                                    onClicked: Dobar.searchOnlineRadio(onlineRadioField.text)
                                }
                            }

                            ListView {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                clip: true
                                spacing: 2
                                model: Dobar.onlineRadioResults

                                QQC2.ScrollBar.vertical: QQC2.ScrollBar { policy: QQC2.ScrollBar.AsNeeded }

                                delegate: Rectangle {
                                    required property var modelData
                                    width: ListView.view.width
                                    height: 40
                                    radius: MdlTheme.radiusSm
                                    color: orHover.hovered ? MdlTheme.surfaceElev : "transparent"

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: MdlTheme.space2
                                        anchors.rightMargin: MdlTheme.space2
                                        spacing: MdlTheme.space2

                                        ColumnLayout {
                                            Layout.fillWidth: true
                                            spacing: 0
                                            Text {
                                                text: modelData.name
                                                font.pixelSize: 12
                                                font.weight: Font.Medium
                                                color: MdlTheme.textPrimary
                                                elide: Text.ElideRight
                                                Layout.fillWidth: true
                                            }
                                            Text {
                                                text: [modelData.country, modelData.genre, modelData.bitrate > 0 ? (modelData.bitrate + " kbps") : ""].filter(s => s.length > 0).join(" · ")
                                                font.pixelSize: 10
                                                color: MdlTheme.textMuted
                                                elide: Text.ElideRight
                                                Layout.fillWidth: true
                                            }
                                        }
                                        MdlButton {
                                            text: "Play"
                                            compact: true
                                            variant: "primary"
                                            onClicked: {
                                                Dobar.playRadioStation(modelData.url, modelData.name, modelData.logoUrl)
                                                root.viewMode = "focused"
                                            }
                                        }
                                        MdlButton {
                                            text: "Save"
                                            compact: true
                                            variant: "secondary"
                                            onClicked: Dobar.addRadioStation(modelData.name, modelData.url, modelData.genre, modelData.country, modelData.logoUrl)
                                        }
                                    }
                                    HoverHandler { id: orHover }
                                }
                            }
                        }
                    }

                    Text {
                        visible: Dobar.radioStations.length === 0
                        Layout.topMargin: MdlTheme.space3
                        text: "No saved radio stations yet. Click '+ Add Station', import a .pls/.m3u/.xspf file, or click 'Discover Online'."
                        font.pixelSize: 13
                        color: MdlTheme.textMuted
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }

                    ListView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: MdlTheme.space2
                        model: Dobar.radioStations

                        QQC2.ScrollBar.vertical: QQC2.ScrollBar { policy: QQC2.ScrollBar.AsNeeded }

                        delegate: Rectangle {
                            required property var modelData
                            width: ListView.view.width
                            height: 54
                            radius: MdlTheme.radiusSm
                            color: rsHover.hovered ? MdlTheme.surfaceElev : MdlTheme.surface
                            border.width: 1
                            border.color: MdlTheme.border

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: MdlTheme.space3
                                anchors.rightMargin: MdlTheme.space3
                                spacing: MdlTheme.space3

                                Rectangle {
                                    width: 34
                                    height: 34
                                    radius: MdlTheme.radiusSm
                                    color: MdlTheme.canvas
                                    clip: true

                                    Image {
                                        id: stLogo
                                        anchors.fill: parent
                                        anchors.margins: 3
                                        source: modelData.logoUrl
                                        fillMode: Image.PreserveAspectFit
                                        asynchronous: true
                                        visible: status === Image.Ready
                                    }
                                    MdlIcon {
                                        anchors.centerIn: parent
                                        visible: stLogo.status !== Image.Ready
                                        name: "radio"
                                        iconSize: 18
                                        color: MdlTheme.accent
                                    }
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 1
                                    Text {
                                        text: modelData.name
                                        font.pixelSize: 13
                                        font.weight: Font.DemiBold
                                        color: MdlTheme.textPrimary
                                        elide: Text.ElideRight
                                        Layout.fillWidth: true
                                    }
                                    Text {
                                        text: modelData.genre.length > 0 ? (modelData.genre + " · " + modelData.url) : modelData.url
                                        font.pixelSize: 11
                                        color: MdlTheme.textMuted
                                        elide: Text.ElideRight
                                        Layout.fillWidth: true
                                    }
                                }

                                MdlButton {
                                    text: "Play"
                                    compact: true
                                    variant: "primary"
                                    onClicked: {
                                        Dobar.playRadioStation(modelData.url, modelData.name, modelData.logoUrl)
                                        root.viewMode = "focused"
                                    }
                                }
                                MdlButton {
                                    text: "Edit"
                                    compact: true
                                    variant: "ghost"
                                    onClicked: {
                                        root.editingStationId = modelData.id
                                        radioNameField.text = modelData.name
                                        radioUrlField.text = modelData.url
                                        radioGenreField.text = modelData.genre
                                        radioEditorDialog.open()
                                    }
                                }
                                MdlButton {
                                    text: "Delete"
                                    compact: true
                                    variant: "ghost"
                                    onClicked: Dobar.deleteRadioStation(modelData.id)
                                }
                            }

                            HoverHandler { id: rsHover; cursorShape: Qt.PointingHandCursor }
                        }
                    }

                    Dialogs.FileDialog {
                        id: radioImportDialog
                        title: "Import Radio Playlist"
                        nameFilters: ["Playlists (*.pls *.m3u *.m3u8 *.xspf)", "All Files (*)"]
                        onAccepted: Dobar.importRadioPlaylist(selectedFile)
                    }

                    QQC2.Popup {
                        id: radioEditorDialog
                        parent: QQC2.Overlay.overlay
                        anchors.centerIn: parent
                        width: 420
                        padding: MdlTheme.space4
                        modal: true

                        background: Rectangle {
                            radius: MdlTheme.radiusLg
                            color: Qt.alpha(MdlTheme.surfaceElev, 0.92)
                            border.width: 1
                            border.color: Qt.alpha(MdlTheme.accent, 0.45)
                        }

                        contentItem: ColumnLayout {
                            spacing: MdlTheme.space3

                            Text {
                                text: root.editingStationId > 0 ? "Edit Radio Station" : "Add Radio Station"
                                font.family: MdlTheme.displayFont
                                font.pixelSize: 15
                                font.weight: Font.Bold
                                color: MdlTheme.textPrimary
                            }

                            QQC2.TextField {
                                id: radioNameField
                                Layout.fillWidth: true
                                placeholderText: "Station Name (e.g. Smooth Jazz FM)"
                                color: MdlTheme.textPrimary
                                placeholderTextColor: MdlTheme.textMuted
                            }
                            QQC2.TextField {
                                id: radioUrlField
                                Layout.fillWidth: true
                                placeholderText: "Stream URL (https://..., http://..., rtsp://...)"
                                color: MdlTheme.textPrimary
                                placeholderTextColor: MdlTheme.textMuted
                            }
                            QQC2.TextField {
                                id: radioGenreField
                                Layout.fillWidth: true
                                placeholderText: "Genre (optional, e.g. Reggae, News, Lo-Fi)"
                                color: MdlTheme.textPrimary
                                placeholderTextColor: MdlTheme.textMuted
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                Item { Layout.fillWidth: true }
                                MdlButton {
                                    text: "Cancel"
                                    compact: true
                                    variant: "ghost"
                                    onClicked: radioEditorDialog.close()
                                }
                                MdlButton {
                                    text: "Save"
                                    compact: true
                                    variant: "primary"
                                    onClicked: {
                                        let ok = false
                                        if (root.editingStationId > 0) {
                                            ok = Dobar.updateRadioStation(root.editingStationId, radioNameField.text, radioUrlField.text, radioGenreField.text)
                                        } else {
                                            ok = Dobar.addRadioStation(radioNameField.text, radioUrlField.text, radioGenreField.text)
                                        }
                                        if (ok) {
                                            radioEditorDialog.close()
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        // =====================================================================
        // SLEEK SINGLE-ROW ELISA BOTTOM TRANSPORT BAR (~50px)
        // =====================================================================
        Rectangle {
            Layout.fillWidth: true
            height: 52
            color: root.viewMode === "focused"
                   ? Qt.alpha(MdlTheme.surfaceElev, 0.78)
                   : MdlTheme.surfaceElev

            Rectangle {
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.right
                height: 1
                color: root.viewMode === "focused" ? Qt.rgba(1, 1, 1, 0.10) : MdlTheme.border
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: MdlTheme.space3
                anchors.rightMargin: MdlTheme.space3
                spacing: 4

                // Toggle between Focused Now Playing and Library Browser
                MdlButton {
                    iconName: root.viewMode === "focused" ? "chevron-up" : "chevron-down"
                    tooltipText: root.viewMode === "focused" ? I18n.tr("open_music_library", I18n.rev) : I18n.tr("now_playing", I18n.rev)
                    compact: true
                    variant: "ghost"
                    onClicked: root.viewMode = (root.viewMode === "focused" ? "library" : "focused")
                }

                MdlButton {
                    iconName: "prev"
                    tooltipText: I18n.tr("previous", I18n.rev)
                    compact: true
                    variant: "ghost"
                    onClicked: Dobar.previousTrack()
                }
                MdlButton {
                    iconName: Dobar.playing ? "pause" : "play"
                    tooltipText: Dobar.playing ? I18n.tr("pause", I18n.rev) : I18n.tr("play", I18n.rev)
                    compact: true
                    variant: "primary"
                    onClicked: Dobar.togglePlayPause()
                }
                MdlButton {
                    iconName: "stop"
                    tooltipText: I18n.tr("stop", I18n.rev)
                    compact: true
                    variant: "ghost"
                    onClicked: Dobar.stop()
                }
                MdlButton {
                    iconName: "next"
                    tooltipText: I18n.tr("next", I18n.rev)
                    compact: true
                    variant: "ghost"
                    onClicked: Dobar.nextTrack()
                }

                // Elapsed time (1 Hz)
                Text {
                    text: Dobar.positionText
                    font.pixelSize: 12
                    font.family: "monospace"
                    color: MdlTheme.textPrimary
                    Layout.leftMargin: MdlTheme.space2
                }

                // Full-width sleek seek bar on the same row (exact Elisa layout!)
                MdlSeekSlider {
                    id: musicSlider
                    Layout.fillWidth: true
                    from: 0
                    to: Math.max(1, Dobar.durationMs)
                    enabled: Dobar.durationMs > 0 || Dobar.seekable
                    onMoved: Dobar.seekMs(Math.round(value))

                    Binding {
                        target: musicSlider
                        property: "value"
                        value: Dobar.positionMs
                        when: !musicSlider.pressed
                    }
                }

                // Total duration
                Text {
                    text: Dobar.durationText
                    font.pixelSize: 12
                    font.family: "monospace"
                    color: MdlTheme.textMuted
                    Layout.rightMargin: MdlTheme.space2
                }

                // Speaker Volume Button (opens vertical Volume Slider Popup + wheel support)
                MdlButton {
                    id: audioVolBtn
                    iconName: Dobar.muted || Dobar.volume <= 0.01 ? "volume-muted" : "volume"
                    tooltipText: Dobar.muted
                                 ? (I18n.tr("volume", I18n.rev) + " (" + I18n.tr("muted", I18n.rev) + ")")
                                 : (I18n.tr("volume", I18n.rev) + " (" + Math.round(Dobar.volume * 100) + "%)")
                    compact: true
                    variant: "ghost"
                    onClicked: audioVolumePopup.visible ? audioVolumePopup.close() : audioVolumePopup.open()

                    WheelHandler {
                        invertible: false
                        onWheel: (event) => {
                            const delta = event.angleDelta.y > 0 ? 0.05 : -0.05
                            Dobar.volume = Math.max(0.0, Math.min(1.0, Dobar.volume + delta))
                        }
                    }
                }

                // Audio Playback Speed Button (opens − / Reset / + Speed Popup)
                MdlButton {
                    id: audioSpeedBtn
                    iconName: "speed"
                    tooltipText: I18n.tr("speed", I18n.rev) + " (" + Dobar.playbackRate.toFixed(2) + "×)"
                    compact: true
                    variant: "ghost"
                    active: Math.abs(Dobar.playbackRate - 1.0) > 0.01
                    onClicked: audioSpeedPopup.visible ? audioSpeedPopup.close() : audioSpeedPopup.open()
                }

                MdlButton {
                    iconName: "shuffle"
                    tooltipText: I18n.tr("shuffle", I18n.rev)
                    compact: true
                    variant: "ghost"
                    active: Dobar.queue.shuffle
                    onClicked: Dobar.queue.shuffle = !Dobar.queue.shuffle
                }
                MdlButton {
                    iconName: Dobar.queue.repeatMode === 1 ? "repeat-one" : "repeat"
                    tooltipText: I18n.tr("repeat", I18n.rev)
                    compact: true
                    variant: "ghost"
                    active: Dobar.queue.repeatMode !== 0
                    onClicked: Dobar.queue.cycleRepeatMode()
                }
                MdlButton {
                    iconName: "mini"
                    tooltipText: I18n.tr("mini_player", I18n.rev) + " (Ctrl+H)"
                    compact: true
                    variant: "ghost"
                    active: Dobar.miniPlayerOpen
                    onClicked: Dobar.miniPlayerOpen = !Dobar.miniPlayerOpen
                }
            }
        }
    }

    // Audio Volume Slider Popup anchored flush above Speaker button (never overlaps lyrics or sync pill)
    QQC2.Popup {
        id: audioVolumePopup
        parent: audioVolBtn
        x: Math.round(audioVolBtn.width - width)
        y: -height - MdlTheme.space2
        width: 48
        height: 156
        padding: MdlTheme.space2

        background: Rectangle {
            radius: MdlTheme.radiusMd
            color: Qt.alpha(MdlTheme.surfaceElev, 0.86)
            border.width: 1
            border.color: MdlTheme.border
        }

        contentItem: ColumnLayout {
            spacing: 4
            Text {
                Layout.alignment: Qt.AlignHCenter
                text: Math.round(Dobar.volume * 100) + "%"
                font.pixelSize: 10
                font.family: "monospace"
                color: MdlTheme.textMuted
            }
            QQC2.Slider {
                Layout.alignment: Qt.AlignHCenter
                Layout.fillHeight: true
                orientation: Qt.Vertical
                from: 0.0
                to: 1.0
                value: Dobar.volume
                onMoved: Dobar.volume = value
            }
            MdlButton {
                Layout.alignment: Qt.AlignHCenter
                iconName: Dobar.muted ? "volume-muted" : "volume"
                tooltipText: Dobar.muted ? I18n.tr("volume", I18n.rev) : I18n.tr("muted", I18n.rev)
                compact: true
                variant: "ghost"
                onClicked: Dobar.muted = !Dobar.muted
            }
        }
    }

    // Audio Playback Speed Popup anchored above Speed button
    QQC2.Popup {
        id: audioSpeedPopup
        parent: audioSpeedBtn
        x: Math.round(audioSpeedBtn.width / 2 - width / 2)
        y: -height - MdlTheme.space2
        width: 216
        padding: MdlTheme.space2

        background: Rectangle {
            radius: MdlTheme.radiusMd
            color: Qt.alpha(MdlTheme.surfaceElev, 0.86)
            border.width: 1
            border.color: MdlTheme.border
        }

        contentItem: RowLayout {
            spacing: 4
            MdlButton {
                text: "−"
                tooltipText: "Slower ([)"
                compact: true
                variant: "secondary"
                onClicked: Dobar.playbackRate = Math.max(0.2, Math.round((Dobar.playbackRate - 0.1) * 10) / 10)
            }
            MdlButton {
                Layout.fillWidth: true
                text: Dobar.playbackRate.toFixed(1) + "×"
                tooltipText: "Reset Speed to 1.0×"
                compact: true
                variant: "ghost"
                active: Math.abs(Dobar.playbackRate - 1.0) > 0.01
                onClicked: Dobar.playbackRate = 1.0
            }
            MdlButton {
                text: "+"
                tooltipText: "Faster (])"
                compact: true
                variant: "secondary"
                onClicked: Dobar.playbackRate = Math.min(4.0, Math.round((Dobar.playbackRate + 0.1) * 10) / 10)
            }
        }
    }

    // Audio Header Overflow Menu (tucks Settings, About, Stream URL, Shortcuts, Quit cleanly)
    QQC2.Popup {
        id: audioOverflowMenu
        parent: audioOverflowBtn
        x: -width + audioOverflowBtn.width
        y: audioOverflowBtn.height + 6
        width: 216
        padding: MdlTheme.space2

        background: Rectangle {
            radius: MdlTheme.radiusMd
            color: Qt.alpha(MdlTheme.surfaceElev, 0.86)
            border.width: 1
            border.color: MdlTheme.border
        }

        contentItem: ColumnLayout {
            spacing: 2
            MdlButton {
                Layout.fillWidth: true
                text: I18n.tr("stream_url", I18n.rev) + "…"
                compact: true
                variant: "ghost"
                onClicked: { audioOverflowMenu.close(); appWindow.openStreamDialog() }
            }
            MdlButton {
                Layout.fillWidth: true
                text: I18n.tr("settings", I18n.rev) + "…"
                compact: true
                variant: "ghost"
                onClicked: { audioOverflowMenu.close(); appWindow.openSettings() }
            }
            MdlButton {
                Layout.fillWidth: true
                text: I18n.tr("shortcuts", I18n.rev) + "…"
                compact: true
                variant: "ghost"
                onClicked: { audioOverflowMenu.close(); appWindow.openShortcuts() }
            }
            MdlButton {
                Layout.fillWidth: true
                text: I18n.tr("about_dobar", I18n.rev)
                compact: true
                variant: "ghost"
                onClicked: { audioOverflowMenu.close(); appWindow.openAbout() }
            }
            Rectangle { Layout.fillWidth: true; height: 1; color: MdlTheme.border }
            MdlButton {
                Layout.fillWidth: true
                text: "Quit Dobar (Ctrl+Q)"
                iconName: "power"
                iconSize: 15
                compact: true
                variant: "ghost"
                onClicked: {
                    audioOverflowMenu.close()
                    appWindow.persistCurrentGeometry()
                    Dobar.quitApplication()
                }
            }
        }
    }

    // Minimalist Library Header Overflow Menu (Open, EQ, DAC, Mini, Stream URL, Settings, About, Quit)
    QQC2.Popup {
        id: libraryOverflowMenu
        parent: libraryOverflowBtn
        x: -width + libraryOverflowBtn.width
        y: libraryOverflowBtn.height + 6
        width: 220
        padding: MdlTheme.space2

        background: Rectangle {
            radius: MdlTheme.radiusMd
            color: Qt.alpha(MdlTheme.surfaceElev, 0.92)
            border.width: 1
            border.color: MdlTheme.border
        }

        contentItem: ColumnLayout {
            spacing: 2
            MdlButton {
                Layout.fillWidth: true
                text: I18n.tr("open", I18n.rev) + " File…"
                compact: true
                variant: "ghost"
                onClicked: { libraryOverflowMenu.close(); appWindow.openFilePicker() }
            }
            MdlButton {
                Layout.fillWidth: true
                text: I18n.tr("stream_url", I18n.rev) + "…"
                compact: true
                variant: "ghost"
                onClicked: { libraryOverflowMenu.close(); appWindow.openStreamDialog() }
            }
            Rectangle { Layout.fillWidth: true; height: 1; color: MdlTheme.border }
            MdlButton {
                Layout.fillWidth: true
                text: "Equalizer (EQ)"
                compact: true
                variant: "ghost"
                active: Dobar.settings.eqPreset !== "Flat"
                onClicked: { libraryOverflowMenu.close(); appWindow.openEqualizer() }
            }
            MdlButton {
                Layout.fillWidth: true
                text: "Audio Output (DAC)"
                compact: true
                variant: "ghost"
                onClicked: { libraryOverflowMenu.close(); appWindow.openAudioDevices() }
            }
            MdlButton {
                Layout.fillWidth: true
                text: "MiniDobar (Ctrl+H)"
                compact: true
                variant: "ghost"
                active: Dobar.miniPlayerOpen
                onClicked: { libraryOverflowMenu.close(); Dobar.miniPlayerOpen = !Dobar.miniPlayerOpen }
            }
            Rectangle { Layout.fillWidth: true; height: 1; color: MdlTheme.border }
            MdlButton {
                Layout.fillWidth: true
                text: I18n.tr("settings", I18n.rev) + "…"
                compact: true
                variant: "ghost"
                onClicked: { libraryOverflowMenu.close(); appWindow.openSettings() }
            }
            MdlButton {
                Layout.fillWidth: true
                text: I18n.tr("shortcuts", I18n.rev) + "…"
                compact: true
                variant: "ghost"
                onClicked: { libraryOverflowMenu.close(); appWindow.openShortcuts() }
            }
            MdlButton {
                Layout.fillWidth: true
                text: I18n.tr("about_dobar", I18n.rev)
                compact: true
                variant: "ghost"
                onClicked: { libraryOverflowMenu.close(); appWindow.openAbout() }
            }
            Rectangle { Layout.fillWidth: true; height: 1; color: MdlTheme.border }
            MdlButton {
                Layout.fillWidth: true
                text: "Quit Dobar (Ctrl+Q)"
                iconName: "power"
                iconSize: 15
                compact: true
                variant: "ghost"
                onClicked: {
                    libraryOverflowMenu.close()
                    appWindow.persistCurrentGeometry()
                    Dobar.quitApplication()
                }
            }
        }
    }
}
