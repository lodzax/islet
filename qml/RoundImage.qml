import QtQuick
import QtQuick.Effects

// Album art / avatar with continuous rounded corners and a tasteful
// placeholder while nothing is loaded.
Item {
    id: root

    property url source
    property real radius: 8
    property string placeholderGlyph: "music"
    property color tint: "#3a3a3c"

    readonly property bool ready: img.status === Image.Ready

    Rectangle {
        anchors.fill: parent
        radius: root.radius
        visible: !root.ready
        gradient: Gradient {
            GradientStop { position: 0; color: Qt.lighter(root.tint, 1.25) }
            GradientStop { position: 1; color: Qt.darker(root.tint, 1.4) }
        }
        Glyph {
            anchors.centerIn: parent
            width: parent.width * 0.5
            height: width
            name: root.placeholderGlyph
            color: Qt.rgba(1, 1, 1, 0.75)
        }
    }

    Image {
        id: img
        anchors.fill: parent
        source: root.source
        fillMode: Image.PreserveAspectCrop
        sourceSize: Qt.size(256, 256)
        asynchronous: true
        smooth: true
        mipmap: true
        cache: true
        visible: false
    }

    Item {
        id: mask
        anchors.fill: parent
        layer.enabled: true
        layer.smooth: true
        visible: false
        Rectangle {
            anchors.fill: parent
            radius: root.radius
            color: "black"
        }
    }

    MultiEffect {
        anchors.fill: parent
        source: img
        visible: root.ready
        maskEnabled: true
        maskSource: mask
        maskThresholdMin: 0.5
        maskSpreadAtMin: 1.0
        opacity: root.ready ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: 220 } }
    }
}
