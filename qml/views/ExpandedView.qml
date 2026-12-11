import QtQuick
import Islet

// The full island: a header with tabs and status, then the selected page.
ModeView {
    id: view

    property string tab: "home"
    // Set by Main while something is being dragged over the island.
    property bool dropHover: false
    property string dropTarget: ""
    property double now: Date.now()

    readonly property var tabs: {
        const t = ["home"]
        if (Cfg.calendar) t.push("calendar")
        if (Cfg.shelf) t.push("shelf")
        if (Transfers.count > 0) t.push("transfers")
        if (Cfg.mirror) t.push("mirror")
        return t
    }
    readonly property string current: tabs.indexOf(tab) >= 0 ? tab : "home"

    implicitWidth: 380
    implicitHeight: {
        switch (current) {
        case "calendar": return calendarPage.implicitHeight
        case "shelf": return shelfPage.implicitHeight
        case "transfers": return transfersPage.implicitHeight
        case "mirror": return 194
        default: return homePage.implicitHeight
        }
    }

    onShownChanged: {
        if (shown) {
            Mpris.refresh()
            Phones.refresh()
            Shelf.prune()
        }
    }

    // Which drop target is under a point (in this view's coordinates).
    function dropTargetAt(x, y) {
        if (current !== "shelf")
            return "shelf"
        const p = view.mapToItem(shelfPage, x, y)
        return shelfPage.targetAt(p.x, p.y)
    }

    Timer {
        interval: 1000
        repeat: true
        running: view.visible
        triggeredOnStart: true
        onTriggered: view.now = Date.now()
    }

    component TabButton: Item {
        id: tb
        property string name
        property string glyph
        property int badge: 0
        readonly property bool selected: view.current === name
        width: 26
        height: 18

        Rectangle {
            anchors.fill: parent
            radius: height / 2
            color: "white"
            opacity: tb.selected ? 0.16 : tma.containsMouse ? 0.08 : 0
            Behavior on opacity { NumberAnimation { duration: 140 } }
        }
        Glyph {
            anchors.centerIn: parent
            width: 13
            height: 13
            strokeWidth: 2.1
            name: tb.glyph
            color: tb.selected ? "white" : Qt.rgba(1, 1, 1, 0.5)
        }
        Rectangle {
            visible: tb.badge > 0
            x: parent.width - width + 1
            y: -2
            width: Math.max(11, badgeText.implicitWidth + 5)
            height: 11
            radius: 5.5
            color: tb.name === "transfers" ? "#0a84ff" : "#636366"
            Text {
                id: badgeText
                anchors.centerIn: parent
                text: tb.badge
                color: "white"
                font.family: "Inter"
                font.pixelSize: 8
                font.weight: Font.Bold
            }
        }
        MouseArea {
            id: tma
            anchors.fill: parent
            anchors.margins: -2
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: view.tab = tb.name
        }
    }

    // ---------------------------------------------------------------- header
    Item {
        id: header
        x: 14
        y: 4
        width: parent.width - 32
        height: 18

        Row {
            id: tabRow
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            spacing: 4
            visible: view.tabs.length > 1

            Repeater {
                model: view.tabs
                TabButton {
                    required property string modelData
                    name: modelData
                    glyph: ({ home: "home", calendar: "calendar", shelf: "tray", transfers: "arrowDown", mirror: "camera" })[modelData]
                    badge: modelData === "shelf" ? Shelf.count : modelData === "transfers" ? Transfers.count : 0
                }
            }
        }

        Row {
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            spacing: 6

            Text {
                anchors.verticalCenter: parent.verticalCenter
                visible: !(view.current === "home" && !homePage.media)
                text: Qt.formatDateTime(new Date(view.now), "ddd d MMM") + "  "
                      + Qt.formatTime(new Date(view.now), Cfg.use24h ? "HH:mm" : "h:mm AP")
                color: Qt.rgba(1, 1, 1, 0.55)
                font.family: "Inter"
                font.pixelSize: 10
                font.weight: Font.Medium
                font.features: ({ "tnum": 1 })
                rightPadding: 4
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                visible: Battery.present
                text: Battery.percent + "%"
                color: Qt.rgba(1, 1, 1, 0.7)
                font.family: "Inter"
                font.pixelSize: 10
                font.weight: Font.Medium
                font.features: ({ "tnum": 1 })
            }
            BatteryIcon {
                anchors.verticalCenter: parent.verticalCenter
                visible: Battery.present
                width: 20
                height: 9.5
                level: Battery.percent / 100
                charging: Battery.pluggedIn && !Battery.full
            }
        }
    }

    // ---------------------------------------------------------------- pages
    component Page: Item {
        property bool current: false
        anchors.fill: parent
        opacity: current ? 1 : 0
        visible: opacity > 0.01
        Behavior on opacity { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }
    }

    Page {
        current: view.current === "home"
        HomePage {
            id: homePage
            anchors.fill: parent
            now: view.now
            active: view.shown && view.current === "home"
        }
    }

    Page {
        current: view.current === "calendar"
        CalendarPage {
            id: calendarPage
            anchors.fill: parent
            shown: view.shown && view.current === "calendar"
        }
    }

    Page {
        current: view.current === "shelf"
        ShelfPage {
            id: shelfPage
            anchors.fill: parent
            dropHover: view.dropHover
            dropTarget: view.dropTarget
        }
    }

    Page {
        current: view.current === "transfers"
        TransfersPage {
            id: transfersPage
            anchors.fill: parent
        }
    }

    Page {
        current: view.current === "mirror"
        // Created only while visible, so the camera (and Qt Multimedia) is
        // only touched when the mirror is actually on screen.
        Loader {
            anchors.fill: parent
            active: view.shown && view.current === "mirror"
            source: Qt.resolvedUrl("MirrorPage.qml")
        }
    }
}
