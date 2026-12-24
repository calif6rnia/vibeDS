import QtQuick
import "components"

// Original on the left, remaster on the right, with a divider that can be dragged over the running game.
Item {
    id: root
    property var view: null
    property bool usable: false
    property bool on: false
    property bool holding: false            // the whole picture shows the original while the shortcut is held
    property real pos: 0.5                  // share of the main screen, from the left
    readonly property bool shown: on && usable && !holding
    readonly property rect r: Layout.mainRect
    function set(p) { sweep.stop(); pos = Math.max(0, Math.min(1, p)) }
    function start() { if (!usable) return; on = true; if (Theme.reduce) pos = 0.5; else sweep.restart() }
    function stop() { sweep.stop(); on = false }
    // Tap: divider on or off. Hold: the original for as long as the button is down.
    function key(down) {
        if (down) { if (usable) hold.restart(); return }
        if (hold.running) { hold.stop(); if (on) stop(); else start() }
        holding = false
    }
    onUsableChanged: if (!usable) { stop(); hold.stop(); holding = false }
    readonly property bool front: Window.active
    onFrontChanged: if (!front) { hold.stop(); holding = false }      // the release goes to another window
    Timer { id: hold; interval: 260; onTriggered: root.holding = true }
    SequentialAnimation { id: sweep
        NumberAnimation { target: root; property: "pos"; from: 0; to: 1; duration: 1100; easing.type: Easing.InOutCubic }
        NumberAnimation { target: root; property: "pos"; to: 0.5; duration: 700; easing.type: Easing.InOutCubic } }
    Binding { target: root.view; property: "splitCompare"; value: root.shown ? Math.max(0.0001, root.pos) : 0; when: root.view !== null; restoreMode: Binding.RestoreNone }
    Binding { target: root.view; property: "compareStandard"; value: true; when: root.view !== null && root.holding; restoreMode: Binding.RestoreBindingOrValue }

    component Tag: Rectangle { property alias text: t.text; y: root.r.y + 14; width: t.implicitWidth + 22; height: 28; radius: 14; color: "#a8101319"; border.width: 1; border.color: "#24ffffff"
        Text { id: t; anchors.centerIn: parent; color: "white"; font.family: Theme.fontText; font.pixelSize: 13; font.weight: Font.Medium } }
    Tag { objectName: "split_left"; text: "Original"; x: bar.cx - width - 14; opacity: x > 4 ? 1 : 0 }
    Tag { objectName: "split_right"; text: "Remaster"; x: bar.cx + 14; opacity: x + width < root.width - 4 ? 1 : 0 }
    Item {
        id: bar; objectName: "split_bar"
        readonly property real cx: root.r.x + root.r.width * root.pos
        x: cx - width / 2; y: root.r.y; width: 44; height: root.r.height
        Rectangle { anchors.horizontalCenter: parent.horizontalCenter; width: 4; height: parent.height; color: "#50000000" }
        Rectangle { anchors.horizontalCenter: parent.horizontalCenter; width: 2; height: parent.height; color: "#ffffff" }
        Rectangle { id: knob; anchors.centerIn: parent; width: 44; height: 44; radius: 22; color: Qt.rgba(0.04, 0.08, 0.075, 0.82); border.width: 2; border.color: "#ffffff"; scale: drag.pressed ? 0.92 : drag.containsMouse ? 1.06 : 1
            Behavior on scale { NumberAnimation { duration: 120 * Theme.motion } }
            Icon { anchors.centerIn: parent; name: "compare"; size: 22; color: "#ffffff" } }
        MouseArea { id: drag; objectName: "split_drag"; anchors.centerIn: parent; width: 44; height: parent.height; hoverEnabled: true; preventStealing: true; cursorShape: Qt.SplitHCursor
            property real off: 0
            onPressed: function (m) { off = mapToItem(root, m.x, m.y).x - bar.cx; root.set(root.pos) }
            onPositionChanged: function (m) { if (pressed) root.set((mapToItem(root, m.x, m.y).x - off - root.r.x) / Math.max(1, root.r.width)) } }
    }
}
