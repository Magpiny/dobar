// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts

import "components"

Rectangle {
    id: root
    color: MdlTheme.canvas

    // Subtle obsidian navy radial ambient glow (Dobar Neon Glass dark mode only)
    Rectangle {
        anchors.fill: parent
        visible: MdlTheme.darkMode && MdlTheme.themeId === "dobar_neon"
        gradient: Gradient {
            GradientStop { position: 0.0; color: "#1B1638" }
            GradientStop { position: 0.55; color: "#0F1424" }
            GradientStop { position: 1.0; color: "#0B0F19" }
        }
    }

    ColumnLayout {
        anchors.centerIn: parent
        width: Math.min(parent.width - MdlTheme.space8 * 2, 700)
        spacing: MdlTheme.space5

        // Brand Header with Dobar Logo
        ColumnLayout {
            Layout.alignment: Qt.AlignHCenter
            spacing: MdlTheme.space2

            Rectangle {
                Layout.alignment: Qt.AlignHCenter
                width: 112
                height: 112
                radius: 26
                color: "#0B0F19"
                border.width: 1
                border.color: Qt.alpha(MdlTheme.neonCyan, 0.55)
                clip: true

                Image {
                    anchors.fill: parent
                    source: "qrc:/assets/dobar-icon.png"
                    fillMode: Image.PreserveAspectFit
                    smooth: true
                }
            }

            Text {
                Layout.alignment: Qt.AlignHCenter
                text: "DOBAR"
                font.family: MdlTheme.displayFont
                font.pixelSize: 30
                font.weight: Font.Bold
                font.letterSpacing: 6
                color: MdlTheme.textPrimary
            }

            Text {
                Layout.alignment: Qt.AlignHCenter
                text: "MULTIMEDIA PLAYER"
                font.family: MdlTheme.bodyFont
                font.pixelSize: 12
                font.weight: Font.Medium
                font.letterSpacing: 3.5
                color: MdlTheme.themeId === "dobar_neon" ? MdlTheme.neonCyan : MdlTheme.textMuted
            }
        }

        // Translucent Frosted Glass Mode Cards with Luminous Neon Rim Highlights
        RowLayout {
            Layout.fillWidth: true
            spacing: MdlTheme.space4

            Rectangle {
                Layout.fillWidth: true
                height: 158
                radius: MdlTheme.radiusLg
                color: Qt.alpha(musicHover.hovered ? MdlTheme.surfaceElev : MdlTheme.surface, 0.86)
                border.width: 1
                border.color: musicHover.hovered ? MdlTheme.neonCyan : MdlTheme.border

                Behavior on color { ColorAnimation { duration: MdlTheme.animMicro } }

                Rectangle {
                    anchors.top: parent.top
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.leftMargin: MdlTheme.radiusLg
                    anchors.rightMargin: MdlTheme.radiusLg
                    height: 2
                    opacity: musicHover.hovered ? 0.95 : 0.45
                    gradient: Gradient {
                        orientation: Gradient.Horizontal
                        GradientStop { position: 0.0; color: MdlTheme.neonCyan }
                        GradientStop { position: 1.0; color: MdlTheme.neonMagenta }
                    }
                }

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: MdlTheme.space5
                    spacing: MdlTheme.space2

                    Text {
                        text: I18n.tr("music_library", I18n.rev)
                        font.family: MdlTheme.displayFont
                        font.pixelSize: 17
                        font.weight: Font.Bold
                        color: MdlTheme.textPrimary
                    }
                    Text {
                        text: Dobar.totalTracks > 0
                              ? (Dobar.totalTracks + (Dobar.totalTracks === 1 ? " track" : " tracks")
                                 + " · " + Dobar.totalAlbums + (Dobar.totalAlbums === 1 ? " album" : " albums")
                                 + " · " + Dobar.totalArtists + (Dobar.totalArtists === 1 ? " artist" : " artists"))
                              : "Albums, Artists, Tracks, progressive Lyrics & 10-band EQ"
                        font.pixelSize: 12
                        color: MdlTheme.textMuted
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }
                    Item { Layout.fillHeight: true }
                    MdlButton {
                        text: I18n.tr("open_music_library", I18n.rev)
                        variant: "primary"
                        onClicked: Dobar.openMusicLibrary()
                    }
                }

                HoverHandler { id: musicHover; cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: Dobar.openMusicLibrary() }
            }

            Rectangle {
                Layout.fillWidth: true
                height: 158
                radius: MdlTheme.radiusLg
                color: Qt.alpha(mediaHover.hovered ? MdlTheme.surfaceElev : MdlTheme.surface, 0.86)
                border.width: 1
                border.color: mediaHover.hovered ? MdlTheme.neonCoral : MdlTheme.border

                Behavior on color { ColorAnimation { duration: MdlTheme.animMicro } }

                Rectangle {
                    anchors.top: parent.top
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.leftMargin: MdlTheme.radiusLg
                    anchors.rightMargin: MdlTheme.radiusLg
                    height: 2
                    opacity: mediaHover.hovered ? 0.95 : 0.45
                    gradient: Gradient {
                        orientation: Gradient.Horizontal
                        GradientStop { position: 0.0; color: MdlTheme.neonMagenta }
                        GradientStop { position: 1.0; color: MdlTheme.neonCoral }
                    }
                }

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: MdlTheme.space5
                    spacing: MdlTheme.space2

                    Text {
                        text: I18n.tr("play_audio_video", I18n.rev)
                        font.family: MdlTheme.displayFont
                        font.pixelSize: 17
                        font.weight: Font.Bold
                        color: MdlTheme.textPrimary
                    }
                    Text {
                        text: "Hardware-accelerated video theater & ambient music player."
                        font.pixelSize: 12
                        color: MdlTheme.textMuted
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }
                    Item { Layout.fillHeight: true }
                    RowLayout {
                        spacing: MdlTheme.space2
                        MdlButton {
                            text: I18n.tr("open_file", I18n.rev)
                            variant: "secondary"
                            onClicked: appWindow.openFilePicker()
                        }
                        MdlButton {
                            text: I18n.tr("stream_url", I18n.rev)
                            variant: "ghost"
                            onClicked: appWindow.openStreamDialog()
                        }
                    }
                }

                HoverHandler { id: mediaHover }
            }
        }

        // Recent Files Card (extra bottom padding prevents 4th-row border clipping)
        Rectangle {
            Layout.fillWidth: true
            visible: Dobar.settings.recentFiles.length > 0
            implicitHeight: Math.min(204, recentCol.implicitHeight + MdlTheme.space4 * 2 + 6)
            radius: MdlTheme.radiusMd
            color: Qt.alpha(MdlTheme.surface, 0.84)
            border.width: 1
            border.color: MdlTheme.border

            ColumnLayout {
                id: recentCol
                anchors.fill: parent
                anchors.margins: MdlTheme.space4
                spacing: MdlTheme.space2

                Text {
                    text: I18n.tr("recent_plays", I18n.rev)
                    font.pixelSize: 12
                    font.weight: Font.DemiBold
                    color: MdlTheme.textMuted
                }

                ListView {
                    Layout.fillWidth: true
                    implicitHeight: Math.min(136, contentHeight + 8)
                    bottomMargin: 8
                    clip: true
                    spacing: 4
                    model: Dobar.settings.recentFiles

                    delegate: Rectangle {
                        required property string modelData
                        width: ListView.view.width
                        height: 28
                        radius: MdlTheme.radiusXs
                        color: recHover.hovered ? MdlTheme.hoverOverlay : "transparent"

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.leftMargin: MdlTheme.space2
                            anchors.rightMargin: MdlTheme.space2
                            text: decodeURIComponent(modelData.split("/").pop())
                            font.pixelSize: 12
                            color: MdlTheme.textPrimary
                            elide: Text.ElideMiddle
                        }

                        HoverHandler { id: recHover; cursorShape: Qt.PointingHandCursor }
                        TapHandler { onTapped: Dobar.openUserInput(modelData) }
                    }
                }
            }
        }

        // Footer bar
        RowLayout {
            Layout.fillWidth: true
            spacing: MdlTheme.space2
            Text {
                text: "Engine: " + Dobar.engineName + " · Drag & drop media anywhere"
                font.pixelSize: 11
                color: MdlTheme.textMuted
                Layout.fillWidth: true
            }
            MdlButton { text: I18n.tr("shortcuts", I18n.rev); compact: true; variant: "ghost"; onClicked: appWindow.openShortcuts() }
            MdlButton { text: I18n.tr("about", I18n.rev); compact: true; variant: "ghost"; onClicked: appWindow.openAbout() }
            MdlButton { text: I18n.tr("settings", I18n.rev); compact: true; variant: "ghost"; onClicked: appWindow.openSettings() }
            MdlButton {
                iconName: "power"
                tooltipText: "Quit Dobar (Ctrl+Q)"
                compact: true
                variant: "ghost"
                onClicked: Dobar.quitApplication()
            }
        }
    }
}
