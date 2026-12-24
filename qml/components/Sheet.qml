import QtQuick

// Modal sheet: scrim + glass panel, traps focus while open. Reparented to the window content.
Item {
    id: root
    property string title: ""
    property string text: ""
    property bool open: false
    property real sheetWidth: 460
    property alias actions: act.data
    property bool closable: true
    default property alias content: col.data
    signal closed()
    property Item returnFocus: null
    function show() { open = true }
    function closeSheet() { open = false }
    function navBack() { if (closable) closeSheet() }
    parent: Nav.root ? Nav.root : root.parent
    anchors.fill: parent
    z: 500
    visible: open || shade.opacity > 0.01
    enabled: open
    onOpenChanged: {
        if (open) { returnFocus = Nav.current(); Nav.push(panel); Qt.callLater(function () { Nav.focusFirst(panel) }) }
        else { Nav.pop(panel); if (returnFocus && returnFocus.visible) returnFocus.forceActiveFocus(); root.closed() }
    }
    Component.onDestruction: Nav.pop(panel)
    Rectangle { id: shade; anchors.fill: parent; color: Theme.scrim; opacity: root.open ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: 180 * Theme.motion } }
        MouseArea { anchors.fill: parent; hoverEnabled: true; acceptedButtons: Qt.AllButtons; onClicked: root.navBack(); onWheel: function (w) { w.accepted = true } } }
    Glass {
        id: panel
        function navBack() { root.navBack() }
        width: Math.min(root.sheetWidth, root.width - 32)
        height: Math.min(root.height - 32, head.height + body.contentHeight + (act.children.length ? 68 : 22) + 32)
        anchors.centerIn: parent
        opacity: root.open ? 1 : 0
        scale: root.open ? 1 : 0.94
        Behavior on opacity { NumberAnimation { duration: 160 * Theme.motion } }
        Behavior on scale { enabled: !Theme.reduce; SpringAnimation { spring: 3.6; damping: 0.28; epsilon: 0.0005 } }
        tintStrength: 0.86; depth: 1
        MouseArea { anchors.fill: parent; hoverEnabled: true }
        Item { id: head; x: 24; y: 20; width: panel.width - 48; height: Math.max(32, ht.implicitHeight)
            Txt { id: ht; text: root.title; role: "title"; width: parent.width - 44; wrapMode: Text.WordWrap; anchors.verticalCenter: parent.verticalCenter }
            IconButton { navLow: true; visible: root.closable; icon: "close"; size: 32; anchors.right: parent.right; tip: "Close"; onClicked: root.closeSheet() } }
        Flickable { id: body; x: 24; y: head.y + head.height + 10; width: panel.width - 48; clip: true
            height: panel.height - y - (act.children.length ? 68 : 22); contentHeight: col.height
            function ensureVisible(item) { var p = item.mapToItem(col, 0, 0); if (p.y < contentY) contentY = p.y; else if (p.y + item.height > contentY + height) contentY = p.y + item.height - height }
            Column { id: col; width: parent.width; spacing: 12
                Txt { visible: root.text !== ""; text: root.text; tone: "2"; width: parent.width; wrapMode: Text.WordWrap; lineHeight: 1.15 } } }
        Row { id: act; spacing: 10; anchors { right: parent.right; bottom: parent.bottom; rightMargin: 22; bottomMargin: 20 } }
    }
}
