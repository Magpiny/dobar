// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import QtQuick.Window

import "components"

Rectangle {
    id: root
    color: MdlTheme.canvas

    // "focused" = Elisa Party / Now-Playing Ambient View (Screenshot 1)
    // "library" = Full 3-pane Library Browser (Albums / Artists / Tracks / Search)
    property string viewMode: "focused"
    property string focusedTab: "lyrics"       // "playlist" | "lyrics"
    property string librarySection: "tracks"   // "albums" | "artists" | "tracks"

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
            GradientStop { position: 0.0; color: Qt.alpha(MdlTheme.canvas, Dobar.ambientBackdropUrl.length > 0 ? 0.48 : 0.95) }
            GradientStop { position: 0.5; color: Qt.alpha(MdlTheme.canvas, Dobar.ambientBackdropUrl.length > 0 ? 0.36 : 0.98) }
            GradientStop { position: 1.0; color: Qt.alpha(MdlTheme.canvas, Dobar.ambientBackdropUrl.length > 0 ? 0.62 : 1.0) }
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

                    MdlButton { text: "Open"; compact: true; variant: "secondary"; onClicked: appWindow.openFilePicker() }
                    MdlButton { text: "EQ"; compact: true; variant: "secondary"; active: Dobar.settings.eqPreset !== "Flat"; onClicked: appWindow.openEqualizer() }
                    MdlButton { text: "DAC"; compact: true; variant: "secondary"; onClicked: appWindow.openAudioDevices() }
                    MdlButton { text: "Mini"; compact: true; variant: "ghost"; active: Dobar.miniPlayerOpen; onClicked: Dobar.miniPlayerOpen = !Dobar.miniPlayerOpen }
                    MdlButton { text: I18n.tr("about", I18n.rev); compact: true; variant: "ghost"; onClicked: appWindow.openAbout() }
                    MdlButton { text: I18n.tr("settings", I18n.rev); compact: true; variant: "ghost"; onClicked: appWindow.openSettings() }
                    MdlButton {
                        iconName: "power"
                        tooltipText: "Quit Dobar (Ctrl+Q)"
                        compact: true
                        variant: "ghost"
                        onClicked: {
                            appWindow.persistCurrentGeometry()
                            Dobar.quitApplication()
                        }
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
        // MODE 2: FULL LIBRARY BROWSER (Albums / Artists / Tracks)
        // =====================================================================
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: root.viewMode === "library"
            spacing: 0

            // Left Navigation Rail
            Rectangle {
                Layout.preferredWidth: 196
                Layout.fillHeight: true
                color: MdlTheme.surface

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: MdlTheme.space3
                    spacing: MdlTheme.space1

                    Repeater {
                        model: [
                            { id: "albums", label: "Albums (" + Dobar.totalAlbums + ")" },
                            { id: "artists", label: "Artists (" + Dobar.totalArtists + ")" },
                            { id: "tracks", label: "All Tracks (" + Dobar.totalTracks + ")" }
                        ]
                        delegate: MdlButton {
                            required property var modelData
                            Layout.fillWidth: true
                            text: modelData.label
                            variant: "ghost"
                            active: root.librarySection === modelData.id
                            onClicked: {
                                root.librarySection = modelData.id
                                if (modelData.id === "tracks") {
                                    Dobar.clearLibraryFilters()
                                }
                            }
                        }
                    }

                    Item { Layout.fillHeight: true }
                    Rectangle { Layout.fillWidth: true; height: 1; color: MdlTheme.border }

                    Text {
                        text: Dobar.scanner.scanning
                              ? ("Indexing… " + Dobar.scanner.scannedCount)
                              : (Dobar.totalTracks + " tracks ready")
                        font.pixelSize: 11
                        color: MdlTheme.textMuted
                        Layout.topMargin: MdlTheme.space2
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

                ListView {
                    anchors.fill: parent
                    anchors.margins: MdlTheme.space4
                    visible: root.librarySection === "tracks"
                    clip: true
                    spacing: 2
                    model: Dobar.trackModel

                    delegate: Rectangle {
                        required property int index
                        required property string title
                        required property string artist
                        required property string album
                        required property string durationText
                        required property string audioBadge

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

    // Audio Volume Slider Popup anchored above Speaker button
    QQC2.Popup {
        id: audioVolumePopup
        parent: audioVolBtn
        x: Math.round(audioVolBtn.width / 2 - width / 2)
        y: -height - MdlTheme.space2
        width: 48
        height: 168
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
}
