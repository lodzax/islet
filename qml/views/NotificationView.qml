import QtQuick
import Islet

ModeView {
    id: view

    // { appName, summary, body, picture, icon, urgency }
    property var notification: null
    property int queued: 0

    readonly property var n: notification || ({})
    readonly property bool hasPicture: !!n.picture

    implicitWidth: 388
    implicitHeight: Math.max(72, textCol.implicitHeight + 26)

    // Picture (avatar / cover) with the app icon as a badge, or just the app icon.
    Item {
        id: lead
        x: 15
        y: 14
        width: 38
        height: 38

        RoundImage {
            anchors.fill: parent
            visible: view.hasPicture
            source: view.n.picture || ""
            radius: 10
            placeholderGlyph: "bell"
        }
        Image {
            anchors.fill: parent
            visible: !view.hasPicture
            source: view.n.icon || ""
            sourceSize: Qt.size(88, 88)
            smooth: true
            asynchronous: true
        }
        Image {
            visible: view.hasPicture
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.margins: -3
            width: 17
            height: 17
            source: view.hasPicture ? (view.n.icon || "") : ""
            sourceSize: Qt.size(40, 40)
            smooth: true
            asynchronous: true
        }
    }

    Column {
        id: textCol
        anchors.left: lead.right
        anchors.leftMargin: 12
        anchors.right: parent.right
        anchors.rightMargin: 17
        y: 12
        spacing: 1

        Item {
            width: parent.width
            height: appLabel.implicitHeight
            Text {
                id: appLabel
                anchors.left: parent.left
                anchors.right: when.left
                anchors.rightMargin: 8
                text: view.n.appName || ""
                elide: Text.ElideRight
                color: Qt.rgba(1, 1, 1, 0.5)
                font.family: "Inter"
                font.pixelSize: 10
                font.weight: Font.Medium
            }
            Text {
                id: when
                anchors.right: parent.right
                text: view.queued > 0 ? qsTr("now · +%1").arg(view.queued) : qsTr("now")
                color: Qt.rgba(1, 1, 1, 0.5)
                font.family: "Inter"
                font.pixelSize: 10
            }
        }
        Text {
            width: parent.width
            text: view.n.summary || ""
            visible: text.length > 0
            elide: Text.ElideRight
            maximumLineCount: 1
            color: view.n.urgency === 2 ? "#ff6961" : "white"
            font.family: "Inter"
            font.pixelSize: 13
            font.weight: Font.DemiBold
        }
        Text {
            width: parent.width
            text: view.n.body || ""
            visible: text.length > 0
            wrapMode: Text.Wrap
            elide: Text.ElideRight
            maximumLineCount: 2
            color: Qt.rgba(1, 1, 1, 0.72)
            font.family: "Inter"
            font.pixelSize: 12
            lineHeight: 1.08
        }
    }
}
