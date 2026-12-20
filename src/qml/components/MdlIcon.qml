// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

Canvas {
    id: root

    property string name: ""
    property color color: MdlTheme.textPrimary
    property int iconSize: 18

    implicitWidth: iconSize
    implicitHeight: iconSize
    width: iconSize
    height: iconSize
    antialiasing: true

    onNameChanged: requestPaint()
    onColorChanged: requestPaint()
    onAvailableChanged: if (available) requestPaint()
    onVisibleChanged: if (visible) requestPaint()
    Component.onCompleted: requestPaint()

    onPaint: {
        const ctx = getContext("2d")
        ctx.reset()
        ctx.clearRect(0, 0, width, height)

        const s = width / 24.0
        ctx.scale(s, s)
        ctx.strokeStyle = root.color.toString()
        ctx.fillStyle = root.color.toString()
        ctx.lineWidth = 2.0
        ctx.lineCap = "round"
        ctx.lineJoin = "round"

        switch (root.name) {
        case "play":
            ctx.beginPath()
            ctx.moveTo(7, 4.5)
            ctx.lineTo(19.5, 12)
            ctx.lineTo(7, 19.5)
            ctx.closePath()
            ctx.fill()
            break
        case "pause":
            ctx.fillRect(6, 4.5, 4.2, 15)
            ctx.fillRect(13.8, 4.5, 4.2, 15)
            break
        case "stop":
            ctx.beginPath()
            ctx.roundedRect(6, 6, 12, 12, 2, 2)
            ctx.fill()
            break
        case "prev":
            ctx.fillRect(5, 5, 2.5, 14)
            ctx.beginPath()
            ctx.moveTo(18.5, 5.5)
            ctx.lineTo(9, 12)
            ctx.lineTo(18.5, 18.5)
            ctx.closePath()
            ctx.fill()
            break
        case "next":
            ctx.fillRect(16.5, 5, 2.5, 14)
            ctx.beginPath()
            ctx.moveTo(5.5, 5.5)
            ctx.lineTo(15, 12)
            ctx.lineTo(5.5, 18.5)
            ctx.closePath()
            ctx.fill()
            break
        case "seek-back":
            ctx.beginPath()
            ctx.moveTo(11.5, 6)
            ctx.lineTo(4, 12)
            ctx.lineTo(11.5, 18)
            ctx.closePath()
            ctx.fill()
            ctx.beginPath()
            ctx.moveTo(20, 6)
            ctx.lineTo(12.5, 12)
            ctx.lineTo(20, 18)
            ctx.closePath()
            ctx.fill()
            break
        case "seek-forward":
            ctx.beginPath()
            ctx.moveTo(4, 6)
            ctx.lineTo(11.5, 12)
            ctx.lineTo(4, 18)
            ctx.closePath()
            ctx.fill()
            ctx.beginPath()
            ctx.moveTo(12.5, 6)
            ctx.lineTo(20, 12)
            ctx.lineTo(12.5, 18)
            ctx.closePath()
            ctx.fill()
            break
        case "volume":
            ctx.beginPath()
            ctx.moveTo(4, 9.5)
            ctx.lineTo(8.5, 9.5)
            ctx.lineTo(13.5, 5)
            ctx.lineTo(13.5, 19)
            ctx.lineTo(8.5, 14.5)
            ctx.lineTo(4, 14.5)
            ctx.closePath()
            ctx.fill()
            ctx.beginPath()
            ctx.arc(13.5, 12, 4.2, -0.7, 0.7)
            ctx.stroke()
            ctx.beginPath()
            ctx.arc(13.5, 12, 7.2, -0.75, 0.75)
            ctx.stroke()
            break
        case "volume-muted":
            ctx.beginPath()
            ctx.moveTo(4, 9.5)
            ctx.lineTo(8.5, 9.5)
            ctx.lineTo(13.5, 5)
            ctx.lineTo(13.5, 19)
            ctx.lineTo(8.5, 14.5)
            ctx.lineTo(4, 14.5)
            ctx.closePath()
            ctx.fill()
            ctx.beginPath()
            ctx.moveTo(16.5, 9)
            ctx.lineTo(21.5, 15)
            ctx.moveTo(21.5, 9)
            ctx.lineTo(16.5, 15)
            ctx.stroke()
            break
        case "fullscreen":
            ctx.beginPath()
            ctx.moveTo(4, 9); ctx.lineTo(4, 4); ctx.lineTo(9, 4)
            ctx.moveTo(15, 4); ctx.lineTo(20, 4); ctx.lineTo(20, 9)
            ctx.moveTo(20, 15); ctx.lineTo(20, 20); ctx.lineTo(15, 20)
            ctx.moveTo(9, 20); ctx.lineTo(4, 20); ctx.lineTo(4, 15)
            ctx.stroke()
            break
        case "exit-fullscreen":
            ctx.beginPath()
            ctx.moveTo(9, 4); ctx.lineTo(9, 9); ctx.lineTo(4, 9)
            ctx.moveTo(15, 4); ctx.lineTo(15, 9); ctx.lineTo(20, 9)
            ctx.moveTo(20, 15); ctx.lineTo(15, 15); ctx.lineTo(15, 20)
            ctx.moveTo(4, 15); ctx.lineTo(9, 15); ctx.lineTo(9, 20)
            ctx.stroke()
            break
        case "settings":
            ctx.beginPath()
            ctx.arc(12, 12, 3.2, 0, Math.PI * 2)
            ctx.stroke()
            for (let i = 0; i < 8; ++i) {
                const a = (i * Math.PI) / 4.0
                ctx.beginPath()
                ctx.moveTo(12 + Math.cos(a) * 6.2, 12 + Math.sin(a) * 6.2)
                ctx.lineTo(12 + Math.cos(a) * 9.0, 12 + Math.sin(a) * 9.0)
                ctx.stroke()
            }
            ctx.beginPath()
            ctx.arc(12, 12, 6.2, 0, Math.PI * 2)
            ctx.stroke()
            break
        case "menu":
            ctx.beginPath()
            ctx.arc(12, 5.5, 1.8, 0, Math.PI * 2); ctx.fill()
            ctx.beginPath()
            ctx.arc(12, 12, 1.8, 0, Math.PI * 2); ctx.fill()
            ctx.beginPath()
            ctx.arc(12, 18.5, 1.8, 0, Math.PI * 2); ctx.fill()
            break
        case "chevron-up":
            ctx.beginPath()
            ctx.moveTo(6, 15); ctx.lineTo(12, 9); ctx.lineTo(18, 15)
            ctx.stroke()
            break
        case "chevron-down":
            ctx.beginPath()
            ctx.moveTo(6, 9); ctx.lineTo(12, 15); ctx.lineTo(18, 9)
            ctx.stroke()
            break
        case "shuffle":
            ctx.beginPath()
            ctx.moveTo(4, 17); ctx.lineTo(9, 17); ctx.lineTo(15, 7); ctx.lineTo(20, 7)
            ctx.moveTo(17.5, 4.5); ctx.lineTo(20, 7); ctx.lineTo(17.5, 9.5)
            ctx.moveTo(4, 7); ctx.lineTo(9, 7); ctx.lineTo(15, 17); ctx.lineTo(20, 17)
            ctx.moveTo(17.5, 14.5); ctx.lineTo(20, 17); ctx.lineTo(17.5, 19.5)
            ctx.stroke()
            break
        case "repeat":
        case "repeat-one":
            ctx.beginPath()
            ctx.moveTo(17, 4.5); ctx.lineTo(20, 7.5); ctx.lineTo(17, 10.5)
            ctx.moveTo(4, 11); ctx.lineTo(4, 9.5); ctx.arc(7, 9.5, 3, Math.PI, Math.PI * 1.5); ctx.lineTo(20, 7.5)
            ctx.moveTo(7, 19.5); ctx.lineTo(4, 16.5); ctx.lineTo(7, 13.5)
            ctx.moveTo(20, 13); ctx.lineTo(20, 14.5); ctx.arc(17, 14.5, 3, 0, Math.PI * 0.5); ctx.lineTo(4, 16.5)
            ctx.stroke()
            if (root.name === "repeat-one") {
                ctx.beginPath()
                ctx.arc(12, 12, 2.2, 0, Math.PI * 2)
                ctx.fill()
            }
            break
        case "speed":
            ctx.beginPath()
            ctx.arc(12, 14, 8, Math.PI, 0)
            ctx.stroke()
            ctx.beginPath()
            ctx.moveTo(12, 14); ctx.lineTo(16.5, 9.5)
            ctx.stroke()
            ctx.beginPath()
            ctx.arc(12, 14, 1.8, 0, Math.PI * 2)
            ctx.fill()
            break
        case "mini":
            ctx.strokeRect(3.5, 5, 17, 14)
            ctx.fillRect(11.5, 11.5, 6.5, 5)
            break
        case "expand":
            ctx.beginPath()
            ctx.moveTo(14, 4.5); ctx.lineTo(19.5, 4.5); ctx.lineTo(19.5, 10)
            ctx.moveTo(19.5, 4.5); ctx.lineTo(13, 11)
            ctx.moveTo(10, 19.5); ctx.lineTo(4.5, 19.5); ctx.lineTo(4.5, 14)
            ctx.moveTo(4.5, 19.5); ctx.lineTo(11, 13)
            ctx.stroke()
            break
        case "folder-open":
            ctx.beginPath()
            ctx.moveTo(3.5, 7.5); ctx.lineTo(9.5, 7.5); ctx.lineTo(11.5, 9.5); ctx.lineTo(20.5, 9.5)
            ctx.lineTo(20.5, 18.5); ctx.lineTo(3.5, 18.5); ctx.closePath()
            ctx.stroke()
            break
        case "power":
            ctx.beginPath()
            ctx.arc(12, 13, 6.8, -0.95, Math.PI + 0.95)
            ctx.stroke()
            ctx.beginPath()
            ctx.moveTo(12, 4.5); ctx.lineTo(12, 12.5)
            ctx.stroke()
            break
        case "subtitles":
            ctx.beginPath()
            ctx.roundedRect(3, 5.5, 18, 13, 2.5, 2.5)
            ctx.stroke()
            ctx.beginPath()
            ctx.moveTo(6.5, 11); ctx.lineTo(11, 11)
            ctx.moveTo(13, 11); ctx.lineTo(17.5, 11)
            ctx.moveTo(6.5, 14.5); ctx.lineTo(14.5, 14.5)
            ctx.stroke()
            break
        case "channels":
            ctx.beginPath()
            ctx.roundedRect(3.5, 4, 7, 7, 1.5, 1.5)
            ctx.roundedRect(13.5, 4, 7, 7, 1.5, 1.5)
            ctx.roundedRect(3.5, 13.5, 7, 7, 1.5, 1.5)
            ctx.roundedRect(13.5, 13.5, 7, 7, 1.5, 1.5)
            ctx.stroke()
            break
        case "now-playing":
            ctx.beginPath()
            ctx.moveTo(4, 7); ctx.lineTo(20, 7)
            ctx.moveTo(11, 12); ctx.lineTo(20, 12)
            ctx.moveTo(11, 17); ctx.lineTo(20, 17)
            ctx.stroke()
            ctx.beginPath()
            ctx.moveTo(4, 11); ctx.lineTo(9, 14.5); ctx.lineTo(4, 18); ctx.closePath()
            ctx.fill()
            break
        case "recent":
            ctx.beginPath()
            ctx.arc(12, 12, 8, 0, Math.PI * 2)
            ctx.stroke()
            ctx.beginPath()
            ctx.moveTo(12, 7.5); ctx.lineTo(12, 12); ctx.lineTo(15.5, 14)
            ctx.stroke()
            break
        case "frequent":
            ctx.fillRect(4.5, 14, 3, 6)
            ctx.fillRect(10.5, 9.5, 3, 10.5)
            ctx.fillRect(16.5, 5, 3, 15)
            break
        case "albums":
            ctx.beginPath()
            ctx.roundedRect(4, 4, 16, 16, 2.5, 2.5)
            ctx.stroke()
            ctx.beginPath()
            ctx.arc(12, 12, 3.8, 0, Math.PI * 2)
            ctx.stroke()
            ctx.beginPath()
            ctx.arc(12, 12, 1.2, 0, Math.PI * 2)
            ctx.fill()
            break
        case "artists":
            ctx.beginPath()
            ctx.arc(12, 8.2, 3.6, 0, Math.PI * 2)
            ctx.stroke()
            ctx.beginPath()
            ctx.arc(12, 20, 7, Math.PI * 1.15, Math.PI * 1.85)
            ctx.stroke()
            break
        case "tracks":
            ctx.beginPath()
            ctx.moveTo(10, 16.5); ctx.lineTo(10, 6); ctx.lineTo(19, 4.5); ctx.lineTo(19, 14.5)
            ctx.stroke()
            ctx.beginPath()
            ctx.arc(7.5, 17, 2.5, 0, Math.PI * 2); ctx.fill()
            ctx.beginPath()
            ctx.arc(16.5, 15, 2.5, 0, Math.PI * 2); ctx.fill()
            break
        case "radio":
            ctx.beginPath()
            ctx.roundedRect(3.5, 8.5, 17, 11.5, 2, 2)
            ctx.stroke()
            ctx.beginPath()
            ctx.moveTo(6.5, 8.5); ctx.lineTo(16, 4)
            ctx.stroke()
            ctx.beginPath()
            ctx.arc(9, 14.2, 2.6, 0, Math.PI * 2)
            ctx.stroke()
            ctx.beginPath()
            ctx.moveTo(14.5, 12.5); ctx.lineTo(17.5, 12.5)
            ctx.moveTo(14.5, 15.8); ctx.lineTo(17.5, 15.8)
            ctx.stroke()
            break
        case "genre-star":
            ctx.beginPath()
            ctx.arc(12, 12, 8.5, 0, Math.PI * 2)
            ctx.stroke()
            ctx.beginPath()
            for (let i = 0; i < 5; ++i) {
                const outerA = -Math.PI / 2 + i * (2 * Math.PI / 5)
                const innerA = outerA + Math.PI / 5
                const ox = 12 + Math.cos(outerA) * 5.2
                const oy = 12 + Math.sin(outerA) * 5.2
                const ix = 12 + Math.cos(innerA) * 2.2
                const iy = 12 + Math.sin(innerA) * 2.2
                if (i === 0) ctx.moveTo(ox, oy)
                else ctx.lineTo(ox, oy)
                ctx.lineTo(ix, iy)
            }
            ctx.closePath()
            ctx.fill()
            break
        case "drive":
            ctx.beginPath()
            ctx.roundedRect(3.5, 6.5, 17, 11, 2, 2)
            ctx.stroke()
            ctx.beginPath()
            ctx.moveTo(3.5, 13.5); ctx.lineTo(20.5, 13.5)
            ctx.stroke()
            ctx.beginPath()
            ctx.arc(17, 15.5, 1.1, 0, Math.PI * 2)
            ctx.fill()
            break
        }
    }
}
