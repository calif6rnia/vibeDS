import QtQuick

FocusScope {
    id: root
    property var options: []                 // [{v,t}]
    property var value
    signal picked(var v)
    property bool navigable: enabled && visible
    property real focusRadius: height / 2
    property bool stretch: false             // fill the given width with equal cells
    readonly property int index: { for (var i = 0; i < options.length; ++i) if (options[i].v === value) return i; return -1 }
    function navAdjust(dir) {
        var i = index + (dir === "right" ? 1 : dir === "left" ? -1 : 0)
        if (dir !== "left" && dir !== "right") return false
        if (i < 0 || i >= options.length) return dir === "right"
        root.picked(options[i].v); return true
    }
    function navAccept() { if (options.length) root.picked(options[(index + 1) % options.length].v) }
    implicitHeight: 34
    implicitWidth: row.implicitWidth + 6
    opacity: enabled ? 1 : 0.75
    activeFocusOnTab: true
    Rectangle { anchors.fill: parent; radius: height / 2; color: Theme.dark ? Qt.rgba(0, 0, 0, 0.28) : Qt.rgba(0.05, 0.13, 0.12, 0.07); border.width: 1; border.color: Theme.dark ? Qt.rgba(1, 1, 1, 0.06) : Qt.rgba(0, 0, 0, 0.03) }
    Rectangle {
        id: blob
        readonly property Item target: root.index >= 0 && rep.count > root.index ? rep.itemAt(root.index) : null
        visible: target !== null
        property real tx: target ? target.x + 3 : 3
        property real tw: target ? target.width : 0
        property real l: tx; property real r: tx + tw
        // leading and trailing edge follow with different stiffness: the blob stretches while it travels
        Behavior on l { enabled: !Theme.reduce && root.visible; SpringAnimation { spring: 4.2; damping: 0.33; epsilon: 0.1 } }
        Behavior on r { enabled: !Theme.reduce && root.visible; SpringAnimation { spring: 5.4; damping: 0.39; epsilon: 0.1 } }
        readonly property real a: Math.max(1.5, Math.min(root.width - 19.5, l)); readonly property real b: Math.min(root.width - 1.5, r)   // squeezed at the ends, never outside
        x: a; width: Math.max(18, b - a); y: 3; height: root.height - 6; radius: height / 2
        color: root.enabled ? Theme.accent : Theme.dark ? Qt.rgba(1, 1, 1, 0.16) : Qt.rgba(0.05, 0.13, 0.12, 0.14)
        Rectangle { anchors.fill: parent; radius: height / 2; color: "transparent"; border.width: 1; border.color: Qt.rgba(1, 1, 1, 0.22) }
    }
    Row {
        id: row; x: 3; y: 3; height: root.height - 6
        Repeater {
            id: rep; model: root.options
            Item {
                id: cell
                objectName: root.objectName + "_" + modelData.v
                required property var modelData
                required property int index
                width: root.stretch ? (root.width - 6) / Math.max(1, root.options.length) : t.implicitWidth + 26
                height: row.height
                Txt { id: t; anchors.centerIn: parent; width: Math.min(implicitWidth, cell.width - 6); text: cell.modelData.t; role: "label"
                    color: root.index === cell.index ? (root.enabled ? Theme.accentInk : Theme.ink) : ma.containsMouse ? Theme.ink : Theme.ink2
                    Behavior on color { ColorAnimation { duration: 140 * Theme.motion } } }
                MouseArea { id: ma; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                    onClicked: { Nav.showFocus = false; root.forceActiveFocus(Qt.MouseFocusReason); root.picked(cell.modelData.v) } }
            }
        }
    }
}
