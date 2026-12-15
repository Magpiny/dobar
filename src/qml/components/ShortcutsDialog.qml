// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

QQC2.Popup {
    id: root

    width: 460
    height: 440
    padding: MdlTheme.space5
    modal: true
    focus: true
    anchors.centerIn: QQC2.Overlay.overlay

    readonly property var shortcuts: [
        { key: "Space / Enter", desc: "Play, Pause, or Replay from beginning" },
        { key: "F / F11", desc: "Toggle Fullscreen" },
        { key: "Esc", desc: "Exit Fullscreen" },
        { key: "Left / Right", desc: "Seek -5s / +5s" },
        { key: "Ctrl+Left / Right", desc: "Seek -30s / +30s" },
        { key: "[ / ] / Backspace", desc: "Slower / Faster / Reset Speed (1.00×)" },
        { key: "M", desc: "Mute / Unmute Audio" },
        { key: "V", desc: "Toggle Subtitles On / Off" },
        { key: "Ctrl+H / Ctrl+M", desc: "Fold into MiniDobar / Expand" },
        { key: "Ctrl+Shift+M", desc: "Toggle Audio-Only Mode" },
        { key: "Ctrl+O / Ctrl+U", desc: "Open File / Open Network Stream URL" },
        { key: "Ctrl+K", desc: "Instant Music Library Search" },
        { key: "Ctrl+Q", desc: "Quit Dobar" }
    ]

    background: Rectangle {
        radius: MdlTheme.radiusLg
        color: Qt.alpha(MdlTheme.surfaceElev, 0.86)
        border.width: 1
        border.color: Qt.alpha(MdlTheme.neonCyan, 0.40)
    }

    contentItem: ColumnLayout {
        spacing: MdlTheme.space3

        RowLayout {
            Layout.fillWidth: true
            Text {
                text: "Keyboard Shortcuts"
                font.family: MdlTheme.displayFont
                font.pixelSize: 17
                font.weight: Font.Bold
                color: MdlTheme.textPrimary
                Layout.fillWidth: true
            }
            MdlButton {
                text: "Close"
                compact: true
                variant: "ghost"
                onClicked: root.close()
            }
        }

        ListView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 6
            model: root.shortcuts

            delegate: Rectangle {
                required property var modelData
                width: ListView.view.width
                height: 30
                radius: MdlTheme.radiusSm
                color: Qt.alpha(MdlTheme.surface, 0.72)
                border.width: 1
                border.color: Qt.alpha(MdlTheme.border, 0.65)

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: MdlTheme.space3
                    anchors.rightMargin: MdlTheme.space3

                    Text {
                        text: modelData.desc
                        font.pixelSize: 12
                        color: MdlTheme.textPrimary
                        Layout.fillWidth: true
                    }
                    Text {
                        text: modelData.key
                        font.pixelSize: 11
                        font.family: "monospace"
                        font.weight: Font.DemiBold
                        color: MdlTheme.neonCyan
                    }
                }
            }
        }
    }
}
