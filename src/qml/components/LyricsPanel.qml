// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

Item {
    id: root

    property bool centeredStyle: true
    property color activeTextColor: "#FBF9F5"
    property color inactiveTextColor: Qt.rgba(0.95, 0.93, 0.90, 0.62)
    property bool userScrolling: false

    Timer {
        id: resumeAutoScrollTimer
        interval: 4000
        repeat: false
        onTriggered: {
            root.userScrolling = false
            root.scrollToActiveLine()
        }
    }

    NumberAnimation {
        id: smoothScrollAnim
        target: lyricsList
        property: "contentY"
        duration: 420
        easing.type: Easing.OutCubic
    }

    function scrollToActiveLine() {
        const idx = Dobar.lyrics.activeLineIndex
        if (idx < 0 || root.userScrolling || lyricsList.height <= 0) {
            return
        }
        const item = lyricsList.itemAtIndex(idx)
        let targetY = 0
        if (item) {
            targetY = item.y - (lyricsList.height * 0.42) + (item.height * 0.5)
        } else {
            // Fallback when target delegate hasn't been materialized yet
            lyricsList.positionViewAtIndex(idx, ListView.Center)
            return
        }
        const maxY = Math.max(0, lyricsList.contentHeight - lyricsList.height + lyricsList.bottomMargin)
        const minY = -lyricsList.topMargin
        const clampedY = Math.max(minY, Math.min(maxY, targetY))

        smoothScrollAnim.stop()
        smoothScrollAnim.from = lyricsList.contentY
        smoothScrollAnim.to = clampedY
        smoothScrollAnim.start()
    }

    Connections {
        target: Dobar.lyrics
        function onActiveLineIndexChanged() {
            root.scrollToActiveLine()
        }
        function onLyricsChanged() {
            root.userScrolling = false
            smoothScrollAnim.stop()
            lyricsList.contentY = -lyricsList.topMargin
        }
    }

    ColumnLayout {
        anchors.fill: parent
        visible: !Dobar.lyrics.hasLyrics
        spacing: MdlTheme.space2

        Item { Layout.fillHeight: true }
        Text {
            Layout.alignment: Qt.AlignHCenter
            text: "No lyrics found"
            font.pixelSize: 15
            font.weight: Font.DemiBold
            color: root.activeTextColor
        }
        Text {
            Layout.alignment: Qt.AlignHCenter
            Layout.maximumWidth: Math.min(360, root.width - MdlTheme.space6)
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            text: "Place a matching .lrc file beside your track or embed USLT/LYRICS tags."
            font.pixelSize: 12
            color: root.inactiveTextColor
        }
        Item { Layout.fillHeight: true }
    }

    ListView {
        id: lyricsList
        anchors.fill: parent
        visible: Dobar.lyrics.hasLyrics
        clip: true
        spacing: root.centeredStyle ? 12 : MdlTheme.space2
        topMargin: root.centeredStyle ? Math.round(height * 0.36) : MdlTheme.space4
        bottomMargin: root.centeredStyle ? Math.round(height * 0.48) : MdlTheme.space4
        model: Dobar.lyrics

        onMovementStarted: {
            smoothScrollAnim.stop()
            root.userScrolling = true
            resumeAutoScrollTimer.restart()
        }

        WheelHandler {
            onWheel: {
                smoothScrollAnim.stop()
                root.userScrolling = true
                resumeAutoScrollTimer.restart()
            }
        }

        QQC2.ScrollBar.vertical: QQC2.ScrollBar {
            policy: QQC2.ScrollBar.AsNeeded
        }

        delegate: Item {
            required property int index
            required property var timestampMs
            required property string text
            required property bool isActive
            required property bool isHeader
            required property real progressRatio

            width: lyricsList.width
            height: lyricLabel.implicitHeight + (isHeader ? 14 : (isActive ? 14 : 6))

            // Smooth distance-based vertical fade near top & bottom edges (zero GPU blur cost)
            readonly property real viewportY: y - lyricsList.contentY
            readonly property real edgeFade: {
                if (!root.centeredStyle || lyricsList.height <= 0) {
                    return 1.0
                }
                const topZone = 76.0
                const bottomZone = 104.0
                if (viewportY < topZone) {
                    return Math.max(0.10, Math.min(1.0, viewportY / topZone))
                }
                const distBottom = lyricsList.height - (viewportY + height)
                if (distBottom < bottomZone) {
                    return Math.max(0.10, Math.min(1.0, distBottom / bottomZone))
                }
                return 1.0
            }

            Rectangle {
                anchors.fill: parent
                anchors.leftMargin: MdlTheme.space2
                anchors.rightMargin: MdlTheme.space2
                radius: MdlTheme.radiusMd
                color: isActive
                       ? Qt.alpha(MdlTheme.accent, 0.14)
                       : (lineHover.hovered ? Qt.rgba(1, 1, 1, 0.06) : "transparent")
                Behavior on color { ColorAnimation { duration: 220 } }
            }

            Text {
                id: lyricLabel
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                anchors.leftMargin: MdlTheme.space4
                anchors.rightMargin: MdlTheme.space4
                horizontalAlignment: root.centeredStyle ? Text.AlignHCenter : Text.AlignLeft
                text: parent.text.length > 0 ? parent.text : " "
                wrapMode: Text.WordWrap

                // Active sung line: bolder + slightly bigger, smooth GPU scale transition
                font.pixelSize: parent.isHeader ? 12 : (parent.isActive ? 19 : 15)
                font.weight: parent.isActive ? Font.Bold : (parent.isHeader ? Font.DemiBold : Font.Normal)
                font.letterSpacing: parent.isHeader ? 0.8 : 0.0

                scale: parent.isActive ? 1.04 : 0.98
                transformOrigin: Item.Center
                Behavior on scale { NumberAnimation { duration: 240; easing.type: Easing.OutCubic } }

                color: {
                    if (parent.isHeader) {
                        return Qt.alpha(MdlTheme.accent, 0.88)
                    }
                    return parent.isActive ? root.activeTextColor : root.inactiveTextColor
                }
                Behavior on color { ColorAnimation { duration: 220 } }

                opacity: parent.edgeFade * (parent.isActive ? 1.0 : (parent.isHeader ? 0.78 : 0.62))
                Behavior on opacity { NumberAnimation { duration: 220 } }
            }

            HoverHandler {
                id: lineHover
                cursorShape: (timestampMs >= 0 || progressRatio >= 0) ? Qt.PointingHandCursor : Qt.ArrowCursor
            }
            TapHandler {
                onTapped: {
                    root.userScrolling = false
                    if (timestampMs >= 0) {
                        Dobar.seekMs(timestampMs)
                    } else if (Dobar.durationMs > 0) {
                        // Re-anchor unsynced lyrics directly to the currently sung line!
                        Dobar.lyrics.anchorUnsyncedLine(index, Dobar.positionMs, Dobar.durationMs)
                    }
                }
            }
        }
    }

    // Subtle Live Lyrics Sync Fine-Tune Bar (shifted slightly left for clean Volume popup clearance)
    Rectangle {
        visible: Dobar.lyrics.hasLyrics
        anchors.bottom: parent.bottom
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.horizontalCenterOffset: -36
        anchors.bottomMargin: MdlTheme.space2
        implicitWidth: syncRow.implicitWidth + MdlTheme.space3 * 2
        height: 30
        radius: 15
        color: Qt.alpha(MdlTheme.surfaceElev, 0.80)
        border.width: 1
        border.color: Qt.rgba(1, 1, 1, 0.14)

        RowLayout {
            id: syncRow
            anchors.centerIn: parent
            spacing: 6

            MdlButton {
                text: "−0.5s"
                tooltipText: "Delay lyrics by 0.5s (if lyrics are ahead)"
                compact: true
                variant: "ghost"
                onClicked: Dobar.lyrics.adjustSyncOffsetMs(-500)
            }

            Text {
                text: {
                    const sec = (Dobar.lyrics.syncOffsetMs / 1000.0).toFixed(1)
                    const prefix = Dobar.lyrics.isSynchronized ? "LRC" : "Tap line to sync"
                    return Dobar.lyrics.syncOffsetMs === 0
                           ? prefix
                           : (prefix + " (" + (Dobar.lyrics.syncOffsetMs > 0 ? "+" : "") + sec + "s)")
                }
                font.pixelSize: 11
                color: MdlTheme.textMuted
            }

            MdlButton {
                text: "+0.5s"
                tooltipText: "Advance lyrics by 0.5s (if lyrics are behind)"
                compact: true
                variant: "ghost"
                onClicked: Dobar.lyrics.adjustSyncOffsetMs(500)
            }

            MdlButton {
                visible: Dobar.lyrics.syncOffsetMs !== 0
                text: "Reset"
                compact: true
                variant: "ghost"
                onClicked: Dobar.lyrics.resetSyncOffset()
            }
        }
    }
}
