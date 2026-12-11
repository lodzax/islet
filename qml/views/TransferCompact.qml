import QtQuick
import Islet

// Compact live activity while something copies or downloads: kind glyph on
// the left, progress ring on the right.
ModeView {
    id: view

    property real islandHeight: 32
    readonly property real value: Transfers.progress
    readonly property color accent: Transfers.kind === "download" ? "#0a84ff"
                                  : Transfers.kind === "transfer" ? "#30d158" : "#ffffff"

    height: islandHeight

    Glyph {
        x: 12
        anchors.verticalCenter: parent.verticalCenter
        width: Math.round(view.islandHeight * 0.46)
        height: width
        strokeWidth: 2.4
        name: Transfers.kind === "download" ? "arrowDown" : Transfers.kind === "transfer" ? "phone" : "copy"
        color: view.accent
    }

    Row {
        anchors.right: parent.right
        anchors.rightMargin: 11
        anchors.verticalCenter: parent.verticalCenter
        spacing: 6

        Text {
            anchors.verticalCenter: parent.verticalCenter
            visible: view.value >= 0
            text: Math.round(view.value * 100) + "%"
            color: Qt.rgba(1, 1, 1, 0.85)
            font.family: "Inter"
            font.pixelSize: 11
            font.weight: Font.DemiBold
            font.features: ({ "tnum": 1 })
        }
        ProgressRing {
            anchors.verticalCenter: parent.verticalCenter
            width: Math.round(view.islandHeight * 0.53)
            height: width
            value: view.value
            color: view.accent
        }
    }
}
