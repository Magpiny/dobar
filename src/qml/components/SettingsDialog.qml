// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Dialogs as Dialogs
import QtQuick.Layouts

QQC2.Popup {
    id: root

    width: 580
    height: 560
    padding: MdlTheme.space5
    modal: true
    focus: true
    anchors.centerIn: QQC2.Overlay.overlay

    background: Rectangle {
        radius: MdlTheme.radiusLg
        color: Qt.alpha(MdlTheme.surfaceElev, 0.86)
        border.width: 1
        border.color: MdlTheme.border
    }

    Dialogs.FolderDialog {
        id: addFolderDialog
        title: "Select Music Library Folder"
        onAccepted: {
            const path = selectedFolder.toString().replace(/^file:\/\//, "")
            Dobar.settings.addLibraryFolder(path)
            Dobar.rescanLibrary()
        }
    }

    contentItem: ColumnLayout {
        spacing: MdlTheme.space4

        RowLayout {
            Layout.fillWidth: true
            Text {
                text: I18n.tr("dobar_settings", I18n.rev)
                font.family: MdlTheme.displayFont
                font.pixelSize: 18
                font.weight: Font.Bold
                color: MdlTheme.textPrimary
                Layout.fillWidth: true
            }
            MdlButton {
                text: I18n.tr("close", I18n.rev)
                compact: true
                variant: "ghost"
                onClicked: root.close()
            }
        }

        // Change Language (11 Live Languages)
        ColumnLayout {
            Layout.fillWidth: true
            spacing: MdlTheme.space2

            Text {
                text: I18n.tr("change_language", I18n.rev)
                font.pixelSize: 13
                font.weight: Font.DemiBold
                color: MdlTheme.textPrimary
            }

            Flow {
                Layout.fillWidth: true
                spacing: 6
                Repeater {
                    model: I18n.availableLanguages
                    delegate: MdlButton {
                        required property var modelData
                        text: modelData.name
                        compact: true
                        variant: "secondary"
                        active: I18n.language === modelData.code
                        onClicked: Dobar.settings.language = modelData.code
                    }
                }
            }
        }

        Rectangle { Layout.fillWidth: true; height: 1; color: MdlTheme.border }

        // MDL v1.0 Theme Palettes
        ColumnLayout {
            Layout.fillWidth: true
            spacing: MdlTheme.space2

            RowLayout {
                Layout.fillWidth: true
                Text {
                    text: "Theme Palette (MDL v1.0)"
                    font.pixelSize: 13
                    font.weight: Font.DemiBold
                    color: MdlTheme.textPrimary
                    Layout.fillWidth: true
                }
                MdlButton {
                    text: MdlTheme.darkMode ? "Dark Mode" : "Light Mode"
                    compact: true
                    variant: "secondary"
                    onClicked: Dobar.settings.darkMode = !Dobar.settings.darkMode
                }
            }

            Flow {
                Layout.fillWidth: true
                spacing: MdlTheme.space2
                Repeater {
                    model: MdlTheme.availableThemes
                    delegate: MdlButton {
                        required property var modelData
                        text: modelData.name
                        compact: true
                        variant: "secondary"
                        active: MdlTheme.themeId === modelData.id
                        onClicked: Dobar.settings.themeId = modelData.id
                    }
                }
            }
        }

        Rectangle { Layout.fillWidth: true; height: 1; color: MdlTheme.border }

        // Music Library Folders
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: MdlTheme.space2

            RowLayout {
                Layout.fillWidth: true
                Text {
                    text: "Music Library Folders"
                    font.pixelSize: 13
                    font.weight: Font.DemiBold
                    color: MdlTheme.textPrimary
                    Layout.fillWidth: true
                }
                MdlButton {
                    text: "Add Folder"
                    compact: true
                    variant: "primary"
                    onClicked: addFolderDialog.open()
                }
                MdlButton {
                    text: Dobar.scanner.scanning ? "Scanning…" : "Rescan"
                    compact: true
                    variant: "secondary"
                    onClicked: Dobar.rescanLibrary()
                }
            }

            ListView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                spacing: MdlTheme.space1
                model: Dobar.settings.libraryFolders

                delegate: Rectangle {
                    required property string modelData
                    width: ListView.view.width
                    height: 34
                    radius: MdlTheme.radiusSm
                    color: MdlTheme.surface
                    border.width: 1
                    border.color: MdlTheme.border

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: MdlTheme.space3
                        anchors.rightMargin: MdlTheme.space2
                        Text {
                            text: modelData
                            font.pixelSize: 12
                            color: MdlTheme.textPrimary
                            elide: Text.ElideMiddle
                            Layout.fillWidth: true
                        }
                        MdlButton {
                            text: "Remove"
                            compact: true
                            variant: "ghost"
                            onClicked: Dobar.settings.removeLibraryFolder(modelData)
                        }
                    }
                }
            }
        }

        Rectangle { Layout.fillWidth: true; height: 1; color: MdlTheme.border }

        // Engine & Behavior info (cleanly stacked to prevent overlap at any font size)
        ColumnLayout {
            Layout.fillWidth: true
            spacing: MdlTheme.space2

            Flow {
                Layout.fillWidth: true
                spacing: MdlTheme.space2

                MdlButton {
                    text: Dobar.settings.autoHideVideoControls ? "Auto-Hide Video Bar (3s): On" : "Auto-Hide Video Bar (3s): Off"
                    compact: true
                    variant: "secondary"
                    active: Dobar.settings.autoHideVideoControls
                    onClicked: Dobar.settings.autoHideVideoControls = !Dobar.settings.autoHideVideoControls
                }
                MdlButton {
                    text: Dobar.settings.autoQueueFolder ? "Folder Auto-Queue: On" : "Folder Auto-Queue: Off"
                    compact: true
                    variant: "secondary"
                    active: Dobar.settings.autoQueueFolder
                    onClicked: Dobar.settings.autoQueueFolder = !Dobar.settings.autoQueueFolder
                }
                MdlButton {
                    text: Dobar.settings.closeToTray ? "Close to Tray: On" : "Close to Tray: Off"
                    compact: true
                    variant: "secondary"
                    active: Dobar.settings.closeToTray
                    onClicked: Dobar.settings.closeToTray = !Dobar.settings.closeToTray
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Text {
                    text: Dobar.totalTracks + (Dobar.totalTracks === 1 ? " track indexed" : " tracks indexed")
                    font.pixelSize: 12
                    color: MdlTheme.textMuted
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
                MdlButton {
                    text: "Quit Dobar"
                    iconName: "power"
                    iconSize: 14
                    tooltipText: "Exit Dobar cleanly (Ctrl+Q)"
                    compact: true
                    variant: "danger"
                    onClicked: {
                        root.close()
                        Dobar.quitApplication()
                    }
                }
            }
        }
    }
}
