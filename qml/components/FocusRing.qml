import QtQuick

// One halo for the whole window: springs to whatever control has focus.
Item {
    id: root
    property Item target: null
    readonly property bool on: Nav.showFocus && target !== null && target.visible
    visible: opacity > 0.01
    opacity: on ? 1 : 0
    Behavior on opacity { NumberAnimation { duration: 120 * Theme.motion } }
    z: 800
    property bool fresh: true
    property real glideEnd: 0          // springs only on the way to another control; a control that moves by itself (page slide, scrolling) keeps its ring
    function sync() {
        if (!target || !parent) return
        var p = target.mapToItem(parent, 0, 0)
        fresh = halo.width < 2 || opacity < 0.05 || Date.now() > glideEnd
        halo.x = p.x - 4; halo.y = p.y - 4; halo.width = target.width + 8; halo.height = target.height + 8
        halo.radius = Math.min(halo.height / 2, (target.focusRadius !== undefined ? target.focusRadius : Theme.rCtl) + 4)
    }
    onTargetChanged: { glideEnd = opacity > 0.5 ? Date.now() + 450 : 0; sync() }
    FrameAnimation { running: root.on; onTriggered: root.sync() }
    Rectangle {
        id: halo; color: "transparent"; border.width: 2.5; border.color: Theme.accent
        Behavior on x { enabled: !Theme.reduce && !root.fresh; SpringAnimation { spring: 7; damping: 0.55; epsilon: 0.2 } }
        Behavior on y { enabled: !Theme.reduce && !root.fresh; SpringAnimation { spring: 7; damping: 0.55; epsilon: 0.2 } }
        Behavior on width { enabled: !Theme.reduce && !root.fresh; SpringAnimation { spring: 7; damping: 0.55; epsilon: 0.2 } }
        Behavior on height { enabled: !Theme.reduce && !root.fresh; SpringAnimation { spring: 7; damping: 0.55; epsilon: 0.2 } }
        Rectangle { anchors.fill: parent; anchors.margins: -3; radius: parent.radius + 3; color: "transparent"; border.width: 3; border.color: Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, 0.25) }
    }
}
