import QtQuick
import Islet

// Brief confirmation after a download/copy/phone transfer finishes.
ModeView {
    id: view

    property real islandHeight: 32
    property var job: null

    implicitWidth: Math.min(380, Math.max(220, content.implicitWidth + 32))
    height: islandHeight

    Row {
        id: content
        anchors.centerIn: parent
        spacing: 7

        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            width: 16
            height: 16
            radius: 8
            color: "#30d158"
            Glyph {
                anchors.centerIn: parent
                width: 11
                height: 11
                strokeWidth: 3
                name: "check"
                color: "black"
            }
        }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: view.job ? view.job.title : ""
            color: "white"
            font.family: "Inter"
            font.pixelSize: 12
            font.weight: Font.DemiBold
        }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            width: Math.min(implicitWidth, 230)
            text: view.job ? view.job.name : ""
            elide: Text.ElideMiddle
            color: Qt.rgba(1, 1, 1, 0.6)
            font.family: "Inter"
            font.pixelSize: 12
        }
    }
}
