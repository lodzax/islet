import QtQuick
import Islet

// Home tab: the media player, or a clock card when nothing is playing.
Item {
    id: page

    property double now: Date.now()
    property bool active: false
    readonly property bool media: Mpris.hasPlayer

    implicitWidth: 380
    implicitHeight: media ? 158 : 110

    function fmt(ms) {
        if (!isFinite(ms) || ms < 0)
            ms = 0
        const s = Math.floor(ms / 1000)
        const h = Math.floor(s / 3600)
        const m = Math.floor((s % 3600) / 60)
        const ss = (s % 60).toString().padStart(2, "0")
        return h > 0 ? h + ":" + m.toString().padStart(2, "0") + ":" + ss : m + ":" + ss
    }

    readonly property real position: {
        const base = Mpris.position + (Mpris.playing ? (now - Mpris.positionStamp) * Mpris.rate : 0)
        return Mpris.length > 0 ? Math.max(0, Math.min(Mpris.length, base)) : Math.max(0, base)
    }

    // ---------------------------------------------------------------- media
    Item {
        id: player
        visible: page.media
        anchors.fill: parent

        RoundImage {
            id: art
            x: 16
            y: 26
            width: 50
            height: 50
            radius: 12
            source: Mpris.artUrl
            tint: Mpris.artColor

            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: Mpris.raise()
            }
        }

        Column {
            anchors.left: art.right
            anchors.leftMargin: 12
            anchors.right: bars.left
            anchors.rightMargin: 10
            anchors.verticalCenter: art.verticalCenter
            spacing: 2

            Text {
                width: parent.width
                text: Mpris.title || qsTr("Unknown title")
                elide: Text.ElideRight
                color: "white"
                font.family: "Inter"
                font.pixelSize: 14
                font.weight: Font.DemiBold
            }
            Text {
                width: parent.width
                text: Mpris.artist || Mpris.identity
                elide: Text.ElideRight
                color: Qt.rgba(1, 1, 1, 0.6)
                font.family: "Inter"
                font.pixelSize: 12
            }
        }

        Bars {
            id: bars
            anchors.right: parent.right
            anchors.rightMargin: 19
            anchors.verticalCenter: art.verticalCenter
            height: 17
            count: 5
            barWidth: 2.5
            gap: 2.1
            color: Mpris.artColor
            active: Mpris.playing && page.active
        }

        // progress
        Item {
            id: progress
            x: 16
            y: art.y + art.height + 9
            width: parent.width - 32
            height: 13

            property bool dragging: seekArea.pressed
            property real dragRatio: 0
            readonly property real ratio: dragging ? dragRatio
                                        : Mpris.length > 0 ? page.position / Mpris.length : 0

            Text {
                id: elapsed
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                width: 32
                text: page.fmt(progress.dragging ? progress.dragRatio * Mpris.length : page.position)
                color: Qt.rgba(1, 1, 1, 0.55)
                font.family: "Inter"
                font.pixelSize: 10
                font.features: ({ "tnum": 1 })
            }
            Text {
                id: remaining
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                width: 36
                horizontalAlignment: Text.AlignRight
                text: Mpris.length > 0 ? "-" + page.fmt(Mpris.length - (progress.dragging ? progress.dragRatio * Mpris.length : page.position)) : "--:--"
                color: Qt.rgba(1, 1, 1, 0.55)
                font.family: "Inter"
                font.pixelSize: 10
                font.features: ({ "tnum": 1 })
            }

            Item {
                id: track
                anchors.left: elapsed.right
                anchors.right: remaining.left
                anchors.leftMargin: 5
                anchors.rightMargin: 5
                anchors.verticalCenter: parent.verticalCenter
                height: seekArea.containsMouse || progress.dragging ? 7 : 4.5
                Behavior on height { NumberAnimation { duration: 150; easing.type: Easing.OutCubic } }

                Rectangle {
                    anchors.fill: parent
                    radius: height / 2
                    color: Qt.rgba(1, 1, 1, 0.18)
                }
                Rectangle {
                    width: Math.max(height, parent.width * Math.max(0, Math.min(1, progress.ratio)))
                    height: parent.height
                    radius: height / 2
                    color: seekArea.containsMouse || progress.dragging ? "white" : Qt.rgba(1, 1, 1, 0.82)
                    visible: Mpris.length > 0
                }

                MouseArea {
                    id: seekArea
                    anchors.fill: parent
                    anchors.margins: -8
                    enabled: Mpris.canSeek
                    hoverEnabled: true
                    cursorShape: Mpris.canSeek ? Qt.PointingHandCursor : Qt.ArrowCursor
                    function ratioAt(mx) {
                        return Math.max(0, Math.min(1, (mx - 8) / track.width))
                    }
                    onPressed: (e) => progress.dragRatio = ratioAt(e.x)
                    onPositionChanged: (e) => { if (pressed) progress.dragRatio = ratioAt(e.x) }
                    onReleased: (e) => Mpris.seekTo(ratioAt(e.x) * Mpris.length)
                }
            }
        }

        // transport controls
        Row {
            anchors.horizontalCenter: parent.horizontalCenter
            y: progress.y + progress.height + 3
            spacing: 20

            IconButton {
                glyph: "next"
                mirror: true
                width: 34
                height: 34
                anchors.verticalCenter: parent.verticalCenter
                glyphSize: 17
                active: Mpris.canPrevious
                onClicked: Mpris.previous()
            }
            IconButton {
                glyph: Mpris.playing ? "pause" : "play"
                glyphSize: 22
                width: 38
                height: 38
                anchors.verticalCenter: parent.verticalCenter
                onClicked: Mpris.playPause()
            }
            IconButton {
                glyph: "next"
                width: 34
                height: 34
                anchors.verticalCenter: parent.verticalCenter
                glyphSize: 17
                active: Mpris.canNext
                onClicked: Mpris.next()
            }
        }
    }

    // ---------------------------------------------------------------- idle card
    Item {
        visible: !page.media
        anchors.fill: parent

        Text {
            id: clock
            x: 20
            y: 24
            text: Qt.formatTime(new Date(page.now), Cfg.use24h ? "HH:mm" : "h:mm")
            color: "white"
            font.family: "Inter"
            font.pixelSize: 36
            font.weight: Font.Light
            font.features: ({ "tnum": 1 })
        }
        Text {
            anchors.left: clock.left
            anchors.top: clock.bottom
            anchors.topMargin: -2
            text: Qt.formatDate(new Date(page.now), "dddd, d MMMM")
            color: Qt.rgba(1, 1, 1, 0.6)
            font.family: "Inter"
            font.pixelSize: 12
        }

        Column {
            anchors.right: parent.right
            anchors.rightMargin: 20
            anchors.verticalCenter: clock.verticalCenter
            anchors.verticalCenterOffset: 8
            spacing: 6

            Row {
                anchors.right: parent.right
                spacing: 8
                Glyph {
                    anchors.verticalCenter: parent.verticalCenter
                    width: 13
                    height: 13
                    name: "music"
                    color: Qt.rgba(1, 1, 1, 0.45)
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("Nothing playing")
                    color: Qt.rgba(1, 1, 1, 0.45)
                    font.family: "Inter"
                    font.pixelSize: 11
                }
            }
            Text {
                anchors.right: parent.right
                visible: Battery.present
                text: Battery.pluggedIn
                      ? (Battery.full ? qsTr("Fully charged") : qsTr("Charging"))
                      : Battery.minutesLeft > 0
                        ? qsTr("%1h %2m left").arg(Math.floor(Battery.minutesLeft / 60)).arg(Battery.minutesLeft % 60)
                        : qsTr("On battery")
                color: Battery.pluggedIn ? "#32d74b" : Qt.rgba(1, 1, 1, 0.45)
                font.family: "Inter"
                font.pixelSize: 11
            }
        }
    }
}
