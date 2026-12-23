// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import QtQuick.Window

import org.magpiny.dobar 1.0
import "components"

Rectangle {
    id: root
    color: "#0A0C10"

    property bool controlsActive: true
    property bool anyPopupOpen: overflowMenu.visible || volumePopup.visible || trackMenu.visible || Dobar.iptvGuideOpen
    property real lastMouseX: -1
    property real lastMouseY: -1
    property string osdText: ""
    property string iptvSearch: ""
    property string iptvGroupFilter: "All"

    Timer {
        id: osdTimer
        interval: 1400
        repeat: false
        onTriggered: root.osdText = ""
    }

    function showOsd(msg, durationMs) {
        osdText = msg
        osdTimer.interval = durationMs || 1400
        osdTimer.restart()
    }

    Connections {
        target: Dobar
        function onPlaybackRateChanged() {
            root.showOsd("Speed " + Dobar.playbackRate.toFixed(1) + "×")
        }
        function onSubtitlesEnabledChanged() {
            root.showOsd(Dobar.subtitlesEnabled ? "Subtitles: On" : "Subtitles: Off")
        }
        function onNonFatalNotice(message) {
            root.showOsd(message, 3600)
        }
        function onIptvChannelsChanged() {
            root.iptvGroupFilter = "All"
            root.iptvSearch = ""
        }
    }

    Timer {
        id: hideTimer
        interval: 3000
        repeat: false
        running: Dobar.settings.autoHideVideoControls
        onTriggered: {
            if (Dobar.settings.autoHideVideoControls && !root.anyPopupOpen && !controlsHover.hovered) {
                root.controlsActive = false
            }
        }
    }

    function wakeControls() {
        controlsActive = true
        if (Dobar.settings.autoHideVideoControls) {
            hideTimer.restart()
        } else {
            hideTimer.stop()
        }
    }

    Connections {
        target: Dobar.settings
        function onAutoHideVideoControlsChanged() {
            if (!Dobar.settings.autoHideVideoControls) {
                hideTimer.stop()
                root.controlsActive = true
            } else {
                hideTimer.restart()
            }
        }
    }

    // Video Output: zero-copy Hardware OpenGL libmpv (primary), CPU software libmpv fallback
    // on GPU-less/VM hosts, or QtMultimedia RHI fallback when built without libmpv
    Loader {
        id: videoSurfaceLoader
        anchors.fill: parent
        sourceComponent: Dobar.usingMpv
            ? (Dobar.useSoftwareVideo ? mpvSwComponent : mpvComponent)
            : undefined
        source: Dobar.usingMpv ? "" : "QtVideoSurface.qml"
    }

    Component {
        id: mpvComponent
        MpvVideoItem {
            anchors.fill: parent
        }
    }

    Component {
        id: mpvSwComponent
        MpvSwVideoItem {
            anchors.fill: parent
        }
    }

    // Video interaction layer (sits BEHIND controlsBar so clicks on controls/slider NEVER fall through!)
    Item {
        anchors.fill: parent

        HoverHandler {
            id: videoHover
            cursorShape: root.controlsActive ? Qt.ArrowCursor : Qt.BlankCursor
            onPointChanged: {
                const px = point.position.x
                const py = point.position.y
                if (root.lastMouseX < 0) {
                    root.lastMouseX = px
                    root.lastMouseY = py
                    return
                }
                if (Math.abs(px - root.lastMouseX) > 4 || Math.abs(py - root.lastMouseY) > 4) {
                    root.lastMouseX = px
                    root.lastMouseY = py
                    root.wakeControls()
                }
            }
        }

        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.LeftButton | Qt.RightButton
            onClicked: (mouse) => {
                root.wakeControls()
                if (mouse.button === Qt.RightButton) {
                    overflowMenu.visible ? overflowMenu.close() : overflowMenu.open()
                    return
                }
                const wasPlaying = Dobar.playing
                Dobar.togglePlayPause()
                root.showOsd(wasPlaying ? "Paused" : "Playing")
            }
            onDoubleClicked: (mouse) => {
                if (mouse.button === Qt.LeftButton) {
                    Dobar.togglePlayPause()
                    appWindow.toggleFullscreen()
                }
            }
        }

        WheelHandler {
            invertible: false
            onWheel: (event) => {
                const delta = event.angleDelta.y > 0 ? 0.05 : -0.05
                Dobar.volume = Math.max(0.0, Math.min(1.0, Dobar.volume + delta))
                root.showOsd("Volume " + Math.round(Dobar.volume * 100) + "%")
                root.wakeControls()
            }
        }
    }

    // Subtle Center Glass OSD Pill (Volume / Speed feedback)
    Rectangle {
        anchors.top: parent.top
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.topMargin: MdlTheme.space6
        implicitWidth: osdLabel.implicitWidth + MdlTheme.space5 * 2
        height: 36
        radius: 18
        color: Qt.alpha(MdlTheme.surfaceElev, 0.90)
        border.width: 1
        border.color: Qt.alpha(MdlTheme.neonCyan, 0.5)
        opacity: root.osdText.length > 0 ? 1.0 : 0.0
        visible: opacity > 0.01
        Behavior on opacity { NumberAnimation { duration: MdlTheme.animMicro } }

        Text {
            id: osdLabel
            anchors.centerIn: parent
            text: root.osdText
            font.family: MdlTheme.displayFont
            font.pixelSize: 13
            font.weight: Font.Bold
            color: MdlTheme.textPrimary
        }
    }

    // Stream Buffering Spinner Pill (shown while IPTV / network streams buffer)
    Rectangle {
        anchors.centerIn: parent
        visible: Dobar.buffering
        implicitWidth: bufRow.implicitWidth + 32
        height: 46
        radius: 23
        color: Qt.alpha(MdlTheme.surfaceElev, 0.84)
        border.width: 1
        border.color: Qt.alpha(MdlTheme.neonCyan, 0.5)
        z: 20

        RowLayout {
            id: bufRow
            anchors.centerIn: parent
            spacing: 10

            QQC2.BusyIndicator {
                running: Dobar.buffering
                implicitWidth: 24
                implicitHeight: 24
            }
            Text {
                text: Dobar.bufferingMessage
                font.family: MdlTheme.bodyFont
                font.pixelSize: 13
                font.weight: Font.Medium
                color: MdlTheme.textPrimary
            }
        }
    }

    // Simple Dragon-Style Single-Row Floating Bottom Pill (0.93 opacity, crisp vector icons & tooltips)
    Rectangle {
        id: controlsBar
        anchors.bottom: parent.bottom
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottomMargin: MdlTheme.space4
        width: Math.min(parent.width - MdlTheme.space6 * 2, 920)
        height: 48
        radius: MdlTheme.radiusMd
        color: MdlTheme.surfaceElev
        border.width: 1
        border.color: Qt.rgba(1, 1, 1, 0.16)
        opacity: (root.controlsActive || !Dobar.settings.autoHideVideoControls) ? 0.82 : 0.0
        visible: opacity > 0.01

        Behavior on opacity { NumberAnimation { duration: MdlTheme.animStandard; easing.type: Easing.OutExpo } }

        // Specular 1px top highlight
        Rectangle {
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: MdlTheme.radiusMd
            anchors.rightMargin: MdlTheme.radiusMd
            height: 1
            color: MdlTheme.specularTop
        }

        // Block pointer clicks inside controlsBar from falling through to video tap handler
        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.AllButtons
            hoverEnabled: false
        }

        HoverHandler {
            id: controlsHover
            onHoveredChanged: {
                if (hovered) {
                    hideTimer.stop()
                    root.controlsActive = true
                } else if (Dobar.settings.autoHideVideoControls) {
                    hideTimer.restart()
                }
            }
        }

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: MdlTheme.space2
            anchors.rightMargin: MdlTheme.space2
            spacing: 2

            MdlButton {
                iconName: "prev"
                tooltipText: "Previous Track"
                compact: true
                variant: "ghost"
                onClicked: {
                    Dobar.previousTrack()
                    root.wakeControls()
                }
            }

            MdlButton {
                iconName: "seek-back"
                tooltipText: "Rewind 5 seconds"
                compact: true
                variant: "ghost"
                onClicked: {
                    Dobar.seekRelativeMs(-5000)
                    root.wakeControls()
                }
            }

            MdlButton {
                iconName: Dobar.playing ? "pause" : "play"
                tooltipText: Dobar.playing ? "Pause (Space)" : "Play (Space)"
                compact: true
                variant: "primary"
                onClicked: {
                    Dobar.togglePlayPause()
                    root.wakeControls()
                }
            }

            MdlButton {
                iconName: "stop"
                tooltipText: "Stop"
                compact: true
                variant: "ghost"
                onClicked: {
                    Dobar.stop()
                    root.wakeControls()
                }
            }

            MdlButton {
                iconName: "seek-forward"
                tooltipText: "Forward 5 seconds"
                compact: true
                variant: "ghost"
                onClicked: {
                    Dobar.seekRelativeMs(5000)
                    root.wakeControls()
                }
            }

            MdlButton {
                iconName: "next"
                tooltipText: "Next Track"
                compact: true
                variant: "ghost"
                onClicked: {
                    Dobar.nextTrack()
                    root.wakeControls()
                }
            }

            // Elapsed time (1 Hz)
            Text {
                text: controlsBar.visible ? Dobar.positionText : ""
                font.pixelSize: 12
                font.family: "monospace"
                color: MdlTheme.textPrimary
                Layout.leftMargin: MdlTheme.space2
            }

            // Sleek full-width seek slider
            MdlSeekSlider {
                id: videoSlider
                Layout.fillWidth: true
                from: 0
                to: Math.max(1, Dobar.durationMs)
                enabled: Dobar.durationMs > 0 || Dobar.seekable
                onMoved: {
                    Dobar.seekMs(Math.round(value))
                    root.wakeControls()
                }

                Binding {
                    target: videoSlider
                    property: "value"
                    value: Dobar.positionMs
                    when: !videoSlider.pressed && controlsBar.visible
                }
            }

            // Total duration
            Text {
                text: controlsBar.visible ? Dobar.durationText : ""
                font.pixelSize: 12
                font.family: "monospace"
                color: MdlTheme.textMuted
                Layout.rightMargin: MdlTheme.space2
            }

            // Prominent Volume / Mute control in right utility cluster
            MdlButton {
                id: volBtn
                iconName: Dobar.muted || Dobar.volume <= 0.01 ? "volume-muted" : "volume"
                iconSize: 20
                text: Dobar.muted ? "Mute" : (Math.round(Dobar.volume * 100) + "%")
                tooltipText: Dobar.muted
                    ? "Volume: Muted (Click for slider, Right-click or M to unmute)"
                    : ("Volume: " + Math.round(Dobar.volume * 100) + "% (Click for slider, Right-click or M to mute)")
                compact: true
                variant: "ghost"
                active: Dobar.muted
                onClicked: volumePopup.visible ? volumePopup.close() : volumePopup.open()

                TapHandler {
                    acceptedButtons: Qt.RightButton | Qt.MiddleButton
                    onTapped: {
                        Dobar.muted = !Dobar.muted
                        root.showOsd(Dobar.muted ? "Muted" : ("Volume " + Math.round(Dobar.volume * 100) + "%"))
                        root.wakeControls()
                    }
                }

                WheelHandler {
                    invertible: false
                    onWheel: (event) => {
                        const delta = event.angleDelta.y > 0 ? 0.05 : -0.05
                        Dobar.volume = Math.max(0.0, Math.min(1.0, Dobar.volume + delta))
                        root.showOsd("Volume " + Math.round(Dobar.volume * 100) + "%")
                        root.wakeControls()
                    }
                }
            }

            MdlButton {
                visible: Dobar.hasIptvChannels
                iconName: "channels"
                tooltipText: "IPTV Channels (" + Dobar.queue.count + ")"
                compact: true
                variant: "ghost"
                active: Dobar.iptvGuideOpen
                onClicked: {
                    Dobar.iptvGuideOpen = !Dobar.iptvGuideOpen
                    root.wakeControls()
                }
            }

            MdlButton {
                iconName: "subtitles"
                tooltipText: Dobar.subtitlesEnabled ? "Subtitles: On (V)" : "Subtitles: Off (V)"
                compact: true
                variant: "ghost"
                active: Dobar.subtitlesEnabled
                onClicked: {
                    Dobar.toggleSubtitles()
                    root.wakeControls()
                }
            }

            MdlButton {
                iconName: appWindow.visibility === Window.FullScreen ? "exit-fullscreen" : "fullscreen"
                tooltipText: appWindow.visibility === Window.FullScreen ? "Exit Fullscreen (F)" : "Enter Fullscreen (F)"
                compact: true
                variant: "ghost"
                onClicked: appWindow.toggleFullscreen()
            }

            MdlButton {
                iconName: "settings"
                tooltipText: "Settings"
                compact: true
                variant: "ghost"
                onClicked: appWindow.openSettings()
            }

            MdlButton {
                id: menuBtn
                iconName: "menu"
                tooltipText: "More Options (Tracks, Speed, Library)"
                compact: true
                variant: "ghost"
                onClicked: overflowMenu.visible ? overflowMenu.close() : overflowMenu.open()
            }
        }
    }

    // Vertical Volume Popup anchored above volume button
    QQC2.Popup {
        id: volumePopup
        parent: volBtn
        x: Math.round(volBtn.width / 2 - width / 2)
        y: -height - MdlTheme.space2
        width: 48
        height: 168
        padding: MdlTheme.space2
        onClosed: if (Dobar.settings.autoHideVideoControls) hideTimer.restart()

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
                tooltipText: Dobar.muted ? "Unmute (M)" : "Mute (M)"
                compact: true
                variant: "ghost"
                onClicked: Dobar.muted = !Dobar.muted
            }
        }
    }

    // Compact Overflow Menu anchored above ⋮ button
    QQC2.Popup {
        id: overflowMenu
        parent: menuBtn
        x: -width + menuBtn.width
        y: -height - MdlTheme.space2
        width: 236
        padding: MdlTheme.space2
        onClosed: if (Dobar.settings.autoHideVideoControls) hideTimer.restart()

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
                text: "Open File…"
                compact: true
                variant: "ghost"
                onClicked: {
                    overflowMenu.close()
                    appWindow.openFilePicker()
                }
            }
            MdlButton {
                Layout.fillWidth: true
                text: "Music Library"
                compact: true
                variant: "ghost"
                onClicked: {
                    overflowMenu.close()
                    Dobar.openMusicLibrary()
                }
            }
            MdlButton {
                Layout.fillWidth: true
                text: "Audio-Only Mode"
                compact: true
                variant: "ghost"
                onClicked: {
                    overflowMenu.close()
                    Dobar.togglePinAudioOnly()
                }
            }

            Rectangle { Layout.fillWidth: true; height: 1; color: MdlTheme.border }

            RowLayout {
                Layout.fillWidth: true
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
                    text: "Speed " + Dobar.playbackRate.toFixed(1) + "×"
                    tooltipText: "Reset Speed to 1.0× (Backspace)"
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
            MdlButton {
                Layout.fillWidth: true
                text: "Open Stream URL…"
                compact: true
                variant: "ghost"
                onClicked: {
                    overflowMenu.close()
                    appWindow.openStreamDialog()
                }
            }
            MdlButton {
                visible: Dobar.hasIptvChannels
                Layout.fillWidth: true
                text: "IPTV Channels (" + Dobar.queue.count + ")…"
                compact: true
                variant: "ghost"
                onClicked: {
                    overflowMenu.close()
                    Dobar.iptvGuideOpen = true
                }
            }
            MdlButton {
                Layout.fillWidth: true
                text: "Audio & Subtitles…"
                compact: true
                variant: "ghost"
                onClicked: {
                    overflowMenu.close()
                    trackMenu.open()
                }
            }

            Rectangle { Layout.fillWidth: true; height: 1; color: MdlTheme.border }

            MdlButton {
                Layout.fillWidth: true
                text: "Keyboard Shortcuts…"
                compact: true
                variant: "ghost"
                onClicked: {
                    overflowMenu.close()
                    appWindow.openShortcuts()
                }
            }
            MdlButton {
                Layout.fillWidth: true
                text: "About Dobar…"
                compact: true
                variant: "ghost"
                onClicked: {
                    overflowMenu.close()
                    appWindow.openAbout()
                }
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
                    overflowMenu.close()
                    appWindow.persistCurrentGeometry()
                    Dobar.quitApplication()
                }
            }
        }
    }

    // Audio & Subtitle Track Selector Popup
    QQC2.Popup {
        id: trackMenu
        width: 320
        padding: MdlTheme.space4
        anchors.centerIn: parent
        modal: true
        onClosed: if (Dobar.settings.autoHideVideoControls) hideTimer.restart()

        background: Rectangle {
            radius: MdlTheme.radiusLg
            color: Qt.alpha(MdlTheme.surfaceElev, 0.86)
            border.width: 1
            border.color: MdlTheme.border
        }

        contentItem: ColumnLayout {
            spacing: MdlTheme.space3

            Text {
                text: "Audio & Subtitle Tracks"
                font.pixelSize: 14
                font.weight: Font.DemiBold
                color: MdlTheme.textPrimary
            }

            Text { text: "Audio Streams"; font.pixelSize: 12; color: MdlTheme.textMuted }
            Flow {
                Layout.fillWidth: true
                spacing: MdlTheme.space1
                Repeater {
                    model: Dobar.audioTracks
                    delegate: MdlButton {
                        required property var modelData
                        text: modelData.label
                        compact: true
                        variant: "secondary"
                        active: modelData.selected
                        onClicked: Dobar.selectAudioTrack(modelData.id)
                    }
                }
            }

            Text { text: "Subtitles"; font.pixelSize: 12; color: MdlTheme.textMuted }
            Flow {
                Layout.fillWidth: true
                spacing: MdlTheme.space1
                Repeater {
                    model: Dobar.subtitleTracks
                    delegate: MdlButton {
                        required property var modelData
                        text: modelData.label
                        compact: true
                        variant: "secondary"
                        active: modelData.selected
                        onClicked: Dobar.selectSubtitleTrack(modelData.id)
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                MdlButton {
                    text: "Done"
                    compact: true
                    variant: "primary"
                    onClicked: trackMenu.close()
                }
            }
        }
    }

    // Clickable IPTV Channel Thumbnail Grid Overlay
    Rectangle {
        id: iptvGuideOverlay
        anchors.fill: parent
        anchors.bottomMargin: controlsBar.height + MdlTheme.space6
        anchors.margins: MdlTheme.space5
        radius: MdlTheme.radiusLg
        color: Qt.alpha(MdlTheme.surface, 0.90)
        border.width: 1
        border.color: Qt.alpha(MdlTheme.neonCyan, 0.35)
        visible: Dobar.iptvGuideOpen && Dobar.hasIptvChannels
        z: 30

        // Absorb background clicks so clicking inside the guide doesn't pause playback
        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.AllButtons
        }

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: MdlTheme.space4
            spacing: MdlTheme.space3

            RowLayout {
                Layout.fillWidth: true
                spacing: MdlTheme.space3

                Text {
                    text: "IPTV Channels (" + Dobar.queue.count + ")"
                    font.family: MdlTheme.displayFont
                    font.pixelSize: 18
                    font.weight: Font.Bold
                    color: MdlTheme.textPrimary
                }

                Item { Layout.fillWidth: true }

                QQC2.TextField {
                    id: channelSearchField
                    Layout.preferredWidth: 240
                    placeholderText: "Filter channels…"
                    text: root.iptvSearch
                    onTextChanged: root.iptvSearch = text
                    color: MdlTheme.textPrimary
                    placeholderTextColor: MdlTheme.textMuted
                    background: Rectangle {
                        radius: MdlTheme.radiusSm
                        color: Qt.alpha(MdlTheme.surfaceElev, 0.9)
                        border.width: 1
                        border.color: channelSearchField.activeFocus ? MdlTheme.accent : MdlTheme.border
                    }
                }

                MdlButton {
                    text: "Close"
                    compact: true
                    variant: "secondary"
                    onClicked: Dobar.iptvGuideOpen = false
                }
            }

            // Category chips (All, News, Sports, Movies, etc.)
            Flickable {
                Layout.fillWidth: true
                Layout.preferredHeight: 34
                visible: Dobar.iptvGroups.length > 1
                contentWidth: groupRow.implicitWidth
                clip: true

                Row {
                    id: groupRow
                    spacing: MdlTheme.space2
                    Repeater {
                        model: Dobar.iptvGroups
                        delegate: MdlButton {
                            required property string modelData
                            text: modelData
                            compact: true
                            variant: "secondary"
                            active: root.iptvGroupFilter === modelData
                            onClicked: root.iptvGroupFilter = modelData
                        }
                    }
                }
            }

            // Clickable Thumbnail Grid of Channels (no gaps when filtering)
            GridView {
                id: channelGrid
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                cellWidth: Math.max(168, Math.floor(width / Math.max(2, Math.floor(width / 184))))
                cellHeight: 132
                model: {
                    // Re-evaluate whenever queue count, active channel, group, or search changes
                    void Dobar.queue.count
                    void Dobar.queue.currentIndex
                    return Dobar.filteredIptvChannels(root.iptvGroupFilter, root.iptvSearch)
                }

                QQC2.ScrollBar.vertical: QQC2.ScrollBar { policy: QQC2.ScrollBar.AsNeeded }

                delegate: Item {
                    id: cardWrap
                    required property var modelData
                    readonly property int queueIdx: modelData.queueIndex
                    readonly property string title: modelData.title
                    readonly property string groupTitle: modelData.groupTitle
                    readonly property string qualityBadge: modelData.qualityBadge || ""
                    readonly property string statusBadge: modelData.statusBadge || ""
                    readonly property string coverArt: modelData.coverArt
                    readonly property bool isCurrent: modelData.isCurrent

                    width: channelGrid.cellWidth
                    height: channelGrid.cellHeight

                    Rectangle {
                        id: card
                        anchors.fill: parent
                        anchors.margins: 6
                        radius: MdlTheme.radiusMd
                        color: cardHover.hovered
                            ? Qt.alpha(MdlTheme.surfaceHover, 0.95)
                            : Qt.alpha(MdlTheme.surfaceElev, 0.88)
                        border.width: cardWrap.isCurrent ? 2 : 1
                        border.color: cardWrap.isCurrent
                            ? MdlTheme.neonCyan
                            : (cardHover.hovered ? MdlTheme.accent : MdlTheme.border)

                        HoverHandler { id: cardHover }

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                Dobar.playQueueIndex(cardWrap.queueIdx)
                                Dobar.iptvGuideOpen = false
                                root.showOsd("Channel: " + cardWrap.title)
                            }
                        }

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 8
                            spacing: 6

                            // Channel Thumbnail / Logo Box
                            Rectangle {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                radius: MdlTheme.radiusSm
                                color: Qt.alpha(MdlTheme.background, 0.75)
                                clip: true

                                Image {
                                    id: logoImg
                                    anchors.fill: parent
                                    anchors.margins: 6
                                    source: cardWrap.coverArt
                                    sourceSize: Qt.size(160, 96)
                                    fillMode: Image.PreserveAspectFit
                                    asynchronous: true
                                    cache: false
                                    visible: status === Image.Ready
                                }

                                // Fallback Neon Monogram when channel has no tvg-logo
                                Text {
                                    anchors.centerIn: parent
                                    visible: logoImg.status !== Image.Ready
                                    text: cardWrap.title.length > 0
                                        ? cardWrap.title.substring(0, 2).toUpperCase()
                                        : "TV"
                                    font.family: MdlTheme.displayFont
                                    font.pixelSize: 22
                                    font.weight: Font.Bold
                                    color: cardWrap.isCurrent ? MdlTheme.neonCyan : MdlTheme.textMuted
                                }

                                // Quality & Status Badges (e.g. 1080p, Not 24/7)
                                Row {
                                    anchors.top: parent.top
                                    anchors.left: parent.left
                                    anchors.margins: 4
                                    spacing: 4
                                    visible: cardWrap.qualityBadge.length > 0 || cardWrap.statusBadge.length > 0

                                    Rectangle {
                                        visible: cardWrap.qualityBadge.length > 0
                                        width: qLbl.implicitWidth + 8
                                        height: 16
                                        radius: 4
                                        color: Qt.alpha(MdlTheme.neonCyan, 0.22)
                                        border.width: 1
                                        border.color: Qt.alpha(MdlTheme.neonCyan, 0.65)
                                        Text {
                                            id: qLbl
                                            anchors.centerIn: parent
                                            text: cardWrap.qualityBadge
                                            font.pixelSize: 9
                                            font.weight: Font.Bold
                                            color: MdlTheme.neonCyan
                                        }
                                    }
                                    Rectangle {
                                        visible: cardWrap.statusBadge.length > 0
                                        width: sLbl.implicitWidth + 8
                                        height: 16
                                        radius: 4
                                        color: Qt.alpha(MdlTheme.neonCoral, 0.22)
                                        border.width: 1
                                        border.color: Qt.alpha(MdlTheme.neonCoral, 0.65)
                                        Text {
                                            id: sLbl
                                            anchors.centerIn: parent
                                            text: cardWrap.statusBadge
                                            font.pixelSize: 9
                                            font.weight: Font.Medium
                                            color: MdlTheme.neonCoral
                                        }
                                    }
                                }

                                // Live / Playing Badge
                                Rectangle {
                                    visible: cardWrap.isCurrent
                                    anchors.top: parent.top
                                    anchors.right: parent.right
                                    anchors.margins: 4
                                    width: liveLbl.implicitWidth + 10
                                    height: 18
                                    radius: 9
                                    color: MdlTheme.neonCyan

                                    Text {
                                        id: liveLbl
                                        anchors.centerIn: parent
                                        text: "LIVE"
                                        font.pixelSize: 9
                                        font.weight: Font.Bold
                                        color: "#0B0F19"
                                    }
                                }
                            }

                            Text {
                                Layout.fillWidth: true
                                text: cardWrap.title
                                elide: Text.ElideRight
                                horizontalAlignment: Text.AlignHCenter
                                font.pixelSize: 12
                                font.weight: cardWrap.isCurrent ? Font.Bold : Font.Medium
                                color: cardWrap.isCurrent ? MdlTheme.neonCyan : MdlTheme.textPrimary
                            }
                        }
                    }
                }
            }
        }
    }
}
