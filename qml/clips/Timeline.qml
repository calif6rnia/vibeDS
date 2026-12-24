import QtQuick
import "../components"
import "fmt.js" as Fmt

// Scrubber with frame ticks and camera keys. Seeks are throttled; the last position is always sent.
Item {
    id: tl
    property int frame: 0
    property int frameCount: 1
    property var keys: []
    property int selectedKey: -1
    property bool seeking: false
    readonly property int lastFrame: Math.max(1, frameCount - 1)
    property int shownFrame: dragging ? dragFrame : frame
    property bool dragging: false
    property int dragFrame: 0
    property int sentFrame: -1
    signal seekRequested(int frame)
    signal scrubStarted()
    signal scrubEnded()
    signal keySelected(int index)
    signal keyMoved(int index, int frame)
    signal keyRemoveRequested(int index)

    implicitHeight: 54
    readonly property real inset: 12
    readonly property real span: Math.max(1, width - inset * 2)
    function xOf(f) { return inset + span * Math.max(0, Math.min(1, f / lastFrame)) }
    function frameAt(px) { return Math.round(Math.max(0, Math.min(1, (px - inset) / span)) * lastFrame) }

    Accessible.role: Accessible.Slider
    Accessible.name: "Timeline, " + Fmt.frameTime(shownFrame)

    Timer {
        id: throttle
        interval: 55; repeat: true; running: tl.dragging
        onTriggered: if (tl.dragFrame !== tl.sentFrame && !tl.seeking) { tl.sentFrame = tl.dragFrame; tl.seekRequested(tl.dragFrame) }
    }
    // Ticks: every frame when there is room, else every 10 frames, seconds always
    Canvas {
        id: ticks
        anchors { left: parent.left; right: parent.right; top: parent.top }
        height: 12
        property color c: Theme.ink3
        onCChanged: requestPaint()
        onWidthChanged: requestPaint()
        Connections { target: tl; function onFrameCountChanged() { ticks.requestPaint() } }
        onPaint: {
            var g = getContext("2d"); g.reset()
            var px = tl.span / tl.lastFrame
            var steps = [1, 5, 10, 30, 60, 300, 600, 1800, 3600, 18000, 36000], step = steps[steps.length - 1]
            for (var i = 0; i < steps.length; i++) if (steps[i] * px >= 5) { step = steps[i]; break }
            var major = 60; for (i = 0; i < steps.length; i++) if (steps[i] * px >= 56 && steps[i] >= 60) { major = steps[i]; break }
            g.strokeStyle = c
            for (var f = 0; f <= tl.lastFrame; f += step) {
                var big = f % major === 0, x = Math.round(tl.xOf(f)) + 0.5
                g.globalAlpha = big ? 0.9 : 0.35
                g.beginPath(); g.moveTo(x, big ? 2 : 7); g.lineTo(x, 12); g.stroke()
            }
        }
    }
    MouseArea {
        id: scrub
        anchors { left: parent.left; right: parent.right; top: parent.top }
        height: 34
        cursorShape: Qt.PointingHandCursor
        preventStealing: true
        onPressed: (m) => { tl.scrubStarted(); tl.dragging = true; tl.dragFrame = tl.frameAt(m.x); tl.sentFrame = tl.dragFrame; tl.seekRequested(tl.dragFrame) }
        onPositionChanged: (m) => { if (pressed) tl.dragFrame = tl.frameAt(m.x) }
        onReleased: { if (tl.dragFrame !== tl.sentFrame) tl.seekRequested(tl.dragFrame); hold.restart() }
        onCanceled: { tl.dragging = false; tl.scrubEnded() }
    }
    // Keep showing the requested frame until the backend has caught up, so the knob does not jump back
    Timer { id: hold; interval: 60; repeat: true; property int n: 0; onRunningChanged: n = 0
        onTriggered: if (tl.frame === tl.dragFrame || (!tl.seeking && ++n > 8)) { stop(); if (!scrub.pressed) { tl.dragging = false; tl.scrubEnded() } } }

    Rectangle { x: tl.inset; y: 20; width: tl.span; height: 5; radius: 2.5; color: Theme.fillHover }
    Rectangle { x: tl.inset; y: 20; width: Math.max(5, tl.xOf(tl.shownFrame) - tl.inset); height: 5; radius: 2.5; color: Theme.accent }
    Rectangle {
        id: knob
        width: 20; height: 20; radius: 10
        x: tl.xOf(tl.shownFrame) - 10; y: 12.5
        color: "white"
        border.width: 1; border.color: Theme.dark ? "#30000000" : "#26101828"
        scale: scrub.pressed ? 1.25 : scrub.containsMouse ? 1.1 : 1
        Behavior on scale { enabled: !Cfg.ui_reduce_motion; SpringAnimation { spring: 5; damping: 0.4 } }
        Rectangle {   // seeking pulse
            anchors.fill: parent; radius: 10; color: "transparent"; border.width: 2; border.color: Theme.accent; visible: tl.seeking
            SequentialAnimation on scale { running: tl.seeking && !Cfg.ui_reduce_motion; loops: Animation.Infinite; NumberAnimation { from: 1; to: 1.7; duration: 650 } }
            SequentialAnimation on opacity { running: tl.seeking && !Cfg.ui_reduce_motion; loops: Animation.Infinite; NumberAnimation { from: 1; to: 0; duration: 650 } }
        }
    }
    Repeater {
        model: tl.keys
        delegate: Item {
            id: k
            required property int index
            required property var modelData
            readonly property int keyFrame: modelData.frame !== undefined ? modelData.frame : modelData
            property int moveTo: keyFrame
            property bool held: false
            x: tl.xOf(held ? moveTo : keyFrame) - 12
            y: 31; width: 24; height: 22
            z: held ? 3 : tl.selectedKey === index ? 2 : 1
            Accessible.role: Accessible.Button
            Accessible.name: "Camera key " + (index + 1) + " at " + Fmt.frameTime(keyFrame)
            activeFocusOnTab: true
            onActiveFocusChanged: if (activeFocus) tl.keySelected(index)
            Keys.onDeletePressed: tl.keyRemoveRequested(index)
            Rectangle {
                anchors.centerIn: parent
                width: 12; height: 12; radius: 2.5; rotation: 45; antialiasing: true
                color: tl.selectedKey === k.index ? "#ffb020" : (Theme.dark ? "#d8a23c" : "#f0a51e")
                border.width: tl.selectedKey === k.index || k.activeFocus ? 2 : 1
                border.color: tl.selectedKey === k.index || k.activeFocus ? Theme.accent : "#66ffffff"
                scale: k.held ? 1.35 : ma.containsMouse || tl.selectedKey === k.index ? 1.18 : 1
                Behavior on scale { enabled: !Cfg.ui_reduce_motion; SpringAnimation { spring: 5; damping: 0.4 } }
            }
            Rectangle {
                visible: k.held
                anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.top; bottomMargin: 18 }
                width: kt.implicitWidth + 14; height: 22; radius: 11; color: Theme.accent
                Text { id: kt; anchors.centerIn: parent; color: "white"; text: Fmt.frameTime(k.moveTo); font.family: Theme.fontText; font.pixelSize: 12 }
            }
            MouseArea {
                id: ma
                anchors.fill: parent
                hoverEnabled: true; preventStealing: true
                acceptedButtons: Qt.LeftButton | Qt.RightButton
                cursorShape: Qt.SizeHorCursor
                property real startX: 0
                onPressed: (m) => { startX = m.x; k.moveTo = k.keyFrame; tl.keySelected(k.index); k.forceActiveFocus(Qt.MouseFocusReason) }
                onPositionChanged: (m) => {
                    if (!(pressedButtons & Qt.LeftButton)) return
                    if (!k.held && Math.abs(m.x - startX) < 4) return
                    k.held = true; k.moveTo = tl.frameAt(k.mapToItem(tl, m.x, 0).x)
                }
                onReleased: { if (k.held) { var i = k.index, f = k.moveTo; k.held = false; if (f !== k.keyFrame) tl.keyMoved(i, f) } }
                onCanceled: k.held = false
            }
        }
    }
}
