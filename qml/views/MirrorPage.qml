import QtQuick
import QtQuick.Effects
import QtMultimedia
import Islet

// Mirror tab: a mirrored webcam preview. This page only exists while it is
// on screen; the camera is released the moment it goes away.
Item {
    id: page

    property string errorText: ""
    readonly property bool hasCamera: devices.videoInputs.length > 0
    readonly property bool live: camera.active && output.sourceRect.width > 0

    MediaDevices {
        id: devices
    }

    // Plenty for a 272 px preview and cheap to decode.
    function bestFormat(formats) {
        let best = null
        let bestScore = 1e9
        for (let i = 0; i < formats.length; ++i) {
            const f = formats[i]
            const score = Math.abs(f.resolution.height - 480) + (f.maxFrameRate < 24 ? 1000 : 0)
            if (score < bestScore) {
                best = f
                bestScore = score
            }
        }
        return best
    }

    CaptureSession {
        camera: Camera {
            id: camera
            active: false
            onErrorOccurred: (error, errorString) => page.errorText = errorString || qsTr("Camera unavailable")
        }
        videoOutput: output
    }

    Component.onCompleted: {
        if (!hasCamera)
            return
        camera.cameraDevice = devices.defaultVideoInput
        const f = bestFormat(camera.cameraDevice.videoFormats)
        if (f)
            camera.cameraFormat = f
        camera.active = true
    }

    Item {
        id: frame
        x: Math.round((parent.width - width) / 2)
        y: 30
        width: 272
        height: 153

        Rectangle {
            anchors.fill: parent
            radius: 16
            color: "#1c1c1e"
        }
        Column {
            anchors.centerIn: parent
            spacing: 6
            visible: !page.live
            Glyph {
                anchors.horizontalCenter: parent.horizontalCenter
                width: 22
                height: 22
                name: "camera"
                color: Qt.rgba(1, 1, 1, 0.4)
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: !page.hasCamera ? qsTr("No camera found")
                      : page.errorText !== "" ? page.errorText : qsTr("Starting camera…")
                color: Qt.rgba(1, 1, 1, 0.45)
                font.family: "Inter"
                font.pixelSize: 11
            }
        }

        VideoOutput {
            id: output
            anchors.fill: parent
            fillMode: VideoOutput.PreserveAspectCrop
        }
        ShaderEffectSource {
            id: videoTexture
            anchors.fill: parent
            sourceItem: output
            hideSource: true
            live: true
            visible: false
        }
        Item {
            id: mask
            anchors.fill: parent
            layer.enabled: true
            layer.smooth: true
            visible: false
            Rectangle {
                anchors.fill: parent
                radius: 16
                color: "black"
            }
        }
        MultiEffect {
            anchors.fill: parent
            source: videoTexture
            visible: page.live
            maskEnabled: true
            maskSource: mask
            maskThresholdMin: 0.5
            maskSpreadAtMin: 1.0
            // a mirror, not a camera
            transform: Scale {
                origin.x: frame.width / 2
                xScale: -1
            }
        }

        // recording-light style indicator
        Rectangle {
            visible: page.live
            x: 10
            y: 10
            width: 7
            height: 7
            radius: 3.5
            color: "#30d158"
        }
    }
}
