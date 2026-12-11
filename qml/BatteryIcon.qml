import QtQuick

Item {
    id: root

    property real level: 1 // 0..1
    property bool charging: false
    property color fillColor: charging ? "#32d74b" : level <= 0.2 ? "#ff453a" : "white"

    implicitWidth: 27
    implicitHeight: 13

    Rectangle {
        id: shell
        width: parent.width - 3
        height: parent.height
        radius: height * 0.3
        color: "transparent"
        border.color: Qt.rgba(1, 1, 1, 0.42)
        border.width: 1
    }
    Rectangle {
        x: shell.width + 1
        anchors.verticalCenter: parent.verticalCenter
        width: 1.8
        height: parent.height * 0.38
        radius: 1
        color: Qt.rgba(1, 1, 1, 0.42)
    }
    Rectangle {
        x: 2
        y: 2
        height: parent.height - 4
        width: Math.max(2, (shell.width - 4) * Math.max(0, Math.min(1, root.level)))
        radius: height * 0.28
        color: root.fillColor
        Behavior on width { NumberAnimation { duration: 400; easing.type: Easing.OutCubic } }
        Behavior on color { ColorAnimation { duration: 300 } }
    }
    Glyph {
        anchors.centerIn: shell
        width: parent.height * 0.95
        height: width
        name: "bolt"
        color: root.level > 0.45 ? "black" : "white"
        visible: root.charging
    }
}
