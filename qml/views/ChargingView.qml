import QtQuick
import Islet

// Plug-in, fully charged and low-battery alerts.
ModeView {
    id: view

    property string kind: "charging" // charging | full | low
    property real islandHeight: 32

    readonly property color accent: kind === "low" ? "#ff453a" : "#32d74b"

    implicitWidth: 292
    implicitHeight: islandHeight

    Row {
        x: 14
        anchors.verticalCenter: parent.verticalCenter
        spacing: 5

        Glyph {
            anchors.verticalCenter: parent.verticalCenter
            width: 14
            height: 14
            name: "bolt"
            color: view.accent
            visible: view.kind !== "low"
        }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: view.kind === "low" ? qsTr("Low Battery") : view.kind === "full" ? qsTr("Fully Charged") : qsTr("Charging")
            color: view.kind === "low" ? view.accent : "white"
            font.family: "Inter"
            font.pixelSize: 12
            font.weight: Font.DemiBold
        }
    }

    Row {
        anchors.right: parent.right
        anchors.rightMargin: 14
        anchors.verticalCenter: parent.verticalCenter
        spacing: 6

        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: Battery.percent + "%"
            color: view.accent
            font.family: "Inter"
            font.pixelSize: 12
            font.weight: Font.DemiBold
            font.features: ({ "tnum": 1 })
        }
        BatteryIcon {
            anchors.verticalCenter: parent.verticalCenter
            width: 24
            height: 11.5
            level: Battery.percent / 100
            charging: view.kind !== "low" && Battery.pluggedIn
            fillColor: view.accent
        }
    }
}
