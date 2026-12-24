import QtQuick
import "components"
import "clips"
import "clips/fmt.js" as Fmt

// Floating editor over the replay picture. Fill the game view with it; it shows itself while Replay.active.
FocusScope {
    id: ed
    anchors.fill: parent
    property string clipName: Replay.name || ""
    property bool loop: false
    property int selectedKey: -1
    property bool resumeAfterScrub: false
    property bool cameraOpen: width >= 760
    readonly property bool compact: width < 760
    readonly property var keys: Replay.keys || []
    readonly property int keyHere: { for (var i = 0; i < keys.length; i++) if (kf(i) === Replay.frame) return i; return -1 }
    signal closed()
    // The page that opened the clip may still hold the focus while it fades out: shortcuts need it here
    readonly property bool focusLost: enabled && !activeFocus && !modal
    onFocusLostChanged: if (focusLost) refocus.restart()
    Timer { id: refocus; interval: 60; running: ed.focusLost; repeat: true; onTriggered: if (ed.focusLost) stage.forceActiveFocus() }
    component KeyMark: Rectangle { y: 14.5; width: 7; height: 7; radius: 1.5; rotation: 45; antialiasing: true; color: "#f0a51e" }
    function kf(i) { var k = keys[i]; return k === undefined ? -1 : k.frame !== undefined ? k.frame : k }

    visible: opacity > 0.01
    enabled: Replay.active
    opacity: Replay.active ? 1 : 0
    Behavior on opacity { NumberAnimation { duration: 180 } }
    onEnabledChanged: if (enabled) { selectedKey = -1; stage.forceActiveFocus(); say(clipName ? "Clip " + clipName + " (" + Fmt.frameTime(Replay.frameCount) + ")" : "Replay ready (" + Fmt.frameTime(Replay.frameCount) + ")") }
    Component.onCompleted: if (enabled) { stage.forceActiveFocus(); say("Clip " + clipName + " (" + Fmt.frameTime(Replay.frameCount) + ")"); if (Replay.exporting) Qt.callLater(exportSheet.show) }

    function say(t) { if (!t) return; pillTimer.interval = 2600; pill.text = t; pill.shown = true; pillTimer.restart() }
    function toggle() {
        if (Replay.playing) { Replay.pause(); say("Paused. Press . to step one frame") }
        else { if (Replay.frame >= Replay.frameCount - 1) Replay.seek(0); Replay.freeCamera = false; Replay.play() }
    }
    function step(n) { if (Replay.playing) Replay.pause(); Replay.step(n) }
    function skip(sec) { Replay.seek(Math.max(0, Math.min(Replay.frameCount - 1, Replay.frame + Math.round(sec * Fmt.FPS)))) }
    function addKey() {
        if (Replay.playing) Replay.pause()
        var had = keyHere >= 0
        Replay.addKey()
        say((had ? "Camera key updated at " : "Camera key added at ") + Fmt.frameTime(Replay.frame))
        Qt.callLater(() => { selectedKey = keyHere })
    }
    function removeKey(i) { if (i < 0 || i >= keys.length) return; var t = Fmt.frameTime(kf(i)); Replay.removeKey(i); selectedKey = -1; say("Camera key removed at " + t) }
    function goKey(i) { if (i < 0) return; Replay.goToKey(i); selectedKey = i; say("Camera key " + (i + 1) + " of " + keys.length) }
    function neighbour(dir) {
        var best = -1
        for (var i = 0; i < keys.length; i++) { var f = kf(i); if (dir < 0 ? f < Replay.frame && (best < 0 || f > kf(best)) : f > Replay.frame && (best < 0 || f < kf(best))) best = i }
        return best
    }
    function jump(dir) { goKey(neighbour(dir)) }
    function resetCamera() { Replay.resetCamera(); Replay.freeCamera = false; say("Camera reset to the game’s view") }
    function clamp(v, a, b) { return Math.max(a, Math.min(b, v)) }
    function touchCam() { if (Replay.playing) Replay.pause(); if (!Replay.freeCamera) Replay.freeCamera = true }
    function orbit(dx, dy) { touchCam(); var y = Replay.cam.yaw + dx; Replay.cam.yaw = y > 180 ? y - 360 : y < -180 ? y + 360 : y; Replay.cam.pitch = clamp(Replay.cam.pitch + dy, -89, 89) }
    function pan(dx, dy) { touchCam(); Replay.cam.panX = clamp(Replay.cam.panX + dx, -2, 2); Replay.cam.panY = clamp(Replay.cam.panY + dy, -2, 2) }
    function close() { exportSheet.closeSheet(); Replay.close(); closed() }

    Connections {
        target: Replay
        ignoreUnknownSignals: true
        function onNotice(t) { ed.say(t) }
        function onExportingChanged() { if (Replay.exporting && !exportSheet.open) exportSheet.show() }
        function onVerifyChanged() { ed.say(Replay.verifying ? "Checking the replay…" : Replay.verifyResult); if (!Replay.verifying) pillTimer.interval = 8000 }
        function onErrorChanged() { if (Replay.error) ed.say(Replay.error) }
        function onFrameChanged() { if (ed.loop && Replay.playing && Replay.frame >= Replay.frameCount - 1) { Replay.seek(0); Replay.play() } }
        function onPlayingChanged() { if (!Replay.playing && Replay.active && ed.loop && Replay.frame >= Replay.frameCount - 1) { Replay.seek(0); Replay.play() } }
    }
    readonly property bool modal: exportSheet.open || confirm.open
    // The picture keeps clear of the panels: the bar below, and the camera panel beside it (above the bar in a narrow window)
    readonly property bool camShown: cameraOpen && cam.room > 120
    readonly property real sideRoom: camShown && !compact ? cam.width + 32 : 0
    readonly property real lowRoom: !Replay.active ? 0 : Math.min(height - Math.min(180, height * 0.38), dock.height + (compact ? 24 : 32) + (compact && camShown ? cam.height + 10 : 0))
    readonly property var insets: !Replay.active ? [0, 0, 0, 0] : [cam.onLeft ? sideRoom : 0, 0, cam.onLeft ? 0 : sideRoom, lowRoom]
    onInsetsChanged: Layout.setInsets(insets[0], insets[1], insets[2], insets[3])
    Component.onDestruction: Layout.setInsets(0, 0, 0, 0)
    readonly property bool sticks: typeof Pad.leftX === "number" && typeof Pad.rightX === "number"
    FrameAnimation {
        running: Replay.active && ed.sticks
        onTriggered: {
            var dz = Cfg.in_deadzone || 0.18, f = (v) => Math.abs(v) < dz ? 0 : v
            var ax = f(Pad.rightX), ay = f(Pad.rightY), bx = f(Pad.leftX), by = f(Pad.leftY)
            if (ax || ay) ed.orbit(ax * 110 * frameTime, ay * 80 * frameTime)
            if (bx || by) ed.pan(bx * 0.9 * frameTime, -by * 0.9 * frameTime)
        }
    }

    Keys.onPressed: (e) => {
        if (ed.modal || (e.modifiers & Qt.AltModifier)) return      // Alt+Enter is full screen
        var c = Nav.showFocus && !stage.activeFocus ? Nav.current() : null
        if (c && (e.key === Qt.Key_Left || e.key === Qt.Key_Right) && typeof c.navAdjust === "function") { c.navAdjust(e.key === Qt.Key_Left ? "left" : "right"); e.accepted = true; return }
        e.accepted = true
        switch (e.key) {
        case Qt.Key_Space: ed.toggle(); break
        case Qt.Key_Comma: ed.step(-1); break
        case Qt.Key_Period: ed.step(1); break
        case Qt.Key_Left: ed.skip(-1); break
        case Qt.Key_Right: ed.skip(1); break
        case Qt.Key_BracketLeft: ed.jump(-1); break
        case Qt.Key_BracketRight: ed.jump(1); break
        case Qt.Key_Home: Replay.seek(0); break
        case Qt.Key_End: Replay.seek(Replay.frameCount - 1); break
        case Qt.Key_K: ed.addKey(); break
        case Qt.Key_L: ed.loop = !ed.loop; ed.say(ed.loop ? "Loop on" : "Loop off"); break
        case Qt.Key_C: ed.cameraOpen = !ed.cameraOpen; break
        case Qt.Key_R: ed.resetCamera(); break
        case Qt.Key_Delete: case Qt.Key_Backspace: ed.removeKey(ed.selectedKey >= 0 ? ed.selectedKey : ed.keyHere); break
        case Qt.Key_Up: Nav.move("up"); break
        case Qt.Key_Down: Nav.move("down"); break
        case Qt.Key_Return: case Qt.Key_Enter: if (c) Nav.accept(); else ed.toggle(); break
        case Qt.Key_Escape: ed.close(); break
        default: e.accepted = false
        }
    }

    MouseArea {
        id: stage
        anchors.fill: parent
        focus: true
        // Controller (through Nav): left/right step one frame, A adds a camera key, down reaches the controls
        property bool navigable: true
        property bool navPreferred: true
        property real focusRadius: 0
        function navAdjust(dir) { if (dir === "left") { ed.step(-1); return true } if (dir === "right") { ed.step(1); return true } return false }
        function navAccept() { ed.addKey() }
        acceptedButtons: Qt.LeftButton | Qt.RightButton | Qt.MiddleButton
        cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
        Accessible.name: "Replay picture. Drag to orbit, right-drag to pan, wheel to zoom."
        property real lx: 0
        property real ly: 0
        property bool moved: false
        onPressed: (m) => { forceActiveFocus(Qt.MouseFocusReason); lx = m.x; ly = m.y; moved = false }
        onPositionChanged: (m) => {
            var dx = m.x - lx, dy = m.y - ly
            if (!moved && Math.abs(dx) + Math.abs(dy) < 5) return
            moved = true; lx = m.x; ly = m.y
            if (pressedButtons & (Qt.RightButton | Qt.MiddleButton) || m.modifiers & Qt.ShiftModifier) ed.pan(dx / Math.max(1, height) * 2, -dy / Math.max(1, height) * 2)
            else ed.orbit(dx * 0.3, dy * 0.3)
        }
        onWheel: (w) => { ed.touchCam(); Replay.cam.zoom = ed.clamp(Replay.cam.zoom * Math.pow(1.0012, w.angleDelta.y), 0.25, 4) }
        onDoubleClicked: ed.resetCamera()
    }

    // Status pill
    Item {
        id: pill
        property string text
        property bool shown: false
        Timer { id: pillTimer; interval: 2600; onTriggered: pill.shown = false }
        width: Math.min(ed.width - 32, pt.implicitWidth + 32); height: 36
        anchors.horizontalCenter: parent.horizontalCenter
        y: shown ? 16 : 4
        opacity: shown || Replay.seeking ? 1 : 0
        visible: opacity > 0.01
        Behavior on y { enabled: !Cfg.ui_reduce_motion; SpringAnimation { spring: 4; damping: 0.42 } }
        Behavior on opacity { NumberAnimation { duration: 160 } }
        Glass { anchors.fill: parent; radius: 18; tintStrength: 0.84; depth: 1 }
        Text { id: pt; anchors { fill: parent; leftMargin: 16; rightMargin: 16 } horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight; text: Replay.seeking && !pill.shown ? "Seeking…" : pill.text; color: Theme.ink; font.family: Theme.fontText; font.pixelSize: 13; font.weight: Font.Medium; font.features: ({ "tnum": 1 }); textFormat: Text.PlainText; Accessible.role: Accessible.StaticText; Accessible.name: text }
    }

    // Camera inspector
    Item {
        id: cam; objectName: "clip_camera"
        readonly property real room: ed.height - dock.height - (ed.compact ? 34 + Math.min(180, ed.height * 0.38) : 90)
        width: Math.min(312, ed.width - 24)
        height: Math.min(camCol.height + 32, room)
        // On the side the second screen is not on
        readonly property bool onLeft: Layout.hasSecond === true && (Layout.dual || Cfg.disp_pip_x > 0.5)
        x: onLeft ? (ed.cameraOpen ? 16 : -width - 20) : ed.width - (ed.cameraOpen ? width + 16 : -20)
        y: ed.compact ? dock.y - height - 10 : 64
        opacity: ed.cameraOpen ? 1 : 0
        visible: opacity > 0.01 && room > 120
        enabled: ed.cameraOpen
        Behavior on x { enabled: !Cfg.ui_reduce_motion; SpringAnimation { spring: 3.6; damping: 0.42; epsilon: 0.2 } }
        Behavior on opacity { NumberAnimation { duration: 160 } }
        Glass { anchors.fill: parent; radius: 24; tintStrength: 0.84; depth: 1 }
        MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons; onWheel: (w) => w.accepted = true }
        Flickable {
            anchors { fill: parent; margins: 16 }
            contentHeight: camCol.height; clip: contentHeight > height + 1; interactive: contentHeight > height + 1; boundsBehavior: Flickable.StopAtBounds
            Column {
                id: camCol
                width: parent.width; spacing: 10
                Item { width: parent.width; height: 24
                    Text { anchors.verticalCenter: parent.verticalCenter; text: "Camera"; color: Theme.ink; font.family: Theme.fontText; font.pixelSize: 16; font.weight: Font.DemiBold }
                    Text { anchors { right: parent.right; verticalCenter: parent.verticalCenter } text: Replay.freeCamera ? "Unsaved angle" : ed.keys.length ? "Following keys" : "Game view"; color: Replay.freeCamera ? Theme.accent : Theme.ink2; font.family: Theme.fontText; font.pixelSize: 12 }
                }
                CameraInspector { width: parent.width; onEdited: if (Replay.playing) Replay.pause() }
                Row { width: parent.width; spacing: 8
                    GlassButton { width: (parent.width - 8) / 2; height: 30; text: "Reset"; icon: "reset"; onClicked: ed.resetCamera() }
                    GlassButton { width: (parent.width - 8) / 2; height: 30; text: "Clear keys"; icon: "trash"; enabled: ed.keys.length > 0; onClicked: confirm.ask("Clear all camera keys?", "This removes " + Fmt.plural(ed.keys.length, "key", "keys") + " from the clip.", "Clear keys", true, () => { Replay.clearKeys(); ed.selectedKey = -1; ed.say("Camera keys cleared") }) }
                }
            }
        }
    }

    // Dock
    Item {
        id: dock; objectName: "clip_bar"
        width: Math.min(ed.width - 24, 1040)
        height: dockCol.height + 26
        anchors.horizontalCenter: parent.horizontalCenter
        y: ed.height - height - (ed.compact ? 12 : 20) + (Replay.active ? 0 : 40)
        Behavior on y { enabled: !Cfg.ui_reduce_motion; SpringAnimation { spring: 3.6; damping: 0.42; epsilon: 0.2 } }
        Glass { anchors.fill: parent; radius: 26; tintStrength: 0.84; depth: 1 }
        MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons; onWheel: (w) => w.accepted = true }
        Column {
            id: dockCol
            x: 14; y: 13; width: parent.width - 28; spacing: 4
            Item {
                width: parent.width; height: 24
                Text { id: st; x: 12; anchors.verticalCenter: parent.verticalCenter; text: Replay.exporting ? "Exporting " + Math.floor(Replay.exportProgress * 100) + "%" : Replay.seeking ? "Seeking" : Replay.playing ? "Playing" : "Paused"; color: Theme.accent; font.family: Theme.fontText; font.pixelSize: 13; font.weight: Font.DemiBold }
                Text { anchors { left: st.right; leftMargin: 12; right: tm.left; rightMargin: 12; verticalCenter: parent.verticalCenter } elide: Text.ElideRight; textFormat: Text.PlainText; text: ed.clipName ? ed.clipName : Fmt.plural(ed.keys.length, "camera key", "camera keys"); color: Theme.ink2; font.family: Theme.fontText; font.pixelSize: 13 }
                Text { id: tm; anchors { right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter } text: Fmt.frameTime(tl.shownFrame) + " / " + Fmt.frameTime(Replay.frameCount); color: Theme.ink; font.family: Theme.fontText; font.pixelSize: 13; font.features: ({ "tnum": 1 }) }
            }
            Timeline {
                id: tl
                width: parent.width
                frame: Replay.frame; frameCount: Replay.frameCount; keys: ed.keys; selectedKey: ed.selectedKey; seeking: Replay.seeking
                onScrubStarted: { ed.resumeAfterScrub = Replay.playing; if (Replay.playing) Replay.pause(); stage.forceActiveFocus() }
                onSeekRequested: (f) => Replay.seek(f)
                onScrubEnded: if (ed.resumeAfterScrub) { ed.resumeAfterScrub = false; Replay.play() }
                onKeySelected: (i) => { if (ed.selectedKey !== i || ed.keyHere !== i) ed.goKey(i) }
                onKeyMoved: (i, f) => { Replay.moveKey(i, f); ed.say("Camera key moved to " + Fmt.frameTime(f)); Qt.callLater(() => { for (var n = 0; n < ed.keys.length; n++) if (ed.kf(n) === f) ed.selectedKey = n }) }
                onKeyRemoveRequested: (i) => ed.removeKey(i)
            }
            Flow {
                id: controls
                width: parent.width; spacing: ed.compact ? 4 : 6
                readonly property bool oneRow: width >= 860
                IconButton { icon: "left"; tip: "Previous key  ["; enabled: { Replay.frame; return ed.keys.length > 0 && ed.neighbour(-1) >= 0 } onClicked: ed.jump(-1); KeyMark { x: 22 } }
                GlassButton { kind: "quiet"; width: 46; text: "−1 s"; tip: "Back one second  ←"; onClicked: ed.skip(-1) }
                IconButton { icon: "stepb"; tip: "Previous frame  ,"; onClicked: ed.step(-1) }
                IconButton { id: playBtn; icon: Replay.playing ? "pause" : "play"; plain: false; filled: true; tip: Replay.playing ? "Pause  Space" : "Play  Space"; onClicked: ed.toggle() }
                IconButton { icon: "stepf"; tip: "Next frame  ."; onClicked: ed.step(1) }
                GlassButton { kind: "quiet"; width: 46; text: "+1 s"; tip: "Forward one second  →"; onClicked: ed.skip(1) }
                IconButton { icon: "right"; tip: "Next key  ]"; enabled: { Replay.frame; return ed.keys.length > 0 && ed.neighbour(1) >= 0 } onClicked: ed.jump(1); KeyMark { x: 7 } }
                IconButton { icon: "loop"; tip: "Loop  L"; checked: ed.loop; onClicked: ed.loop = !ed.loop }
                Item { visible: controls.oneRow; height: 1; width: Math.max(0, controls.width - 8 * 46 - rightTools.width - 12) }
                Row {
                    id: rightTools
                    spacing: ed.compact ? 4 : 6
                    GlassButton { icon: ed.keyHere >= 0 ? "check" : "plus"; text: ed.keyHere >= 0 ? "Update key" : "Add key"; kind: Replay.freeCamera ? "primary" : "normal"; onClicked: ed.addKey() }
                    IconButton { icon: "trash"; tip: "Delete key  Del"; enabled: ed.selectedKey >= 0 || ed.keyHere >= 0; onClicked: ed.removeKey(ed.selectedKey >= 0 ? ed.selectedKey : ed.keyHere) }
                    IconButton { icon: "camera"; tip: "Camera controls  C"; checked: ed.cameraOpen; onClicked: ed.cameraOpen = !ed.cameraOpen }
                    IconButton { icon: "profile"; tip: "Verify that the replay is exact"; enabled: Replay.verifying !== true && !Replay.exporting; onClicked: { var t = Replay.verify(); if (t) ed.say(t) } }
                    IconButton { objectName: "ex_open"; icon: "export"; tip: "Export video"; onClicked: { if (Replay.playing) Replay.pause(); exportSheet.show() } }
                    GlassButton { id: closeBtn; text: "Close"; onClicked: ed.close() }
                }
            }
        }
    }
    Sheet { id: exportSheet; title: "Export video"; text: ed.keys.length ? "Uses your " + Fmt.plural(ed.keys.length, "camera key", "camera keys") + "." : "No camera keys, so the video uses the game’s own camera."; sheetWidth: 440; ExportPanel { width: parent.width } }
    PromptSheet { id: confirm }
}
