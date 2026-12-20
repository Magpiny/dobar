// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Dialogs as Dialogs
import QtQuick.Layouts
import QtQuick.Window

import "components"

QQC2.ApplicationWindow {
    id: appWindow

    visible: !Dobar.miniPlayerOpen
    width: 1120
    height: 720
    minimumWidth: 640
    minimumHeight: 420
    color: MdlTheme.canvas
    title: Dobar.title.length > 0 ? (Dobar.title + " — Dobar") : "Dobar"
    LayoutMirroring.enabled: I18n.isRtl
    LayoutMirroring.childrenInherit: true

    property int storedVisibility: Window.Windowed
    property string activeSavedShell: "welcome"

    function openFilePicker() {
        openMediaDialog.open()
    }

    function openSavePlaylistPicker() {
        savePlaylistDialog.open()
    }

    function openSettings() {
        settingsLoader.active = true
        if (settingsLoader.item) {
            settingsLoader.item.open()
        }
    }

    function openEqualizer() {
        equalizerLoader.active = true
        if (equalizerLoader.item) {
            equalizerLoader.item.open()
        }
    }

    function openAudioDevices() {
        audioDeviceLoader.active = true
        if (audioDeviceLoader.item) {
            audioDeviceLoader.item.open()
        }
    }

    function openAbout() {
        aboutLoader.active = true
        if (aboutLoader.item) {
            aboutLoader.item.open()
        }
    }

    function openShortcuts() {
        shortcutsLoader.active = true
        if (shortcutsLoader.item) {
            shortcutsLoader.item.open()
        }
    }

    function openStreamDialog() {
        streamUrlInput.text = ""
        streamDialog.open()
        streamUrlInput.forceActiveFocus()
    }

    function toggleFullscreen() {
        if (visibility === Window.FullScreen) {
            visibility = storedVisibility
            Dobar.notifyWindowFullscreen(false)
        } else {
            storedVisibility = visibility
            visibility = Window.FullScreen
            Dobar.notifyWindowFullscreen(true)
        }
    }

    function exitFullscreen() {
        if (visibility === Window.FullScreen) {
            visibility = storedVisibility
            Dobar.notifyWindowFullscreen(false)
        }
    }

    function persistCurrentGeometry() {
        if (visibility === Window.Windowed && (activeSavedShell === "music" || activeSavedShell === "video")) {
            Dobar.saveGeometryForShell(activeSavedShell, x, y, width, height)
        }
    }

    function applyShellGeometry(mode) {
        if (mode !== "music" && mode !== "video") {
            activeSavedShell = mode
            return
        }
        persistCurrentGeometry()
        activeSavedShell = mode
        if (visibility === Window.Windowed) {
            const g = Dobar.geometryForShell(mode)
            if (g.width >= minimumWidth && g.height >= minimumHeight) {
                width = g.width
                height = g.height
            }
        }
    }

    onClosing: (close) => {
        persistCurrentGeometry()
        if (!Dobar.quitting && Dobar.settings.closeToTray && Dobar.trayAvailable) {
            close.accepted = false
            appWindow.hide()
            return
        }
        Dobar.quitApplication()
    }

    Connections {
        target: Dobar
        function onMiniPlayerOpenChanged() {
            if (Dobar.miniPlayerOpen) {
                appWindow.persistCurrentGeometry()
            } else {
                appWindow.show()
                appWindow.raise()
                appWindow.requestActivate()
            }
        }
        function onLastErrorChanged() {
            if (Dobar.lastError.length > 0 && !errorDialog.visible) {
                errorDialog.open()
            }
        }
        function onShellModeChanged(newMode) {
            appWindow.applyShellGeometry(newMode)
        }
        function onRaiseWindowRequested() {
            appWindow.show()
            appWindow.raise()
            appWindow.requestActivate()
        }
        function onQuitWindowRequested() {
            appWindow.persistCurrentGeometry()
            Dobar.quitApplication()
        }
        function onToggleFullscreenRequested(fs) {
            if (fs && appWindow.visibility !== Window.FullScreen) {
                appWindow.toggleFullscreen()
            } else if (!fs && appWindow.visibility === Window.FullScreen) {
                appWindow.exitFullscreen()
            }
        }
    }

    // Cross-platform native File Dialogs (xdg-desktop-portal / Win32 IFileOpenDialog / macOS NSOpenPanel)
    Dialogs.FileDialog {
        id: openMediaDialog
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

    Dialogs.FileDialog {
        id: savePlaylistDialog
        title: "Save Queue as M3U8 Playlist"
        fileMode: Dialogs.FileDialog.SaveFile
        nameFilters: ["M3U8 Playlist (*.m3u8)"]
        onAccepted: Dobar.saveQueueToM3u8(selectedFile)
    }

    // Lazy-loaded MDL Dialogs / Popups (0 RAM/VRAM until first opened)
    Loader { id: settingsLoader; active: false; source: "components/SettingsDialog.qml"; onLoaded: item.open() }
    Loader { id: equalizerLoader; active: false; source: "components/EqualizerPopup.qml"; onLoaded: item.open() }
    Loader { id: audioDeviceLoader; active: false; source: "components/AudioDevicePopup.qml"; onLoaded: item.open() }
    Loader { id: aboutLoader; active: false; source: "components/AboutDialog.qml"; onLoaded: item.open() }
    Loader { id: shortcutsLoader; active: false; source: "components/ShortcutsDialog.qml"; onLoaded: item.open() }
    ErrorDialog { id: errorDialog }

    // Open Network Stream URL Dialog (Ctrl+U)
    QQC2.Popup {
        id: streamDialog
        width: 480
        padding: MdlTheme.space5
        modal: true
        focus: true
        anchors.centerIn: QQC2.Overlay.overlay

        background: Rectangle {
            radius: MdlTheme.radiusLg
            color: Qt.alpha(MdlTheme.surfaceElev, 0.86)
            border.width: 1
            border.color: Qt.alpha(MdlTheme.neonCyan, 0.45)
        }

        contentItem: ColumnLayout {
            spacing: MdlTheme.space3

            Text {
                text: "Open Network Stream"
                font.family: MdlTheme.displayFont
                font.pixelSize: 16
                font.weight: Font.Bold
                color: MdlTheme.textPrimary
            }

            Rectangle {
                Layout.fillWidth: true
                height: 36
                radius: MdlTheme.radiusSm
                color: MdlTheme.canvas
                border.width: 1
                border.color: streamUrlInput.activeFocus ? MdlTheme.neonCyan : MdlTheme.border

                QQC2.TextField {
                    id: streamUrlInput
                    anchors.fill: parent
                    anchors.leftMargin: MdlTheme.space3
                    anchors.rightMargin: MdlTheme.space3
                    placeholderText: "https://example.org/stream.mp4 or radio URL…"
                    placeholderTextColor: MdlTheme.textMuted
                    color: MdlTheme.textPrimary
                    font.pixelSize: 13
                    background: Item {}
                    onAccepted: {
                        if (text.trim().length > 0) {
                            Dobar.openUserInput(text.trim())
                            streamDialog.close()
                        }
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                MdlButton {
                    text: "Cancel"
                    compact: true
                    variant: "ghost"
                    onClicked: streamDialog.close()
                }
                MdlButton {
                    text: "Play Stream"
                    compact: true
                    variant: "primary"
                    onClicked: {
                        if (streamUrlInput.text.trim().length > 0) {
                            Dobar.openUserInput(streamUrlInput.text.trim())
                            streamDialog.close()
                        }
                    }
                }
            }
        }
    }

    // Lazy-loaded Floating Compact Mini-Player Window (0 RAM/VRAM when closed)
    Loader {
        id: miniPlayerLoader
        active: Dobar.miniPlayerOpen
        sourceComponent: Component {
            MiniPlayerWindow {
                visible: true
                onRestoreMainRequested: {
                    Dobar.miniPlayerOpen = false
                    appWindow.show()
                    appWindow.raise()
                    appWindow.requestActivate()
                }
            }
        }
    }

    // Chameleon Tri-Shell Loader (unloads inactive shell completely to save RAM/VRAM)
    Loader {
        id: shellLoader
        anchors.fill: parent
        source: {
            if (Dobar.shellMode === "music") {
                return "MusicShell.qml"
            }
            if (Dobar.shellMode === "video") {
                return "VideoShell.qml"
            }
            return "WelcomeShell.qml"
        }

        opacity: status === Loader.Ready ? 1.0 : 0.0
        Behavior on opacity {
            NumberAnimation { duration: MdlTheme.animStandard; easing.type: Easing.OutExpo }
        }
    }

    // Errors are presented cleanly via modal ErrorDialog with Dobar icon

    // Window-wide Drag & Drop support (plays instantly and morphs to Music or Video UI)
    DropArea {
        id: dropArea
        anchors.fill: parent
        z: 40
        onEntered: (drag) => {
            if (drag.hasUrls || drag.hasText) {
                drag.accept(Qt.CopyAction)
            }
        }
        onDropped: (drop) => {
            if (drop.hasUrls && drop.urls.length > 0) {
                Dobar.openUrls(drop.urls)
                drop.accept(Qt.CopyAction)
            } else if (drop.hasText && drop.text.trim().length > 0) {
                Dobar.openUserInput(drop.text.trim())
                drop.accept(Qt.CopyAction)
            }
        }
    }

    Rectangle {
        anchors.fill: parent
        visible: dropArea.containsDrag
        z: 45
        color: Qt.alpha(MdlTheme.canvas, 0.82)
        border.width: 2
        border.color: MdlTheme.accent

        Text {
            anchors.centerIn: parent
            text: "Drop audio, video, folder, or playlist to play in Dobar"
            font.pixelSize: 18
            font.weight: Font.DemiBold
            color: MdlTheme.accent
        }
    }

    // Global Keyboard Shortcuts
    Shortcut { sequence: "Space"; context: Qt.ApplicationShortcut; onActivated: Dobar.togglePlayPause() }
    Shortcut { sequence: "Return"; context: Qt.ApplicationShortcut; onActivated: if (Dobar.shellMode === "video") Dobar.togglePlayPause() }
    Shortcut { sequence: "Enter"; context: Qt.ApplicationShortcut; onActivated: if (Dobar.shellMode === "video") Dobar.togglePlayPause() }
    Shortcut { sequence: "Ctrl+O"; context: Qt.ApplicationShortcut; onActivated: appWindow.openFilePicker() }
    Shortcut { sequence: "Ctrl+U"; context: Qt.ApplicationShortcut; onActivated: appWindow.openStreamDialog() }
    Shortcut { sequence: "F1"; context: Qt.ApplicationShortcut; onActivated: appWindow.openShortcuts() }
    Shortcut { sequence: "?"; context: Qt.ApplicationShortcut; onActivated: appWindow.openShortcuts() }
    Shortcut { sequence: "Ctrl+Q"; context: Qt.ApplicationShortcut; onActivated: { appWindow.persistCurrentGeometry(); Dobar.quitApplication() } }
    Shortcut { sequence: "F"; context: Qt.ApplicationShortcut; onActivated: if (Dobar.shellMode !== "welcome") appWindow.toggleFullscreen() }
    Shortcut { sequence: "F11"; context: Qt.ApplicationShortcut; onActivated: if (Dobar.shellMode !== "welcome") appWindow.toggleFullscreen() }
    Shortcut { sequence: "Escape"; context: Qt.ApplicationShortcut; onActivated: appWindow.exitFullscreen() }
    Shortcut { sequence: "M"; context: Qt.ApplicationShortcut; onActivated: Dobar.muted = !Dobar.muted }
    Shortcut { sequence: "V"; context: Qt.ApplicationShortcut; onActivated: if (Dobar.shellMode === "video") Dobar.toggleSubtitles() }
    Shortcut { sequence: "Ctrl+Shift+M"; context: Qt.ApplicationShortcut; onActivated: Dobar.togglePinAudioOnly() }
    Shortcut { sequence: "Ctrl+H"; context: Qt.ApplicationShortcut; onActivated: Dobar.miniPlayerOpen = !Dobar.miniPlayerOpen }
    Shortcut { sequence: "Ctrl+M"; context: Qt.ApplicationShortcut; onActivated: Dobar.miniPlayerOpen = !Dobar.miniPlayerOpen }
    Shortcut { sequence: "Left"; context: Qt.ApplicationShortcut; onActivated: Dobar.seekRelativeMs(-5000) }
    Shortcut { sequence: "Right"; context: Qt.ApplicationShortcut; onActivated: Dobar.seekRelativeMs(5000) }
    Shortcut { sequence: "Ctrl+Left"; context: Qt.ApplicationShortcut; onActivated: Dobar.seekRelativeMs(-30000) }
    Shortcut { sequence: "Ctrl+Right"; context: Qt.ApplicationShortcut; onActivated: Dobar.seekRelativeMs(30000) }
    Shortcut { sequence: "["; context: Qt.ApplicationShortcut; onActivated: Dobar.playbackRate = Math.max(0.2, Math.round((Dobar.playbackRate - 0.1) * 10) / 10) }
    Shortcut { sequence: "]"; context: Qt.ApplicationShortcut; onActivated: Dobar.playbackRate = Math.min(4.0, Math.round((Dobar.playbackRate + 0.1) * 10) / 10) }
    Shortcut { sequence: "Backspace"; context: Qt.ApplicationShortcut; onActivated: if (Dobar.shellMode === "video") Dobar.playbackRate = 1.0 }
}
