// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls as QQC2

QQC2.Slider {
    id: root

    implicitHeight: 22
    hoverEnabled: true
    live: true
    snapMode: QQC2.Slider.NoSnap

    background: Rectangle {
        x: root.leftPadding
        y: root.topPadding + root.availableHeight / 2 - height / 2
        width: root.availableWidth
        height: root.hovered || root.pressed ? 6 : 4
        radius: height / 2
        color: Qt.alpha(MdlTheme.textMuted, 0.25)

        Behavior on height { NumberAnimation { duration: MdlTheme.animMicro; easing.type: Easing.OutExpo } }

        Rectangle {
            width: root.visualPosition * parent.width
            height: parent.height
            radius: parent.radius
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: MdlTheme.themeId === "dobar_neon" ? MdlTheme.neonCyan : MdlTheme.accent }
                GradientStop { position: 0.55; color: MdlTheme.themeId === "dobar_neon" ? MdlTheme.neonMagenta : MdlTheme.accent }
                GradientStop { position: 1.0; color: MdlTheme.themeId === "dobar_neon" ? MdlTheme.neonCoral : MdlTheme.accentHover }
            }
        }
    }

    handle: Rectangle {
        x: root.leftPadding + root.visualPosition * (root.availableWidth - width)
        y: root.topPadding + root.availableHeight / 2 - height / 2
        width: root.hovered || root.pressed ? 14 : 10
        height: width
        radius: width / 2
        color: MdlTheme.themeId === "dobar_neon" ? MdlTheme.neonCyan : MdlTheme.accent
        border.width: 2
        border.color: MdlTheme.canvas
        opacity: root.enabled ? 1.0 : 0.42

        Behavior on width { NumberAnimation { duration: MdlTheme.animMicro; easing.type: Easing.OutExpo } }
    }
}
