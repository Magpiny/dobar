// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

QQC2.Popup {
    id: root

    width: 460
    implicitHeight: Math.max(196, errCol.implicitHeight + 48)
    padding: 24
    modal: true
    focus: true
    closePolicy: QQC2.Popup.CloseOnEscape | QQC2.Popup.CloseOnPressOutside
    anchors.centerIn: QQC2.Overlay.overlay

    onClosed: Dobar.clearError()

    background: Rectangle {
        radius: MdlTheme.radiusLg
        color: Qt.alpha(MdlTheme.surfaceElev, 0.86)
        border.width: 1
        border.color: Qt.alpha(MdlTheme.danger, 0.55)

        Rectangle {
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: MdlTheme.radiusLg
            anchors.rightMargin: MdlTheme.radiusLg
            height: 2
            color: MdlTheme.danger
        }
    }

    contentItem: ColumnLayout {
        id: errCol
        spacing: MdlTheme.space4

        RowLayout {
            Layout.fillWidth: true
            spacing: MdlTheme.space4

            Rectangle {
                width: 56
                height: 56
                radius: 14
                color: "#0B0F19"
                border.width: 1
                border.color: Qt.alpha(MdlTheme.danger, 0.5)
                clip: true

                Image {
                    anchors.fill: parent
                    source: "qrc:/assets/dobar-icon.png"
                    fillMode: Image.PreserveAspectFit
                    smooth: true
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 4

                Text {
                    text: "Dobar Playback Notice"
                    font.family: MdlTheme.displayFont
                    font.pixelSize: 16
                    font.weight: Font.Bold
                    color: MdlTheme.textPrimary
                    Layout.fillWidth: true
                }

                Text {
                    text: Dobar.lastError
                    font.family: MdlTheme.bodyFont
                    font.pixelSize: 13
                    color: MdlTheme.textMuted
                    wrapMode: Text.WordWrap
                    lineHeight: 1.35
                    Layout.fillWidth: true
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: MdlTheme.space2

            Item { Layout.fillWidth: true }

            MdlButton {
                text: I18n.tr("open_file", I18n.rev)
                compact: true
                variant: "secondary"
                onClicked: {
                    root.close()
                    appWindow.openFilePicker()
                }
            }
            MdlButton {
                text: I18n.tr("close", I18n.rev)
                compact: true
                variant: "primary"
                onClicked: root.close()
            }
        }
    }
}
