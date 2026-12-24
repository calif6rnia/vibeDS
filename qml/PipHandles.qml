import QtQuick
import "components"

// Move and resize the picture-in-picture screen directly on the game.
Item {
    id: root
    readonly property rect r: Layout && Layout.secondRect ? Layout.secondRect : Qt.rect(0, 0, 0, 0)
    readonly property bool usable: Cfg.disp_layout === 0 && Cfg.disp_pip === true && Layout.hasSecond === true && Layout.secondExpanded !== true && r.width > 8
    property point pointer: Qt.point(-1, -1) // fed by the stage: items above this one can keep hover events to themselves
    property bool pointerIn: false
    Item {
        id: box; objectName: "pip_box"
        visible: root.usable
        x: root.r.x; y: root.r.y; width: root.r.width; height: root.r.height
        readonly property bool hot: (root.pointerIn && root.pointer.x >= x && root.pointer.x <= x + width && root.pointer.y >= y && root.pointer.y <= y + height) || mv.pressed || rz.pressed
        Rectangle { anchors.fill: parent; anchors.margins: -2; radius: 6; color: "transparent"; border.width: 2; border.color: "#ffffff"; opacity: box.hot ? 0.9 : 0
            Behavior on opacity { NumberAnimation { duration: 140 * Theme.motion } } }
        Rectangle {
            id: grip
            width: 74; height: 28; radius: 14; color: Qt.rgba(0.04, 0.08, 0.075, 0.78); anchors.horizontalCenter: parent.horizontalCenter; y: 8
            opacity: box.hot ? 1 : 0; visible: opacity > 0.01
            Behavior on opacity { NumberAnimation { duration: 140 * Theme.motion } }
            Column { anchors.centerIn: parent; spacing: 4; Repeater { model: 2; Rectangle { width: 26; height: 2; radius: 1; color: "#ffffff" } } }
            MouseArea { id: mv; objectName: "pip_move"; anchors.fill: parent; cursorShape: Qt.SizeAllCursor; preventStealing: true
                property point o; property point s
                onPressed: function (m) { var p = mapToItem(root, m.x, m.y); o = Qt.point(p.x - root.r.x, p.y - root.r.y) }
                onPositionChanged: function (m) { if (!pressed) return; var p = mapToItem(root, m.x, m.y)
                    Cfg.disp_pip_x = Math.max(0, Math.min(1, (p.x - o.x) / Math.max(1, root.width - root.r.width)))
                    Cfg.disp_pip_y = Math.max(0, Math.min(1, (p.y - o.y) / Math.max(1, root.height - root.r.height))) } }
        }
        Rectangle {
            width: 26; height: 26; radius: 13; color: Qt.rgba(0.04, 0.08, 0.075, 0.78)
            anchors { left: parent.left; bottom: parent.bottom; margins: 6 } opacity: grip.opacity; visible: opacity > 0.01
            Icon { anchors.centerIn: parent; name: "expand"; size: 14; color: "#ffffff" }
            MouseArea { id: rz; objectName: "pip_resize"; anchors.fill: parent; cursorShape: Qt.SizeBDiagCursor; preventStealing: true
                property real sx; property real s0; property real w0: 1
                onPressed: function (m) { sx = mapToItem(root, m.x, m.y).x; s0 = Cfg.disp_pip_size; w0 = Math.max(1, root.r.width) }
                onPositionChanged: function (m) { if (pressed) Cfg.disp_pip_size = Math.max(0.1, Math.min(0.6, s0 * Math.max(0.2, 1 + (sx - mapToItem(root, m.x, m.y).x) / w0))) } }
        }
    }
}
