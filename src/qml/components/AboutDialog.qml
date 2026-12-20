// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

QQC2.Popup {
    id: root

    width: 560
    implicitHeight: Math.max(500, mainCol.implicitHeight + 56)
    padding: 28
    modal: true
    focus: true
    anchors.centerIn: QQC2.Overlay.overlay

    background: Rectangle {
        radius: MdlTheme.radiusLg
        color: Qt.alpha(MdlTheme.surfaceElev, 0.86)
        border.width: 1
        border.color: Qt.alpha(MdlTheme.neonCyan, 0.42)

        Rectangle {
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: MdlTheme.radiusLg
            anchors.rightMargin: MdlTheme.radiusLg
            height: 2
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: MdlTheme.neonCyan }
                GradientStop { position: 0.5; color: MdlTheme.neonMagenta }
                GradientStop { position: 1.0; color: MdlTheme.neonCoral }
            }
        }
    }

    contentItem: ColumnLayout {
        id: mainCol
        spacing: MdlTheme.space5

        // Hero Row: Logo on left, clean Identity & License Badge on right
        RowLayout {
            Layout.fillWidth: true
            spacing: MdlTheme.space5

            Rectangle {
                width: 112
                height: 112
                radius: 24
                color: "#0B0F19"
                border.width: 1
                border.color: Qt.alpha(MdlTheme.neonMagenta, 0.45)
                clip: true

                Image {
                    anchors.fill: parent
                    source: "qrc:/assets/dobar-logo.png"
                    fillMode: Image.PreserveAspectFit
                    smooth: true
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 6

                Text {
                    text: "Dobar Multimedia Player"
                    font.family: MdlTheme.displayFont
                    font.pixelSize: 22
                    font.weight: Font.Bold
                    color: MdlTheme.textPrimary
                    Layout.fillWidth: true
                }

                Text {
                    text: "Version " + Dobar.appVersion + " · Copyright © 2026 Wanjare Samuel"
                    font.family: MdlTheme.bodyFont
                    font.pixelSize: 13
                    color: MdlTheme.textMuted
                    Layout.fillWidth: true
                }

                RowLayout {
                    spacing: MdlTheme.space2
                    Layout.topMargin: 4

                    Rectangle {
                        implicitWidth: licBadge.implicitWidth + 16
                        height: 24
                        radius: 12
                        color: Qt.alpha(MdlTheme.neonCyan, 0.14)
                        border.width: 1
                        border.color: Qt.alpha(MdlTheme.neonCyan, 0.45)

                        Text {
                            id: licBadge
                            anchors.centerIn: parent
                            text: "GPL-3.0-or-later"
                            font.pixelSize: 11
                            font.weight: Font.DemiBold
                            color: MdlTheme.neonCyan
                        }
                    }

                    Rectangle {
                        implicitWidth: engBadge.implicitWidth + 16
                        height: 24
                        radius: 12
                        color: Qt.alpha(MdlTheme.neonMagenta, 0.12)
                        border.width: 1
                        border.color: Qt.alpha(MdlTheme.neonMagenta, 0.35)

                        Text {
                            id: engBadge
                            anchors.centerIn: parent
                            text: Dobar.engineName
                            font.pixelSize: 11
                            color: MdlTheme.textPrimary
                        }
                    }
                }
            }
        }

        // Frosted Glass License & Library Credits Card
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: creditsCol.implicitHeight + MdlTheme.space4 * 2
            radius: MdlTheme.radiusMd
            color: Qt.alpha(MdlTheme.surface, 0.80)
            border.width: 1
            border.color: MdlTheme.border

            ColumnLayout {
                id: creditsCol
                anchors.fill: parent
                anchors.margins: MdlTheme.space4
                spacing: MdlTheme.space3

                Text {
                    Layout.fillWidth: true
                    textFormat: Text.RichText
                    wrapMode: Text.WordWrap
                    lineHeight: 1.4
                    font.family: MdlTheme.bodyFont
                    font.pixelSize: 13
                    color: MdlTheme.textPrimary
                    text: "Licensed under the <b>GNU General Public License v3.0 or later</b> " +
                          "(SPDX-License-Identifier: GPL-3.0-or-later)."
                }

                Rectangle { Layout.fillWidth: true; height: 1; color: Qt.alpha(MdlTheme.border, 0.7) }

                Text {
                    Layout.fillWidth: true
                    textFormat: Text.RichText
                    wrapMode: Text.WordWrap
                    lineHeight: 1.45
                    font.family: MdlTheme.bodyFont
                    font.pixelSize: 12
                    color: MdlTheme.textMuted
                    text: "Built with <b>Qt 6</b> (The Qt Company, LGPL-3.0 / GPL-3.0) and " +
                          "<b>FFmpeg</b> (FFmpeg developers, LGPL-2.1+ / GPL-2.0+ / GPL-3.0+).<br/>" +
                          "Also powered by <b>libmpv</b> (GPL-2.0+ / LGPL-2.1+), " +
                          "<b>TagLib</b> (LGPL-2.1 / MPL-1.1), and <b>SQLite</b> (Public Domain)."
                }
            }
        }

        // Clean Action Links Row
        RowLayout {
            Layout.fillWidth: true
            spacing: MdlTheme.space3

            MdlButton {
                Layout.fillWidth: true
                text: "github.com/Magpiny/dobar"
                variant: "secondary"
                onClicked: Qt.openUrlExternally("https://github.com/Magpiny/dobar")
            }
            MdlButton {
                Layout.fillWidth: true
                text: "samuelwanjare@protonmail.com"
                variant: "secondary"
                onClicked: Qt.openUrlExternally("mailto:samuelwanjare@protonmail.com")
            }
        }

        Rectangle { Layout.fillWidth: true; height: 1; color: MdlTheme.border }

        // Footer Actions
        RowLayout {
            Layout.fillWidth: true
            spacing: MdlTheme.space2

            MdlButton {
                text: "Keyboard Shortcuts (?)"
                compact: true
                variant: "ghost"
                onClicked: {
                    root.close()
                    appWindow.openShortcuts()
                }
            }
            Item { Layout.fillWidth: true }
            MdlButton {
                text: "Close"
                compact: true
                variant: "primary"
                onClicked: root.close()
            }
        }
    }
}
