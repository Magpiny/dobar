// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

QQC2.Popup {
    id: root

    width: 520
    height: 310
    padding: MdlTheme.space4
    modal: true
    focus: true
    anchors.centerIn: QQC2.Overlay.overlay

    readonly property var freqLabels: ["31", "62", "125", "250", "500", "1K", "2K", "4K", "8K", "16K"]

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
                text: "10-Band Equalizer & ReplayGain"
                font.pixelSize: 15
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

        // Preset selector row
        Flow {
            Layout.fillWidth: true
            spacing: MdlTheme.space1
            Repeater {
                model: Dobar.audioDevices.eqPresetNames
                delegate: MdlButton {
                    required property string modelData
                    text: modelData
                    compact: true
                    variant: "secondary"
                    active: Dobar.settings.eqPreset === modelData
                    onClicked: Dobar.applyEqPreset(modelData)
                }
            }
        }

        // 10 vertical band sliders
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: MdlTheme.space1

            Repeater {
                model: 10
                delegate: ColumnLayout {
                    required property int index
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: 4

                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: {
                            const val = Number(Dobar.settings.eqBands[index] ?? 0)
                            return (val >= 0 ? "+" : "") + val.toFixed(0)
                        }
                        font.pixelSize: 10
                        font.family: "monospace"
                        color: MdlTheme.textMuted
                    }

                    QQC2.Slider {
                        Layout.alignment: Qt.AlignHCenter
                        Layout.fillHeight: true
                        orientation: Qt.Vertical
                        from: -12.0
                        to: 12.0
                        stepSize: 0.5
                        value: Number(Dobar.settings.eqBands[index] ?? 0.0)
                        onMoved: Dobar.setEqBand(index, value)
                    }

                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: root.freqLabels[index]
                        font.pixelSize: 10
                        color: MdlTheme.textMuted
                    }
                }
            }
        }

        // ReplayGain mode row
        RowLayout {
            Layout.fillWidth: true
            spacing: MdlTheme.space2

            Text {
                text: "ReplayGain"
                font.pixelSize: 12
                font.weight: Font.Medium
                color: MdlTheme.textMuted
            }
            Repeater {
                model: [
                    { id: "off", label: "Off" },
                    { id: "track", label: "Track" },
                    { id: "album", label: "Album" }
                ]
                delegate: MdlButton {
                    required property var modelData
                    text: modelData.label
                    compact: true
                    variant: "secondary"
                    active: Dobar.settings.replayGainMode === modelData.id
                    onClicked: Dobar.setReplayGainMode(modelData.id)
                }
            }
            Item { Layout.fillWidth: true }
            Text {
                text: Dobar.usingMpv ? "lavfi DSP active" : "QtMultimedia fallback"
                font.pixelSize: 11
                color: MdlTheme.textMuted
            }
        }
    }
}
