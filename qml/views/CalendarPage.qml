import QtQuick
import Islet

// Calendar tab: a week strip and the selected day's agenda.
Item {
    id: page

    property bool shown: false
    property int weekOffset: 0
    property date selected: new Date()

    implicitWidth: 380
    implicitHeight: 158

    function sameDay(a, b) {
        return a.getFullYear() === b.getFullYear() && a.getMonth() === b.getMonth() && a.getDate() === b.getDate()
    }
    function iso(d) {
        return d.getFullYear() + "-" + String(d.getMonth() + 1).padStart(2, "0") + "-" + String(d.getDate()).padStart(2, "0")
    }

    onShownChanged: {
        if (shown) {
            weekOffset = 0
            selected = new Date()
        }
    }

    readonly property var days: {
        const today = new Date()
        const first = Qt.locale().firstDayOfWeek % 7 // 0 = Sunday
        const start = new Date(today.getFullYear(), today.getMonth(), today.getDate())
        start.setDate(start.getDate() - ((start.getDay() - first + 7) % 7) + weekOffset * 7)
        const out = []
        for (let i = 0; i < 7; ++i) {
            const d = new Date(start)
            d.setDate(start.getDate() + i)
            out.push(d)
        }
        return out
    }

    // All-day first, then what's still ahead, then what's already over.
    readonly property var events: {
        Calendar.revision
        const all = Calendar.eventsOn(iso(selected))
        return all.filter(e => !e.past).concat(all.filter(e => e.past))
    }

    // ---------------------------------------------------------------- month row
    Text {
        id: month
        x: 18
        y: 27
        text: Qt.formatDate(page.selected, "MMMM yyyy")
        color: "white"
        font.family: "Inter"
        font.pixelSize: 12
        font.weight: Font.DemiBold
    }

    Row {
        anchors.right: parent.right
        anchors.rightMargin: 12
        anchors.verticalCenter: month.verticalCenter
        spacing: 2

        Text {
            anchors.verticalCenter: parent.verticalCenter
            visible: page.weekOffset !== 0 || !page.sameDay(page.selected, new Date())
            text: qsTr("Today")
            color: "#ff453a"
            font.family: "Inter"
            font.pixelSize: 10
            font.weight: Font.DemiBold
            rightPadding: 6
            MouseArea {
                anchors.fill: parent
                anchors.margins: -4
                cursorShape: Qt.PointingHandCursor
                onClicked: { page.weekOffset = 0; page.selected = new Date() }
            }
        }
        IconButton {
            width: 20
            height: 20
            glyph: "chevronLeft"
            glyphSize: 12
            onClicked: page.weekOffset -= 1
        }
        IconButton {
            width: 20
            height: 20
            glyph: "chevronRight"
            glyphSize: 12
            onClicked: page.weekOffset += 1
        }
    }

    // ---------------------------------------------------------------- week strip
    Row {
        id: strip
        x: 12
        y: 45
        width: parent.width - 24

        Repeater {
            model: page.days
            Item {
                id: cell
                required property var modelData
                readonly property bool isToday: page.sameDay(modelData, new Date())
                readonly property bool isSelected: page.sameDay(modelData, page.selected)
                readonly property int count: { Calendar.revision; return Calendar.countOn(page.iso(modelData)) }
                width: strip.width / 7
                height: 44

                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: 0
                    text: Qt.locale().dayName(cell.modelData.getDay(), Locale.NarrowFormat)
                    color: cell.isToday ? "#ff453a" : Qt.rgba(1, 1, 1, 0.45)
                    font.family: "Inter"
                    font.pixelSize: 9
                    font.weight: Font.DemiBold
                }
                Rectangle {
                    id: dayCircle
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: 13
                    width: 24
                    height: 24
                    radius: 12
                    color: cell.isToday ? (cell.isSelected ? "#ff453a" : "transparent")
                                        : cell.isSelected ? Qt.rgba(1, 1, 1, 0.9) : dma.containsMouse ? Qt.rgba(1, 1, 1, 0.1) : "transparent"
                    Text {
                        anchors.centerIn: parent
                        text: cell.modelData.getDate()
                        color: cell.isToday ? (cell.isSelected ? "white" : "#ff453a")
                                            : cell.isSelected ? "black" : "white"
                        font.family: "Inter"
                        font.pixelSize: 12
                        font.weight: cell.isToday || cell.isSelected ? Font.Bold : Font.Medium
                        font.features: ({ "tnum": 1 })
                    }
                }
                Rectangle {
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.top: dayCircle.bottom
                    anchors.topMargin: 3
                    width: 4
                    height: 4
                    radius: 2
                    visible: cell.count > 0
                    color: Qt.rgba(1, 1, 1, 0.5)
                }
                MouseArea {
                    id: dma
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: page.selected = cell.modelData
                }
            }
        }
    }

    Rectangle {
        x: 18
        y: 92
        width: parent.width - 36
        height: 1
        color: Qt.rgba(1, 1, 1, 0.08)
    }

    // ---------------------------------------------------------------- agenda
    Column {
        id: agenda
        x: 18
        y: 99
        width: parent.width - 36
        spacing: 3
        visible: page.events.length > 0

        Repeater {
            model: page.events.slice(0, page.events.length > 3 ? 2 : 3)
            Item {
                required property var modelData
                width: agenda.width
                height: 15
                opacity: modelData.past ? 0.45 : 1

                Rectangle {
                    width: 3
                    height: 13
                    radius: 1.5
                    anchors.verticalCenter: parent.verticalCenter
                    color: modelData.color
                }
                Text {
                    id: when
                    x: 10
                    width: 84
                    anchors.verticalCenter: parent.verticalCenter
                    text: modelData.timeText
                    elide: Text.ElideRight
                    color: Qt.rgba(1, 1, 1, 0.55)
                    font.family: "Inter"
                    font.pixelSize: 10
                    font.features: ({ "tnum": 1 })
                }
                Text {
                    anchors.left: when.right
                    anchors.leftMargin: 6
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    text: modelData.title + (modelData.location ? "  ·  " + modelData.location : "")
                    elide: Text.ElideRight
                    color: "white"
                    font.family: "Inter"
                    font.pixelSize: 12
                    font.weight: Font.Medium
                }
            }
        }
        Text {
            visible: page.events.length > 3
            leftPadding: 10
            text: qsTr("+%1 more").arg(page.events.length - 2)
            color: Qt.rgba(1, 1, 1, 0.45)
            font.family: "Inter"
            font.pixelSize: 10
        }
    }

    Column {
        visible: page.events.length === 0
        anchors.horizontalCenter: parent.horizontalCenter
        y: Calendar.sourceCount > 0 ? 114 : 104
        spacing: 4

        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: Calendar.sourceCount > 0 ? qsTr("No events") : qsTr("No calendars added yet")
            color: Qt.rgba(1, 1, 1, 0.45)
            font.family: "Inter"
            font.pixelSize: 11
        }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            visible: Calendar.sourceCount === 0
            text: qsTr("Add .ics files or an iCal link — open folder")
            color: "#0a84ff"
            font.family: "Inter"
            font.pixelSize: 10
            MouseArea {
                anchors.fill: parent
                anchors.margins: -4
                cursorShape: Qt.PointingHandCursor
                onClicked: Calendar.openFolder()
            }
        }
    }
}
