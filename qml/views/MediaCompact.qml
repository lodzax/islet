import QtQuick
import Islet

// Compact "Now Playing": artwork on the left, waveform on the right, the
// middle left empty like the real thing.
ModeView {
    id: view

    property real islandHeight: 32

    implicitWidth: 300
    implicitHeight: islandHeight

    RoundImage {
        id: art
        x: 10
        anchors.verticalCenter: parent.verticalCenter
        width: Math.round(view.islandHeight * 0.62)
        height: width
        radius: width * 0.28
        source: Mpris.artUrl
        tint: Mpris.artColor
    }

    Bars {
        anchors.right: parent.right
        anchors.rightMargin: 12
        anchors.verticalCenter: parent.verticalCenter
        height: Math.round(view.islandHeight * 0.46)
        count: 5
        barWidth: 2.3
        gap: 1.9
        color: Mpris.artColor
        active: Mpris.playing && view.shown
    }
}
