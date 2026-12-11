import QtQuick
import QtQuick.Shapes
import Islet

// Shelf tab: files dropped on the island wait here to be dragged out again.
// A paired KDE Connect phone in reach appears as a drop target ("AirDrop").
Item {
    id: page

    property bool dropHover: false
    property string dropTarget: ""

    readonly property var phone: Phones.devices.length > 0 ? Phones.devices[0] : null
    readonly property bool phoneHot: phone !== null && dropTarget === "phone:" + phone.id

    implicitWidth: 380
    implicitHeight: 124

    function targetAt(x, y) {
        if (phone && phonePanel.visible) {
            const p = phonePanel.mapFromItem(page, x, y)
            if (p.x >= -4 && p.y >= -4 && p.x <= phonePanel.width + 4 && p.y <= phonePanel.height + 4)
                return "phone:" + phone.id
        }
        return "shelf"
    }

    // ---------------------------------------------------------------- caption
    Text {
        id: caption
        x: 18
        y: 27
        text: Shelf.count === 0 ? qsTr("Shelf") : Shelf.count === 1 ? qsTr("1 item") : qsTr("%1 items").arg(Shelf.count)
        color: "white"
        font.family: "Inter"
        font.pixelSize: 12
        font.weight: Font.DemiBold
    }
    Text {
        anchors.right: listArea.right
        anchors.rightMargin: 4
        anchors.verticalCenter: caption.verticalCenter
        visible: Shelf.count > 0
        text: qsTr("Clear")
        color: clearMa.containsMouse ? "white" : Qt.rgba(1, 1, 1, 0.5)
        font.family: "Inter"
        font.pixelSize: 10
        font.weight: Font.Medium
        MouseArea {
            id: clearMa
            anchors.fill: parent
            anchors.margins: -5
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: Shelf.clear()
        }
    }

    // ---------------------------------------------------------------- files
    Item {
        id: listArea
        x: 12
        y: 44
        width: parent.width - 24 - (phonePanel.visible ? phonePanel.width + 8 : 0)
        height: 70

        readonly property bool hot: page.dropHover && !page.phoneHot

        Shape {
            anchors.fill: parent
            visible: Shelf.count === 0 || listArea.hot
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                fillColor: listArea.hot ? Qt.rgba(0.04, 0.52, 1, 0.14) : "transparent"
                strokeColor: listArea.hot ? "#0a84ff" : Qt.rgba(1, 1, 1, 0.22)
                strokeWidth: 1.5
                strokeStyle: ShapePath.DashLine
                dashPattern: [3, 3]
                PathRectangle {
                    x: 1
                    y: 1
                    width: listArea.width - 2
                    height: listArea.height - 2
                    radius: 14
                }
            }
        }

        Column {
            anchors.centerIn: parent
            visible: Shelf.count === 0
            spacing: 5
            Glyph {
                anchors.horizontalCenter: parent.horizontalCenter
                width: 20
                height: 20
                name: "tray"
                color: listArea.hot ? "#0a84ff" : Qt.rgba(1, 1, 1, 0.45)
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: listArea.hot ? qsTr("Release to keep it here") : qsTr("Drop files here")
                color: listArea.hot ? "white" : Qt.rgba(1, 1, 1, 0.45)
                font.family: "Inter"
                font.pixelSize: 11
            }
        }

        ListView {
            id: list
            anchors.fill: parent
            anchors.leftMargin: 4
            anchors.rightMargin: 4
            orientation: ListView.Horizontal
            interactive: false
            clip: true
            spacing: 2
            model: Shelf.items
            visible: Shelf.count > 0

            WheelHandler {
                onWheel: (e) => {
                    const d = Math.abs(e.angleDelta.x) > Math.abs(e.angleDelta.y) ? e.angleDelta.x : e.angleDelta.y
                    list.contentX = Math.max(0, Math.min(list.contentWidth - list.width, list.contentX - d / 2))
                }
            }

            delegate: Item {
                id: tile
                required property var modelData
                required property int index
                width: 62
                height: 70

                Drag.dragType: Drag.Automatic
                Drag.supportedActions: Qt.CopyAction
                Drag.mimeData: modelData.kind === "text"
                               ? ({ "text/plain": modelData.text })
                               : ({ "text/uri-list": modelData.url, "text/plain": modelData.path || modelData.url })
                Drag.imageSource: modelData.thumb !== "" ? modelData.thumb : modelData.icon
                Drag.active: dragger.active

                DragHandler {
                    id: dragger
                    target: null
                }
                TapHandler {
                    acceptedButtons: Qt.LeftButton
                    onTapped: Shelf.activate(tile.index)
                }
                TapHandler {
                    acceptedButtons: Qt.RightButton
                    onTapped: Shelf.reveal(tile.index)
                }
                HoverHandler {
                    id: tileHover
                    cursorShape: Qt.PointingHandCursor
                }

                Rectangle {
                    anchors.fill: parent
                    anchors.margins: 1
                    radius: 12
                    color: "white"
                    opacity: dragger.active ? 0.16 : tileHover.hovered ? 0.08 : 0
                    Behavior on opacity { NumberAnimation { duration: 120 } }
                }

                Item {
                    id: thumbBox
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: 6
                    width: 38
                    height: 38

                    RoundImage {
                        anchors.fill: parent
                        visible: tile.modelData.thumb !== ""
                        radius: 8
                        source: tile.modelData.thumb
                        placeholderGlyph: "tray"
                    }
                    Image {
                        anchors.fill: parent
                        visible: tile.modelData.thumb === ""
                        source: tile.modelData.icon
                        sourceSize: Qt.size(76, 76)
                        smooth: true
                        asynchronous: true
                    }
                }

                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: 49
                    width: 58
                    horizontalAlignment: Text.AlignHCenter
                    text: tile.modelData.name
                    elide: Text.ElideMiddle
                    color: Qt.rgba(1, 1, 1, 0.85)
                    font.family: "Inter"
                    font.pixelSize: 10
                }

                // remove
                Rectangle {
                    x: thumbBox.x + thumbBox.width - 9
                    y: 1
                    width: 17
                    height: 17
                    radius: 8.5
                    color: rma.containsMouse ? "#636366" : "#3a3a3c"
                    border.color: "black"
                    border.width: 1.5
                    visible: tileHover.hovered && !dragger.active
                    Glyph {
                        anchors.centerIn: parent
                        width: 10
                        height: 10
                        strokeWidth: 3
                        name: "close"
                        color: "white"
                    }
                    MouseArea {
                        id: rma
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: Shelf.remove(tile.index)
                    }
                }
            }
        }
    }

    // ---------------------------------------------------------------- phone
    Item {
        id: phonePanel
        visible: Cfg.shelf && page.phone !== null
        anchors.right: parent.right
        anchors.rightMargin: 12
        y: listArea.y
        width: 74
        height: listArea.height

        Rectangle {
            anchors.fill: parent
            radius: 14
            color: page.phoneHot ? Qt.rgba(0.04, 0.52, 1, 0.28) : pma.containsMouse ? Qt.rgba(1, 1, 1, 0.1) : Qt.rgba(1, 1, 1, 0.06)
            border.color: page.phoneHot ? "#0a84ff" : "transparent"
            border.width: 1.5
            Behavior on color { ColorAnimation { duration: 140 } }
        }
        Rectangle {
            id: phoneCircle
            anchors.horizontalCenter: parent.horizontalCenter
            y: 8
            width: 32
            height: 32
            radius: 16
            color: page.phoneHot ? "#0a84ff" : Qt.rgba(1, 1, 1, 0.14)
            Glyph {
                anchors.centerIn: parent
                width: 17
                height: 17
                name: "phone"
                color: "white"
            }
        }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            y: 45
            width: parent.width - 8
            horizontalAlignment: Text.AlignHCenter
            text: page.phoneHot ? qsTr("Send") : page.phone ? page.phone.name : ""
            elide: Text.ElideRight
            color: "white"
            font.family: "Inter"
            font.pixelSize: 10
            font.weight: Font.Medium
        }
        MouseArea {
            id: pma
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Shelf.fileUrls().length > 0 ? Qt.PointingHandCursor : Qt.ArrowCursor
            onClicked: {
                const urls = Shelf.fileUrls()
                if (page.phone && urls.length > 0)
                    Phones.send(page.phone.id, urls)
            }
        }
    }
}
