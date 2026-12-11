import QtQuick
import Islet

// Volume / brightness / microphone / keyboard feedback, plus plain text
// messages (layout switched, Wi-Fi toggled...).
ModeView {
    id: view

    // { kind, icon, percent, max, text }
    property var osd: ({ kind: "volume", icon: "", percent: 0, max: 100, text: "" })
    property real islandHeight: 36

    readonly property bool hasBar: osd.kind !== "text"
    readonly property real maxPercent: Math.max(100, osd.max || 100)
    readonly property real ratio: Math.max(0, Math.min(1, (osd.percent || 0) / maxPercent))
    readonly property bool boosted: (osd.percent || 0) > 100

    readonly property string glyph: {
        switch (osd.kind) {
        case "volume":
            return osd.percent <= 0 ? "speaker0" : osd.percent < 34 ? "speaker1" : osd.percent < 67 ? "speaker2" : "speaker3"
        case "mic":
            return osd.percent <= 0 ? "micOff" : "mic"
        case "brightness":
            return "sun"
        case "keyboard":
            return "keyboard"
        default:
            return ""
        }
    }

    implicitWidth: hasBar ? 292 : Math.min(370, Math.max(228, label.implicitWidth + 70))
    implicitHeight: islandHeight

    // leading symbol (vector glyph, or the themed icon Plasma asked for)
    Item {
        id: lead
        x: 14
        anchors.verticalCenter: parent.verticalCenter
        width: 17
        height: 17

        Glyph {
            anchors.fill: parent
            visible: view.glyph !== ""
            name: view.glyph || "info"
            color: "white"
            strokeWidth: 2
        }
        Image {
            anchors.fill: parent
            visible: view.glyph === ""
            source: view.glyph === "" && view.osd.icon ? "image://icon/" + encodeURIComponent(view.osd.icon) : ""
            sourceSize: Qt.size(40, 40)
            smooth: true
        }
    }

    // level track
    Item {
        visible: view.hasBar
        anchors.left: lead.right
        anchors.leftMargin: 12
        anchors.right: pct.left
        anchors.rightMargin: 10
        anchors.verticalCenter: parent.verticalCenter
        height: 5

        Rectangle {
            anchors.fill: parent
            radius: height / 2
            color: Qt.rgba(1, 1, 1, 0.16)
        }
        Rectangle {
            width: Math.max(height, parent.width * view.ratio)
            height: parent.height
            radius: height / 2
            color: view.boosted ? "#ff9f0a" : "white"
            opacity: view.ratio > 0 ? 1 : 0
            Behavior on width { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }
            Behavior on color { ColorAnimation { duration: 200 } }
        }
    }

    Text {
        id: pct
        visible: view.hasBar
        anchors.right: parent.right
        anchors.rightMargin: 14
        anchors.verticalCenter: parent.verticalCenter
        width: 28
        horizontalAlignment: Text.AlignRight
        text: Math.round(view.osd.percent || 0)
        color: Qt.rgba(1, 1, 1, 0.7)
        font.family: "Inter"
        font.pixelSize: 12
        font.weight: Font.DemiBold
        font.features: ({ "tnum": 1 })
    }

    Text {
        id: label
        visible: !view.hasBar
        anchors.left: lead.right
        anchors.leftMargin: 10
        anchors.right: parent.right
        anchors.rightMargin: 16
        anchors.verticalCenter: parent.verticalCenter
        text: view.osd.text || ""
        elide: Text.ElideRight
        color: "white"
        font.family: "Inter"
        font.pixelSize: 12
        font.weight: Font.DemiBold
    }
}
