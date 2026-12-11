import QtQuick
import QtQuick.Effects
import QtQuick.Shapes
import Islet

Item {
    id: root

    width: 680
    height: 300

    // ------------------------------------------------------------------ state
    property bool expanded: false
    readonly property bool hovered: hover.hovered

    property var notif: null
    property var notifQueue: []
    property real notifElapsed: 0

    property var osdData: ({ kind: "volume", icon: "", percent: 0, max: 100, text: "" })
    property bool osdActive: false

    property string chargeKind: "charging"
    property bool chargeActive: false

    property bool peekActive: false

    property var doneJob: null
    property bool doneActive: false
    readonly property bool transferLive: Cfg.transfers && Transfers.count > 0

    // drag & drop onto the island
    readonly property bool dragInside: dropArea.containsDrag
    property string pendingTab: ""
    property string lastCompactMode: "idle"

    readonly property bool mediaLive: Cfg.media && Mpris.hasPlayer && Mpris.title !== ""
                                      && (Mpris.playing || pauseGrace.running)

    // Highest priority first.
    readonly property string mode: expanded ? "expanded"
                                 : osdActive ? "osd"
                                 : notif ? "notification"
                                 : chargeActive ? "charging"
                                 : doneActive ? "done"
                                 : peekActive ? "peek"
                                 : transferLive ? "transfer"
                                 : mediaLive ? "media"
                                 : "idle"

    readonly property real idleW: Cfg.idleWidth
    readonly property real idleH: Cfg.idleHeight
    readonly property bool compact: mode === "idle" || mode === "media" || mode === "transfer"

    readonly property size target: {
        let w = idleW, h = idleH
        switch (mode) {
        case "expanded":     w = expandedView.implicitWidth; h = expandedView.implicitHeight; break
        case "osd":          w = osdView.implicitWidth; h = idleH + 2; break
        case "notification": w = notificationView.implicitWidth; h = notificationView.implicitHeight; break
        case "charging":     w = chargingView.implicitWidth; h = idleH; break
        case "peek":         w = peekView.implicitWidth; h = peekView.implicitHeight; break
        case "done":         w = doneView.implicitWidth; h = idleH; break
        case "transfer":     w = idleW + 84; h = idleH; break
        case "media":        w = idleW + 84; h = idleH; break
        default:
            if (!Cfg.showIdle) { w = idleW * 0.7; h = 0 }
        }
        // a little "breath" when the pointer rests on a compact island
        if (hovered && compact) {
            w += 14
            h = Math.max(h, idleH) + 3
        }
        return Qt.size(w, h)
    }

    // ------------------------------------------------------------------ events
    Connections {
        target: Osd
        function onProgress(icon, percent, maximum, text) {
            if (!Cfg.osd)
                return
            let kind = "volume"
            const i = icon.toLowerCase()
            if (i.indexOf("microphone") >= 0) kind = "mic"
            else if (i.indexOf("keyboard") >= 0) kind = "keyboard"
            else if (i.indexOf("brightness") >= 0 || i.indexOf("display") >= 0) kind = "brightness"
            root.showOsd({ kind: kind, icon: icon, percent: percent, max: maximum, text: text })
        }
        function onMessage(icon, text) {
            if (!Cfg.osd)
                return
            root.showOsd({ kind: "text", icon: icon, percent: 0, max: 100, text: text })
        }
    }

    Connections {
        target: Notifications
        function onReceived(n) { root.pushNotification(n) }
    }

    Connections {
        target: Battery
        function onPluggedInChanged(plugged) {
            if (Cfg.battery && plugged && Battery.present)
                root.showCharge("charging")
        }
        function onChanged() {
            if (!Cfg.battery || !Battery.present)
                return
            const p = Battery.percent
            if (!Battery.pluggedIn && root.lastPercent > 0) {
                for (const level of (Cfg.lowBatteryLevels || [])) {
                    if (root.lastPercent > level && p <= level) {
                        root.showCharge("low")
                        break
                    }
                }
            }
            if (Battery.pluggedIn && Battery.full && !root.wasFull)
                root.showCharge("full")
            root.wasFull = Battery.full
            root.lastPercent = p
        }
    }
    property int lastPercent: -1
    property bool wasFull: true

    Connections {
        target: Transfers
        function onFinished(job) {
            if (Cfg.transfers)
                root.showDone(job)
        }
    }

    Connections {
        target: Phones
        function onSent(name, count) {
            root.showDone({ kind: "transfer", title: qsTr("Sending to"), name: name || qsTr("phone"), path: "" })
        }
    }

    Connections {
        target: Mpris
        function onTrackChanged() {
            if (Cfg.trackPeek && Mpris.playing && root.mode !== "expanded") {
                root.peekActive = true
                peekTimer.restart()
            }
        }
        function onChanged() {
            if (Mpris.playing)
                pauseGrace.stop()
            else if (root.wasPlaying)
                pauseGrace.restart()
            root.wasPlaying = Mpris.playing
        }
    }
    property bool wasPlaying: false

    Connections {
        target: Shell
        function onToggleRequested() {
            if (root.expanded) root.collapse()
            else root.expanded = true
        }
        function onDemoRequested(what) {
            switch (what) {
            case "charging": case "full": case "low":
                root.showCharge(what); break
            case "volume":
                root.showOsd({ kind: "volume", icon: "audio-volume-high", percent: 64, max: 100, text: "" }); break
            case "brightness":
                root.showOsd({ kind: "brightness", icon: "video-display-brightness", percent: 45, max: 100, text: "" }); break
            case "text":
                root.showOsd({ kind: "text", icon: "input-keyboard", percent: 0, max: 100, text: "English (US)" }); break
            case "transfer":
                Transfers.demo(); break
            case "dropzone":
                root.pendingTab = "shelf"
                expandedView.dropHover = true
                root.expanded = true
                dropzoneDemo.restart()
                break
            case "home": case "calendar": case "shelf": case "mirror": case "transfers":
                root.pendingTab = what
                if (root.expanded) expandedView.tab = what
                else root.expanded = true
                break
            case "notification":
                root.pushNotification({ appName: "Islet", summary: "Hello from the island",
                                        body: "Notifications from every app show up here.",
                                        icon: "image://icon/preferences-desktop-notification-bell",
                                        picture: "", urgency: 1 }); break
            }
        }
    }

    // Closing should feel quick and decisive: use a stiffer, less bouncy
    // spring for the shrink than for the playful opening.
    property bool snapping: false
    function collapse() {
        snapping = true
        snapReset.restart()
        expanded = false
    }
    Timer {
        id: snapReset
        interval: 650
        onTriggered: root.snapping = false
    }

    Timer {
        id: dropzoneDemo
        interval: 3500
        onTriggered: expandedView.dropHover = false
    }

    // Shown right away, or as the island closes if it is open at the time.
    function showDone(job) {
        doneJob = job
        doneActive = true
        doneTimer.restart()
    }

    onModeChanged: if (mode !== "expanded") lastCompactMode = mode
    onExpandedChanged: {
        if (!expanded)
            return
        // Open on the page that matches what the island was showing.
        expandedView.tab = pendingTab !== "" ? pendingTab
                         : lastCompactMode === "transfer" ? "transfers" : "home"
        pendingTab = ""
    }

    function showOsd(d) {
        osdData = d
        osdActive = true
        osdTimer.restart()
    }

    function showCharge(kind) {
        chargeKind = kind
        chargeActive = true
        chargeTimer.interval = kind === "low" ? 4500 : 3000
        chargeTimer.restart()
    }

    function pushNotification(n) {
        if (!Cfg.notifications)
            return
        if (Cfg.respectDoNotDisturb && Notifications.doNotDisturb)
            return
        if ((Cfg.ignoredApps || []).indexOf(n.appName) >= 0)
            return
        if (!n.summary && !n.body)
            return
        // An update to what is on screen (progress, edited message): replace in place.
        if (notif && notif.appName === n.appName && notif.summary === n.summary) {
            notif = n
            notifElapsed = 0
            return
        }
        if (!notif) {
            notif = n
            notifElapsed = 0
        } else {
            const q = notifQueue.slice()
            q.push(n)
            notifQueue = q.slice(-6)
        }
    }

    function nextNotification() {
        if (notifQueue.length > 0) {
            const q = notifQueue.slice()
            notif = q.shift()
            notifQueue = q
        } else {
            notif = null
        }
        notifElapsed = 0
    }

    Timer {
        id: osdTimer
        interval: Cfg.osdTimeout
        onTriggered: root.osdActive = false
    }
    Timer {
        id: chargeTimer
        interval: 3000
        onTriggered: root.chargeActive = false
    }
    Timer {
        id: doneTimer
        interval: 3200
        onTriggered: root.doneActive = false
    }
    Timer {
        id: peekTimer
        interval: Cfg.trackPeekDuration
        onTriggered: root.peekActive = false
    }
    Timer {
        id: pauseGrace
        interval: 6000
    }
    // Notification countdown only runs while it is actually on screen and
    // not being looked at.
    Timer {
        interval: 200
        repeat: true
        running: root.mode === "notification" && !root.hovered
        onTriggered: {
            root.notifElapsed += interval
            const limit = (root.notif && root.notif.urgency === 2) ? Cfg.notificationTimeout * 1.8 : Cfg.notificationTimeout
            if (root.notifElapsed >= limit)
                root.nextNotification()
        }
    }

    // hover-to-expand / leave-to-collapse
    Timer {
        id: hoverExpand
        interval: Cfg.hoverDelay
        onTriggered: if (root.hovered && root.mode !== "notification") root.expanded = true
    }
    Timer {
        id: leaveCollapse
        interval: Cfg.collapseDelay
        onTriggered: if (!root.hovered && !root.dragInside) root.collapse()
    }
    onHoveredChanged: {
        if (hovered) {
            leaveCollapse.stop()
            if (Cfg.expandOnHover && !expanded)
                hoverExpand.restart()
        } else {
            hoverExpand.stop()
            if (expanded && Cfg.collapseOnLeave)
                leaveCollapse.restart()
        }
    }

    HoverHandler {
        id: hover
    }

    // After a drop the pointer may already be gone; don't stay open forever.
    Timer {
        id: afterDrop
        interval: 1600
        onTriggered: if (!root.hovered && !root.dragInside && root.expanded && Cfg.collapseOnLeave) root.collapse()
    }

    // ------------------------------------------------------------------ input
    readonly property real earR: Math.min(14, 6 + Math.max(0, island.height - idleH) * 0.08)

    function updateInputRegion() {
        const pad = 6
        Shell.setInputRegion(island.x - earR - pad, 0,
                             island.width + 2 * (earR + pad),
                             Math.max(island.height, 4) + pad)
    }

    // Clicks on the island that no button took.
    MouseArea {
        id: hitArea
        x: island.x - root.earR - 6
        y: 0
        width: island.width + 2 * (root.earR + 6)
        height: Math.max(island.height, 4) + 6
        acceptedButtons: Qt.LeftButton | Qt.MiddleButton
        cursorShape: Qt.PointingHandCursor
        onClicked: (mouse) => {
            if (mouse.button === Qt.MiddleButton) {
                Mpris.playPause()
                return
            }
            switch (root.mode) {
            case "expanded":
                root.collapse()
                break
            case "notification":
                root.nextNotification()
                break
            case "done":
                root.doneActive = false
                if (root.doneJob && root.doneJob.path)
                    Transfers.reveal(root.doneJob.path)
                break
            default:
                root.osdActive = false
                root.expanded = true
            }
        }
        onWheel: (wheel) => {
            // Horizontal-ish scroll while media is shown skips tracks.
            if (!Mpris.hasPlayer || Math.abs(wheel.angleDelta.x) < 60)
                return
            if (wheel.angleDelta.x < 0) Mpris.next()
            else Mpris.previous()
        }
    }

    // Files, links or text dragged onto the notch open the shelf.
    DropArea {
        id: dropArea
        x: hitArea.x
        y: 0
        width: hitArea.width
        height: hitArea.height
        enabled: Cfg.shelf

        function targetAt(px, py) {
            const p = dropArea.mapToItem(expandedView, px, py)
            return expandedView.dropTargetAt(p.x, p.y)
        }

        onEntered: (drag) => {
            if (!drag.hasUrls && !drag.hasText) {
                drag.accepted = false
                return
            }
            drag.accept(Qt.CopyAction)
            leaveCollapse.stop()
            hoverExpand.stop()
            root.osdActive = false
            root.pendingTab = "shelf"
            if (root.expanded)
                expandedView.tab = "shelf"
            else
                root.expanded = true
            expandedView.dropHover = true
        }
        onPositionChanged: (drag) => expandedView.dropTarget = targetAt(drag.x, drag.y)
        onExited: {
            expandedView.dropHover = false
            expandedView.dropTarget = ""
            if (!root.hovered && Cfg.collapseOnLeave)
                leaveCollapse.restart()
        }
        onDropped: (drop) => {
            const target = targetAt(drop.x, drop.y)
            expandedView.dropHover = false
            expandedView.dropTarget = ""
            if (target.startsWith("phone:")) {
                const id = target.slice(6)
                if (drop.hasUrls)
                    Phones.send(id, drop.urls.map(u => u.toString()))
                else if (drop.hasText)
                    Phones.sendText(id, drop.text)
            } else if (drop.hasUrls) {
                Shelf.addUrls(drop.urls)
            } else if (drop.hasText) {
                Shelf.addText(drop.text)
            }
            drop.accept(Qt.CopyAction)
            afterDrop.restart()
        }
    }

    // ------------------------------------------------------------------ island
    Item {
        id: island

        width: root.target.width
        height: root.target.height
        x: Math.round((root.width - width) / 2)
        y: 0

        readonly property real radius: height <= root.idleH + 8
                                        ? height * 0.42
                                        : Math.min(32, 13 + (height - root.idleH) * 0.2)

        Behavior on width {
            SpringAnimation {
                spring: root.snapping ? Cfg.collapseSpring : Cfg.spring
                damping: root.snapping ? Cfg.collapseDamping : Cfg.damping
                mass: Cfg.mass
                epsilon: 0.25
            }
        }
        Behavior on height {
            SpringAnimation {
                spring: root.snapping ? Cfg.collapseSpring : Cfg.spring
                damping: root.snapping ? Cfg.collapseDamping : Cfg.damping + 0.04
                mass: Cfg.mass
                epsilon: 0.25
            }
        }

        onXChanged: root.updateInputRegion()
        onWidthChanged: root.updateInputRegion()
        onHeightChanged: root.updateInputRegion()
        Component.onCompleted: root.updateInputRegion()

        RectangularShadow {
            anchors.fill: body
            anchors.topMargin: 12
            visible: Cfg.shadow && island.height > root.idleH + 12
            radius: island.radius
            blur: 26
            offset.y: 8
            color: Qt.rgba(0, 0, 0, Math.min(0.55, (island.height - root.idleH) / 120))
        }

        // concave shoulders that melt the notch into the top edge
        Shape {
            id: leftEar
            anchors.right: body.left
            width: root.earR
            height: root.earR
            visible: island.height > 0.5
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                fillColor: body.color
                strokeColor: "transparent"
                strokeWidth: 0
                PathSvg {
                    path: { const r = root.earR; return "M0 0 L" + r + " 0 L" + r + " " + r + " A" + r + " " + r + " 0 0 0 0 0 Z" }
                }
            }
        }
        Shape {
            id: rightEar
            anchors.left: body.right
            width: root.earR
            height: root.earR
            visible: island.height > 0.5
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                fillColor: body.color
                strokeColor: "transparent"
                strokeWidth: 0
                PathSvg {
                    path: { const r = root.earR; return "M0 0 L" + r + " 0 A" + r + " " + r + " 0 0 0 0 " + r + " Z" }
                }
            }
        }

        Rectangle {
            id: body
            anchors.fill: parent
            color: Cfg.background
            topLeftRadius: 0
            topRightRadius: 0
            bottomLeftRadius: Math.min(island.radius, height / 2)
            bottomRightRadius: Math.min(island.radius, height / 2)
            antialiasing: true
        }

        // -------------------------------------------------------------- content
        Item {
            id: content
            anchors.fill: parent
            clip: true

            MediaCompact {
                id: mediaView
                anchors.horizontalCenter: parent.horizontalCenter
                width: island.width
                islandHeight: root.idleH
                shown: root.mode === "media"
            }

            OsdView {
                id: osdView
                anchors.horizontalCenter: parent.horizontalCenter
                width: implicitWidth
                islandHeight: root.idleH + 2
                osd: root.osdData
                shown: root.mode === "osd"
            }

            ChargingView {
                id: chargingView
                anchors.horizontalCenter: parent.horizontalCenter
                width: implicitWidth
                islandHeight: root.idleH
                kind: root.chargeKind
                shown: root.mode === "charging"
            }

            NotificationView {
                id: notificationView
                anchors.horizontalCenter: parent.horizontalCenter
                width: implicitWidth
                height: implicitHeight
                notification: root.notif
                queued: root.notifQueue.length
                shown: root.mode === "notification"
            }

            TrackPeek {
                id: peekView
                anchors.horizontalCenter: parent.horizontalCenter
                width: implicitWidth
                height: implicitHeight
                shown: root.mode === "peek"
            }

            TransferCompact {
                id: transferView
                anchors.horizontalCenter: parent.horizontalCenter
                width: island.width
                islandHeight: root.idleH
                shown: root.mode === "transfer"
            }

            TransferDone {
                id: doneView
                anchors.horizontalCenter: parent.horizontalCenter
                width: implicitWidth
                islandHeight: root.idleH
                job: root.doneJob
                shown: root.mode === "done"
            }

            ExpandedView {
                id: expandedView
                anchors.horizontalCenter: parent.horizontalCenter
                width: implicitWidth
                height: implicitHeight
                shown: root.mode === "expanded"
            }
        }
    }
}
