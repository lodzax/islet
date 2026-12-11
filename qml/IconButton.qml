import QtQuick

Item {
    id: b

    property string glyph: "play"
    property real glyphSize: 22
    property bool mirror: false
    property bool active: true

    signal clicked

    implicitWidth: 42
    implicitHeight: 42

    Rectangle {
        anchors.fill: parent
        radius: width / 2
        color: "white"
        opacity: !b.active ? 0 : ma.pressed ? 0.2 : ma.containsMouse ? 0.1 : 0
        Behavior on opacity { NumberAnimation { duration: 140 } }
    }

    Glyph {
        anchors.centerIn: parent
        width: b.glyphSize
        height: b.glyphSize
        name: b.glyph
        mirror: b.mirror
        color: b.active ? "white" : Qt.rgba(1, 1, 1, 0.28)
        scale: ma.pressed ? 0.84 : 1
        Behavior on scale { NumberAnimation { duration: 180; easing.type: Easing.OutBack } }
    }

    MouseArea {
        id: ma
        anchors.fill: parent
        hoverEnabled: true
        enabled: b.active
        cursorShape: Qt.PointingHandCursor
        onClicked: b.clicked()
    }
}
