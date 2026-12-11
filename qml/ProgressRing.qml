import QtQuick
import QtQuick.Shapes

// Circular progress like an iOS download indicator. value < 0 = unknown
// total: a short arc spins instead.
Item {
    id: ring

    property real value: 0
    property color color: "#0a84ff"
    property color trackColor: Qt.rgba(1, 1, 1, 0.18)
    property real lineWidth: 2.4

    readonly property bool indeterminate: value < 0
    property real shown: Math.max(0, Math.min(1, value))
    Behavior on shown { NumberAnimation { duration: 260; easing.type: Easing.OutCubic } }

    implicitWidth: 18
    implicitHeight: 18

    Shape {
        id: shape
        anchors.fill: parent
        preferredRendererType: Shape.CurveRenderer

        ShapePath {
            fillColor: "transparent"
            strokeColor: ring.trackColor
            strokeWidth: ring.lineWidth
            PathAngleArc {
                centerX: ring.width / 2
                centerY: ring.height / 2
                radiusX: (ring.width - ring.lineWidth) / 2
                radiusY: (ring.height - ring.lineWidth) / 2
                startAngle: 0
                sweepAngle: 360
            }
        }
        ShapePath {
            fillColor: "transparent"
            strokeColor: ring.color
            strokeWidth: ring.lineWidth
            capStyle: ShapePath.RoundCap
            PathAngleArc {
                centerX: ring.width / 2
                centerY: ring.height / 2
                radiusX: (ring.width - ring.lineWidth) / 2
                radiusY: (ring.height - ring.lineWidth) / 2
                startAngle: -90
                sweepAngle: ring.indeterminate ? 80 : Math.max(0.1, 360 * ring.shown)
            }
        }

        RotationAnimator on rotation {
            from: 0
            to: 360
            duration: 1100
            loops: Animation.Infinite
            running: ring.indeterminate && ring.visible
        }
    }
    states: State {
        when: !ring.indeterminate
        PropertyChanges { shape.rotation: 0 }
    }
}
