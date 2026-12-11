import QtQuick
import QtQuick.Shapes

// Small vector symbol set drawn on a 24x24 grid, so everything stays crisp
// at any size and can be tinted.
Item {
    id: g

    property string name: "play"
    property color color: "white"
    property real strokeWidth: 2
    property bool mirror: false

    implicitWidth: 24
    implicitHeight: 24

    readonly property var defs: ({
        play: {
            fill: "M7.5 5.2v13.6c0 .8.86 1.28 1.54.86l10.9-6.8a1 1 0 0 0 0-1.72L9.04 4.34A1 1 0 0 0 7.5 5.2z"
        },
        pause: {
            fill: "M6.5 4.5h3.5a.75.75 0 0 1 .75.75v13.5a.75.75 0 0 1-.75.75H6.5a.75.75 0 0 1-.75-.75V5.25a.75.75 0 0 1 .75-.75zM14 4.5h3.5a.75.75 0 0 1 .75.75v13.5a.75.75 0 0 1-.75.75H14a.75.75 0 0 1-.75-.75V5.25A.75.75 0 0 1 14 4.5z"
        },
        next: {
            fill: "M2.5 6.4v11.2a.8.8 0 0 0 1.24.67L11.5 13.1v4.5a.8.8 0 0 0 1.24.67l8.4-5.6a.8.8 0 0 0 0-1.34l-8.4-5.6a.8.8 0 0 0-1.24.67v4.5L3.74 5.73A.8.8 0 0 0 2.5 6.4z"
        },
        speaker0: {
            fill: "M3.5 9.2h3.2l4.6-4a.75.75 0 0 1 1.2.6v12.4a.75.75 0 0 1-1.2.6l-4.6-4H3.5a1 1 0 0 1-1-1V10.2a1 1 0 0 1 1-1z",
            stroke: "M16 9.5l5 5M21 9.5l-5 5"
        },
        speaker1: {
            fill: "M3.5 9.2h3.2l4.6-4a.75.75 0 0 1 1.2.6v12.4a.75.75 0 0 1-1.2.6l-4.6-4H3.5a1 1 0 0 1-1-1V10.2a1 1 0 0 1 1-1z",
            stroke: "M15.5 9.5a3.6 3.6 0 0 1 0 5"
        },
        speaker2: {
            fill: "M3.5 9.2h3.2l4.6-4a.75.75 0 0 1 1.2.6v12.4a.75.75 0 0 1-1.2.6l-4.6-4H3.5a1 1 0 0 1-1-1V10.2a1 1 0 0 1 1-1z",
            stroke: "M15.5 9.5a3.6 3.6 0 0 1 0 5M18 7a7.2 7.2 0 0 1 0 10"
        },
        speaker3: {
            fill: "M3.5 9.2h3.2l4.6-4a.75.75 0 0 1 1.2.6v12.4a.75.75 0 0 1-1.2.6l-4.6-4H3.5a1 1 0 0 1-1-1V10.2a1 1 0 0 1 1-1z",
            stroke: "M15.5 9.5a3.6 3.6 0 0 1 0 5M18 7a7.2 7.2 0 0 1 0 10M20.5 4.8a10.4 10.4 0 0 1 0 14.4"
        },
        sun: {
            fill: "M12 7.6a4.4 4.4 0 1 1 0 8.8a4.4 4.4 0 1 1 0-8.8z",
            stroke: "M12 2.2v1.8M12 20v1.8M2.2 12h1.8M20 12h1.8M5.07 5.07l1.27 1.27M17.66 17.66l1.27 1.27M5.07 18.93l1.27-1.27M17.66 6.34l1.27-1.27"
        },
        mic: {
            fill: "M12 2.8a3.2 3.2 0 0 1 3.2 3.2v5.6a3.2 3.2 0 0 1-6.4 0V6A3.2 3.2 0 0 1 12 2.8z",
            stroke: "M5.8 11.2a6.2 6.2 0 0 0 12.4 0M12 17.4v3.4M9 20.8h6"
        },
        micOff: {
            fill: "M12 2.8a3.2 3.2 0 0 1 3.2 3.2v5.6a3.2 3.2 0 0 1-6.4 0V6A3.2 3.2 0 0 1 12 2.8z",
            stroke: "M5.8 11.2a6.2 6.2 0 0 0 12.4 0M12 17.4v3.4M9 20.8h6M4 3.5l16 17"
        },
        keyboard: {
            stroke: "M3.5 6.5h17a1 1 0 0 1 1 1v9a1 1 0 0 1-1 1h-17a1 1 0 0 1-1-1v-9a1 1 0 0 1 1-1zM6.5 10h.01M9.5 10h.01M12.5 10h.01M15.5 10h.01M18 10h.01M8 14h8"
        },
        bolt: {
            fill: "M13.4 2.2L4.6 13.3h6.1l-1.1 8.5 9-11.6h-6.2z"
        },
        music: {
            fill: "M19.5 3.1v11.6a2.9 2.9 0 1 1-1.6-2.6V7.2l-8.6 1.9v7.9a2.9 2.9 0 1 1-1.6-2.6V5.6a1 1 0 0 1 .78-.98l9.8-2.2a1 1 0 0 1 1.22.68z"
        },
        bell: {
            fill: "M12 2.8a5.6 5.6 0 0 0-5.6 5.6v3.9l-1.7 2.9a.8.8 0 0 0 .7 1.2h13.2a.8.8 0 0 0 .7-1.2l-1.7-2.9V8.4A5.6 5.6 0 0 0 12 2.8zM9.6 18a2.4 2.4 0 0 0 4.8 0z"
        },
        info: {
            stroke: "M12 3a9 9 0 1 1 0 18a9 9 0 1 1 0-18zM12 11v5.5M12 7.6h.01"
        },
        home: {
            stroke: "M4 10.6L12 4l8 6.6v8.4a1 1 0 0 1-1 1h-4.5v-5.6h-5V20H5a1 1 0 0 1-1-1z"
        },
        calendar: {
            stroke: "M5 5.5h14a1.5 1.5 0 0 1 1.5 1.5v12a1.5 1.5 0 0 1-1.5 1.5H5A1.5 1.5 0 0 1 3.5 19V7A1.5 1.5 0 0 1 5 5.5zM3.5 10h17M8 3.5v4M16 3.5v4"
        },
        tray: {
            stroke: "M3.5 13.5l2.6-7.2A1.5 1.5 0 0 1 7.5 5.3h9a1.5 1.5 0 0 1 1.4 1l2.6 7.2V18a1.5 1.5 0 0 1-1.5 1.5H5A1.5 1.5 0 0 1 3.5 18zM3.5 13.5h4.6l1.4 2.4h5l1.4-2.4h4.6"
        },
        camera: {
            stroke: "M4 7h3l1.6-2.2h6.8L17 7h3a1.5 1.5 0 0 1 1.5 1.5v9A1.5 1.5 0 0 1 20 19H4a1.5 1.5 0 0 1-1.5-1.5v-9A1.5 1.5 0 0 1 4 7zM12 9.6a3.4 3.4 0 1 1 0 6.8a3.4 3.4 0 1 1 0-6.8z"
        },
        arrowDown: {
            stroke: "M12 3.8v12.4M6.6 11L12 16.4 17.4 11M5 20.4h14"
        },
        copy: {
            stroke: "M8.5 8.5h10a1.5 1.5 0 0 1 1.5 1.5v9.5a1.5 1.5 0 0 1-1.5 1.5h-10A1.5 1.5 0 0 1 7 19.5V10a1.5 1.5 0 0 1 1.5-1.5zM4 15.5V5a1.5 1.5 0 0 1 1.5-1.5H15"
        },
        phone: {
            stroke: "M8 2.8h8a1.6 1.6 0 0 1 1.6 1.6v15.2a1.6 1.6 0 0 1-1.6 1.6H8a1.6 1.6 0 0 1-1.6-1.6V4.4A1.6 1.6 0 0 1 8 2.8zM10.5 18.3h3"
        },
        share: {
            stroke: "M12 14.5V3.6M7.6 8L12 3.6 16.4 8M5 11.5v7A1.5 1.5 0 0 0 6.5 20h11a1.5 1.5 0 0 0 1.5-1.5v-7"
        },
        check: {
            stroke: "M5.2 12.6l4.4 4.4L18.8 7.6"
        },
        close: {
            stroke: "M7 7l10 10M17 7L7 17"
        },
        chevronLeft: {
            stroke: "M14.5 5.5L8 12l6.5 6.5"
        },
        chevronRight: {
            stroke: "M9.5 5.5L16 12l-6.5 6.5"
        },
        folder: {
            stroke: "M3.5 7a1.5 1.5 0 0 1 1.5-1.5h4.2l2 2.2H19a1.5 1.5 0 0 1 1.5 1.5v8.8A1.5 1.5 0 0 1 19 19.5H5A1.5 1.5 0 0 1 3.5 18z"
        }
    })

    readonly property var def: defs[name] || defs.info

    Shape {
        anchors.centerIn: parent
        width: 24
        height: 24
        scale: Math.min(g.width, g.height) / 24
        preferredRendererType: Shape.CurveRenderer
        transform: Scale {
            origin.x: 12
            xScale: g.mirror ? -1 : 1
        }

        ShapePath {
            fillColor: g.def.fill ? g.color : "transparent"
            strokeColor: "transparent"
            strokeWidth: 0
            PathSvg { path: g.def.fill || "M0 0" }
        }
        ShapePath {
            fillColor: "transparent"
            strokeColor: g.def.stroke ? g.color : "transparent"
            strokeWidth: g.strokeWidth
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin
            PathSvg { path: g.def.stroke || "M0 0" }
        }
    }
}
