import QtQuick
import Islet

// Brief "new song" card shown when the track changes.
ModeView {
    id: view

    implicitWidth: 352
    implicitHeight: 66

    RoundImage {
        id: art
        x: 12
        anchors.verticalCenter: parent.verticalCenter
        width: 42
        height: 42
        radius: 10
        source: Mpris.artUrl
        tint: Mpris.artColor
    }

    Column {
        anchors.left: art.right
        anchors.leftMargin: 11
        anchors.right: bars.left
        anchors.rightMargin: 12
        anchors.verticalCenter: parent.verticalCenter
        spacing: 1

        Text {
            width: parent.width
            text: Mpris.title
            elide: Text.ElideRight
            color: "white"
            font.family: "Inter"
            font.pixelSize: 14
            font.weight: Font.DemiBold
        }
        Text {
            width: parent.width
            text: Mpris.artist || Mpris.identity
            elide: Text.ElideRight
            color: Qt.rgba(1, 1, 1, 0.6)
            font.family: "Inter"
            font.pixelSize: 12
        }
    }

    Bars {
        id: bars
        anchors.right: parent.right
        anchors.rightMargin: 17
        anchors.verticalCenter: parent.verticalCenter
        height: 17
        count: 5
        barWidth: 2.6
        gap: 2
        color: Mpris.artColor
        active: Mpris.playing && view.shown
    }
}
