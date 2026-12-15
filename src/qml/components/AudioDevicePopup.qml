// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

QQC2.Popup {
    id: root

    width: 360
    padding: MdlTheme.space4
    modal: true
    focus: true
    anchors.centerIn: QQC2.Overlay.overlay

    background: Rectangle {
        radius: MdlTheme.radiusLg
        color: Qt.alpha(MdlTheme.surfaceElev, 0.86)
        border.width: 1
        border.color: MdlTheme.border
    }

    contentItem: ColumnLayout {
        spacing: MdlTheme.space3

        RowLayout {
            Layout.fillWidth: true
            Text {
                text: "Audio Output Device (DAC)"
                font.pixelSize: 14
                font.weight: Font.DemiBold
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
            implicitHeight: Math.min(260, contentHeight)
            clip: true
            spacing: MdlTheme.space1
            model: Dobar.audioDevices.devices

            delegate: Rectangle {
                required property var modelData
                width: ListView.view.width
                height: 36
                radius: MdlTheme.radiusSm
                readonly property bool selected: Dobar.audioDevices.currentDeviceId === modelData.id
                color: selected ? Qt.alpha(MdlTheme.accent, 0.16) : (devHover.hovered ? MdlTheme.hoverOverlay : "transparent")
                border.width: selected ? 1 : 0
                border.color: MdlTheme.accent

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: MdlTheme.space3
                    anchors.rightMargin: MdlTheme.space3
                    Text {
                        text: modelData.description
                        font.pixelSize: 13
                        color: selected ? MdlTheme.accent : MdlTheme.textPrimary
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                    Text {
                        visible: selected
                        text: "Active"
                        font.pixelSize: 11
                        font.weight: Font.DemiBold
                        color: MdlTheme.accent
                    }
                }

                HoverHandler { id: devHover; cursorShape: Qt.PointingHandCursor }
                TapHandler {
                    onTapped: {
                        Dobar.setAudioDevice(modelData.id)
                        root.close()
                    }
                }
            }
        }
    }
}
