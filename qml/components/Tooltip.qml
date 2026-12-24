import QtQuick

Item {
    id: root
    property string text: ""
    property bool shown: false
    property bool ready: false
    z: 1000
    parent: root.parent
    onShownChanged: { if (shown) delay.restart(); else { delay.stop(); ready = false } }
    Timer { id: delay; interval: 450; onTriggered: { place(); root.ready = true } }
    function place() {
        if (!parent || !Nav.root) return
        var p = parent.mapToItem(Nav.root, 0, 0), below = p.y + parent.height + 8
        bubble.x = Math.round(Math.max(8, Math.min(Nav.root.width - bubble.width - 8, p.x + (parent.width - bubble.width) / 2)))
        bubble.y = Math.round(below + bubble.height > Nav.root.height - 8 ? p.y - bubble.height - 8 : below)
    }
    Rectangle {
        id: bubble
        parent: Nav.root ? Nav.root : root      // above every panel
        z: 950
        visible: opacity > 0; opacity: root.ready && root.visible ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: 120 * Theme.motion } }
        width: t.implicitWidth + 20; height: 28; radius: 9
        color: Theme.dark ? "#e8eeec" : "#17211f"
        Txt { id: t; anchors.centerIn: parent; text: root.text; role: "caption"; color: Theme.dark ? "#17211f" : "#f3f7f5" }
    }
}
