// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtMultimedia as Multimedia

Multimedia.VideoOutput {
    id: qtOut
    anchors.fill: parent
    fillMode: Multimedia.VideoOutput.PreserveAspectFit
    Component.onCompleted: Dobar.setVideoSink(qtOut.videoSink)
    Component.onDestruction: Dobar.setVideoSink(null)
}
