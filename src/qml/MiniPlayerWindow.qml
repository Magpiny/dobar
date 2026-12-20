// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Dialogs as Dialogs
import QtQuick.Layouts
import QtQuick.Window

import "components"

Window {
    id: miniWin

    width: 472
    height: 136
    minimumWidth: 420
    minimumHeight: 128
    maximumWidth: 560
    maximumHeight: 160
    flags: Qt.Window | Qt.WindowStaysOnTopHint
    color: MdlTheme.surfaceElev
    title: "MiniDobar"

    signal restoreMainRequested()

    // Dedicated FileDialog parented to miniWin so it opens immediately while main window is hidden!
    Dialogs.FileDialog {
        id: miniOpenDialog
        title: "Open Audio, Video, or Playlist"
        fileMode: Dialogs.FileDialog.OpenFiles
        nameFilters: [
            "All Media (*.flac *.mp3 *.opus *.ogg *.oga *.m4a *.aac *.wav *.wv *.ape *.alac *.aiff *.aif *.wma *.mka *.dsf *.mkv *.mp4 *.m4v *.webm *.mov *.avi *.mpg *.mpeg *.ts *.m2ts *.ogv *.wmv *.flv *.3gp *.vob *.m3u *.m3u8 *.pls *.xspf)",
            "Audio Files (*.flac *.mp3 *.opus *.ogg *.oga *.m4a *.aac *.wav *.wv *.ape *.alac *.aiff *.aif *.wma *.mka *.dsf)",
            "Video Files (*.mkv *.mp4 *.m4v *.webm *.mov *.avi *.mpg *.mpeg *.ts *.m2ts *.ogv *.wmv *.flv *.3gp *.vob)",
            "Playlists (*.m3u *.m3u8 *.pls *.xspf)",
            "All Files (*)"
        ]
        onAccepted: Dobar.openUrls(selectedFiles)
    }

    onClosing: (close) => {
        if (Dobar.quitting) {
            close.accepted = true
            return
        }
        close.accepted = false
        miniWin.restoreMainRequested()
    }

    Shortcut { sequence: "Space"; onActivated: Dobar.togglePlayPause() }
    Shortcut { sequence: "Return"; onActivated: Dobar.togglePlayPause() }
    Shortcut { sequence: "Ctrl+O"; onActivated: miniOpenDialog.open() }
    Shortcut { sequence: "Ctrl+H"; onActivated: miniWin.restoreMainRequested() }
    Shortcut { sequence: "Ctrl+M"; onActivated: miniWin.restoreMainRequested() }
    Shortcut { sequence: "Ctrl+Q"; onActivated: Dobar.quitApplication() }

    Rectangle {
        anchors.fill: parent
        color: MdlTheme.surfaceElev
        border.width: 1
        border.color: MdlTheme.border

        RowLayout {
            anchors.fill: parent
            anchors.margins: MdlTheme.space3
            spacing: MdlTheme.space3

            Rectangle {
                width: 92
                height: 92
                radius: MdlTheme.radiusMd
                color: MdlTheme.surface
                border.width: 1
                border.color: MdlTheme.border
                clip: true

                Image {
                    anchors.fill: parent
                    source: Dobar.coverArtUrl
                    fillMode: Image.PreserveAspectCrop
                    sourceSize: Qt.size(92, 92)
                    asynchronous: true
                    visible: Dobar.coverArtUrl.length > 0
                }
                Image {
                    anchors.centerIn: parent
                    width: 56
                    height: 56
                    visible: Dobar.coverArtUrl.length === 0
                    source: "qrc:/assets/dobar-icon.png"
                    fillMode: Image.PreserveAspectFit
                    smooth: true
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 4

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 4

                    Text {
                        text: Dobar.title.length > 0 ? Dobar.title : "Dobar"
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                        color: MdlTheme.textPrimary
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }

                    MdlButton {
                        iconName: "folder-open"
                        tooltipText: I18n.tr("open_file", I18n.rev) + " (Ctrl+O)"
                        compact: true
                        variant: "ghost"
                        onClicked: miniOpenDialog.open()
                    }
                    MdlButton {
                        iconName: "expand"
                        tooltipText: I18n.tr("expand", I18n.rev) + " (Ctrl+H)"
                        compact: true
                        variant: "ghost"
                        onClicked: miniWin.restoreMainRequested()
                    }
                }

                Text {
                    text: Dobar.artist
                    font.pixelSize: 11
                    color: MdlTheme.textMuted
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }

                MdlSeekSlider {
                    id: miniSlider
                    Layout.fillWidth: true
                    from: 0
                    to: Math.max(1, Dobar.durationMs)
                    enabled: Dobar.durationMs > 0 || Dobar.seekable
                    onMoved: Dobar.seekMs(Math.round(value))
                    Binding {
                        target: miniSlider
                        property: "value"
                        value: Dobar.positionMs
                        when: !miniSlider.pressed && miniWin.visible
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 4

                    Text {
                        text: Dobar.positionText + " / " + Dobar.durationText
                        font.pixelSize: 10
                        font.family: "monospace"
                        color: MdlTheme.textMuted
                    }
                    Item { Layout.fillWidth: true }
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
                        iconName: "next"
                        tooltipText: I18n.tr("next", I18n.rev)
                        compact: true
                        variant: "ghost"
                        onClicked: Dobar.nextTrack()
                    }
                }
            }
        }
    }
}
