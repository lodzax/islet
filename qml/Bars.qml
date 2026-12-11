import QtQuick

// Live-activity style "now playing" waveform tinted with the artwork colour.
//
// Deliberately driven by a low-rate timer instead of per-frame animations:
// every animation tick forces a full repaint at the display's refresh rate
// (120 Hz on this panel), which is what makes these widgets expensive. Each
// bar follows a couple of slow sine waves with random phase, sampled at
// ~20 fps, which reads as smooth at this size for a fraction of the cost.
Item {
    id: bars

    property color color: "white"
    property bool active: true
    property int count: 5
    property real barWidth: 3
    property real gap: 2.2
    property int fps: 20

    implicitWidth: count * barWidth + (count - 1) * gap
    implicitHeight: 16

    property real t: 0
    property var seeds: []

    Component.onCompleted: {
        const s = []
        for (let i = 0; i < count; ++i)
            s.push({ f1: 5 + Math.random() * 6, f2: 9 + Math.random() * 8,
                     p1: Math.random() * 6.28, p2: Math.random() * 6.28 })
        seeds = s
    }

    function levelAt(i) {
        const s = seeds[i]
        if (!s)
            return 0.2
        const centre = 1 - Math.abs(i - (count - 1) / 2) / count
        const wave = 0.5 + 0.32 * Math.sin(t * s.f1 + s.p1) + 0.18 * Math.sin(t * s.f2 + s.p2)
        return 0.2 + wave * (0.55 + 0.35 * centre)
    }

    Row {
        anchors.centerIn: parent
        spacing: bars.gap

        Repeater {
            model: bars.count

            Rectangle {
                required property int index
                readonly property real level: bars.active ? bars.levelAt(index) : 0.2
                property real shown: level

                width: bars.barWidth
                height: Math.max(bars.barWidth, bars.height * shown)
                radius: width / 2
                anchors.verticalCenter: parent.verticalCenter
                color: bars.color

                // Only ease into/out of the paused state; while playing the
                // timer already moves in small steps.
                Behavior on shown {
                    enabled: !bars.active
                    NumberAnimation { duration: 260; easing.type: Easing.OutCubic }
                }
                Behavior on color { ColorAnimation { duration: 400 } }
            }
        }
    }

    Timer {
        interval: Math.round(1000 / bars.fps)
        repeat: true
        running: bars.active && bars.visible
        onTriggered: bars.t += interval / 1000
    }
}
