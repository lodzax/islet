import QtQuick

// A piece of island content. Laid out at its final size and revealed by the
// growing island, fading/scaling in just after the shape starts to morph.
Item {
    id: v

    property bool shown: false

    opacity: 0
    scale: 0.92
    visible: opacity > 0.001
    transformOrigin: Item.Top

    states: State {
        name: "on"
        when: v.shown
        PropertyChanges { v.opacity: 1; v.scale: 1 }
    }

    transitions: [
        Transition {
            to: "on"
            SequentialAnimation {
                PauseAnimation { duration: 70 }
                ParallelAnimation {
                    NumberAnimation { property: "opacity"; duration: 240; easing.type: Easing.OutCubic }
                    NumberAnimation { property: "scale"; duration: 380; easing.type: Easing.OutBack; easing.overshoot: 1.4 }
                }
            }
        },
        Transition {
            from: "on"
            ParallelAnimation {
                NumberAnimation { property: "opacity"; duration: 120; easing.type: Easing.InQuad }
                NumberAnimation { property: "scale"; duration: 160; easing.type: Easing.InQuad }
            }
        }
    ]
}
