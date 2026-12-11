import QtQuick
import Islet

// Transfers tab: every running copy, move, phone transfer and download.
Item {
    id: page

    readonly property var jobs: Transfers.jobs.slice(0, 3)

    implicitWidth: 380
    implicitHeight: 28 + Math.max(1, jobs.length) * 44 + 10

    Column {
        x: 12
        y: 28
        width: parent.width - 24
        spacing: 2

        Repeater {
            model: page.jobs
            Item {
                id: row
                required property var modelData
                width: parent.width
                height: 42

                readonly property bool known: modelData.percent >= 0
                readonly property string accent: modelData.kind === "download" ? "#0a84ff"
                                               : modelData.kind === "transfer" ? "#30d158" : "#ffffff"
                readonly property string badgeColor: accent === "#ffffff" ? "#636366" : accent

                Rectangle {
                    anchors.fill: parent
                    radius: 12
                    color: "white"
                    opacity: rowMa.containsMouse ? 0.07 : 0
                }

                Item {
                    id: iconBox
                    x: 6
                    anchors.verticalCenter: parent.verticalCenter
                    width: 30
                    height: 30
                    Image {
                        anchors.fill: parent
                        source: row.modelData.icon
                        sourceSize: Qt.size(60, 60)
                        visible: row.modelData.icon !== ""
                        asynchronous: true
                    }
                    Rectangle {
                        x: parent.width - 12
                        y: parent.height - 12
                        width: 15
                        height: 15
                        radius: 7.5
                        color: row.badgeColor
                        border.color: "black"
                        border.width: 1.5
                        Glyph {
                            anchors.centerIn: parent
                            width: 9
                            height: 9
                            strokeWidth: 3
                            name: row.modelData.kind === "download" ? "arrowDown"
                                : row.modelData.kind === "transfer" ? "phone" : "copy"
                            color: "white"
                        }
                    }
                }

                Text {
                    id: nameText
                    anchors.left: iconBox.right
                    anchors.leftMargin: 10
                    anchors.right: pct.left
                    anchors.rightMargin: 8
                    y: 4
                    text: row.modelData.name
                    elide: Text.ElideMiddle
                    color: "white"
                    font.family: "Inter"
                    font.pixelSize: 12
                    font.weight: Font.DemiBold
                }
                Text {
                    anchors.left: nameText.left
                    anchors.right: pct.left
                    anchors.rightMargin: 8
                    anchors.top: nameText.bottom
                    anchors.topMargin: 1
                    text: row.modelData.detail !== "" ? row.modelData.title + " · " + row.modelData.detail : row.modelData.title
                    elide: Text.ElideRight
                    color: Qt.rgba(1, 1, 1, 0.55)
                    font.family: "Inter"
                    font.pixelSize: 10
                    font.features: ({ "tnum": 1 })
                }
                Text {
                    id: pct
                    anchors.right: parent.right
                    anchors.rightMargin: 8
                    y: 5
                    text: row.known ? row.modelData.percent + "%" : ""
                    color: Qt.rgba(1, 1, 1, 0.8)
                    font.family: "Inter"
                    font.pixelSize: 11
                    font.weight: Font.DemiBold
                    font.features: ({ "tnum": 1 })
                }

                // bar
                Item {
                    anchors.left: nameText.left
                    anchors.right: parent.right
                    anchors.rightMargin: 8
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: 4
                    height: 3.5
                    clip: true

                    Rectangle {
                        anchors.fill: parent
                        radius: height / 2
                        color: Qt.rgba(1, 1, 1, 0.16)
                    }
                    Rectangle {
                        visible: row.known
                        height: parent.height
                        radius: height / 2
                        width: Math.max(height, parent.width * row.modelData.percent / 100)
                        color: row.accent
                        Behavior on width { NumberAnimation { duration: 300; easing.type: Easing.OutCubic } }
                    }
                    Rectangle { // unknown size: a sliding highlight
                        visible: !row.known
                        height: parent.height
                        radius: height / 2
                        width: parent.width * 0.3
                        color: row.accent
                        NumberAnimation on x {
                            from: -parent.width * 0.3
                            to: parent.width
                            duration: 1300
                            loops: Animation.Infinite
                            running: !row.known && row.visible
                        }
                    }
                }

                MouseArea {
                    id: rowMa
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: row.modelData.path ? Qt.PointingHandCursor : Qt.ArrowCursor
                    onClicked: Transfers.reveal(row.modelData.path)
                }
            }
        }
    }

    Text {
        visible: page.jobs.length === 0
        anchors.horizontalCenter: parent.horizontalCenter
        y: 44
        text: qsTr("No transfers")
        color: Qt.rgba(1, 1, 1, 0.45)
        font.family: "Inter"
        font.pixelSize: 11
    }
}
