import QtQuick

Item {
    id: root
    default property alias content: col.data
    property real pad: 0
    property real gap: 14
    property alias contentY: fl.contentY
    property real maxContentWidth: 100000
    clip: true
    function ensureVisible(item) {
        var p = item.mapToItem(col, 0, 0), m = 28
        var top = p.y + root.pad - m, bot = p.y + root.pad + item.height + m, max = Math.max(0, fl.contentHeight - fl.height)
        var y = fl.contentY
        if (top < y) y = top; else if (bot > y + fl.height) y = bot - fl.height
        y = Math.max(0, Math.min(max, y))
        if (p.y < 90) y = 0
        if (y !== fl.contentY) { to.stop(); to.to = y; to.duration = 220 * Theme.motion; to.start() }
    }
    Flickable {
        id: fl; anchors.fill: parent; contentWidth: width; contentHeight: col.height + root.pad * 2
        boundsBehavior: Flickable.DragAndOvershootBounds; flickDeceleration: 4000; acceptedButtons: Qt.NoButton
        NumberAnimation { id: to; target: fl; property: "contentY"; easing.type: Easing.OutCubic }
        Column { id: col; y: root.pad; width: Math.min(root.maxContentWidth, root.width - root.pad * 2 - (bar.visible ? 12 : 0)); x: root.pad + Math.max(0, (root.width - root.pad * 2 - (bar.visible ? 12 : 0) - width) / 2); spacing: root.gap }
    }
    Item {
        id: bar
        visible: fl.contentHeight > fl.height + 2
        width: 12; anchors { right: parent.right; top: parent.top; bottom: parent.bottom }
        Rectangle {
            id: th
            readonly property real avail: bar.height - 8
            readonly property real f: Math.min(1, fl.height / Math.max(1, fl.contentHeight))
            width: bm.containsMouse || bm.pressed ? 7 : 4; radius: width / 2
            Behavior on width { NumberAnimation { duration: 120 * Theme.motion } }
            x: 12 - width - 2
            height: Math.max(36, avail * f)
            y: 4 + (avail - height) * Math.max(0, Math.min(1, fl.contentY / Math.max(1, fl.contentHeight - fl.height)))
            color: Theme.ink; opacity: bm.pressed ? 0.5 : bm.containsMouse ? 0.38 : fl.moving ? 0.32 : 0.2
        }
        MouseArea { id: bm; anchors.fill: parent; hoverEnabled: true; preventStealing: true; property real off: 0
            function go(y) { fl.contentY = Math.max(0, Math.min(1, (y - 4 - off) / Math.max(1, th.avail - th.height))) * (fl.contentHeight - fl.height) }
            onPressed: function (m) { off = m.y >= th.y && m.y <= th.y + th.height ? m.y - th.y : th.height / 2; go(m.y) }
            onPositionChanged: function (m) { if (pressed) go(m.y) } }
    }
}
