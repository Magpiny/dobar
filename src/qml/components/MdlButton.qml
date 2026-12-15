// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls as QQC2

Item {
    id: root

    property string text: ""
    property string iconName: ""
    property int iconSize: 18
    property string tooltipText: ""
    property string variant: "secondary" // "primary" | "secondary" | "ghost" | "danger"
    property bool active: false
    property bool compact: false
    property int radius: MdlTheme.radiusSm

    signal clicked()

    readonly property bool iconOnly: iconName.length > 0 && text.length === 0
    readonly property color fgColor: {
        if (root.variant === "primary") {
            return MdlTheme.accentText
        }
        if (root.variant === "danger") {
            return "#F8FAFC"
        }
        return root.active ? MdlTheme.accent : MdlTheme.textPrimary
    }

    implicitHeight: compact ? 30 : 34
    implicitWidth: iconOnly
                   ? (compact ? 32 : 36)
                   : Math.max(compact ? 32 : 64, contentRow.implicitWidth + (compact ? 16 : 28))

    Rectangle {
        id: bg
        anchors.fill: parent
        radius: root.radius
        scale: tapArea.pressed ? 0.96 : 1.0
        color: {
            if (root.variant === "primary") {
                return hoverArea.hovered ? MdlTheme.accentHover : MdlTheme.accent
            }
            if (root.variant === "danger") {
                return MdlTheme.danger
            }
            if (root.variant === "ghost") {
                if (root.active) {
                    return Qt.alpha(MdlTheme.accent, 0.18)
                }
                return tapArea.pressed ? MdlTheme.pressedOverlay : (hoverArea.hovered ? MdlTheme.hoverOverlay : "transparent")
            }
            return root.active ? Qt.alpha(MdlTheme.accent, 0.18) : MdlTheme.surface
        }
        border.width: (root.variant === "secondary" || root.variant === "primary" || root.active) ? 1 : 0
        border.color: root.variant === "primary"
                      ? Qt.alpha(MdlTheme.neonCyan, 0.7)
                      : (root.active ? MdlTheme.accent : MdlTheme.border)

        Behavior on scale { NumberAnimation { duration: MdlTheme.animMicro; easing.type: Easing.OutExpo } }
        Behavior on color { ColorAnimation { duration: MdlTheme.animMicro } }

        Rectangle {
            visible: root.variant === "secondary"
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: root.radius
            anchors.rightMargin: root.radius
            height: 1
            color: MdlTheme.specularTop
        }

        Rectangle {
            anchors.fill: parent
            radius: root.radius
            visible: root.variant === "secondary" && (hoverArea.hovered || tapArea.pressed)
            color: tapArea.pressed ? MdlTheme.pressedOverlay : MdlTheme.hoverOverlay
        }

        Row {
            id: contentRow
            anchors.centerIn: parent
            spacing: 6

            MdlIcon {
                visible: root.iconName.length > 0
                name: root.iconName
                iconSize: root.iconSize
                color: root.fgColor
                anchors.verticalCenter: parent.verticalCenter
            }

            Text {
                id: label
                visible: root.text.length > 0
                text: root.text
                font.pixelSize: 13
                font.weight: root.variant === "primary" ? Font.DemiBold : Font.Medium
                color: root.fgColor
                elide: Text.ElideRight
                anchors.verticalCenter: parent.verticalCenter
            }
        }
    }

    QQC2.ToolTip {
        visible: hoverArea.hovered && root.tooltipText.length > 0 && !tapArea.pressed
        delay: 350
        text: root.tooltipText
        padding: 6
        contentItem: Text {
            text: root.tooltipText
            font.pixelSize: 12
            color: MdlTheme.textPrimary
        }
        background: Rectangle {
            radius: MdlTheme.radiusSm
            color: MdlTheme.surfaceElev
            border.width: 1
            border.color: MdlTheme.border
        }
    }

    HoverHandler {
        id: hoverArea
        cursorShape: Qt.PointingHandCursor
    }

    TapHandler {
        id: tapArea
        onTapped: root.clicked()
    }
}
