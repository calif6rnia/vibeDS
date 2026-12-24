import QtQuick

// Floating capsule of tabs. Labels collapse to icons when the row is narrow.
FocusScope {
    id: root
    property var tabs: []                    // [{id,t,icon}]
    property int index: 0
    property real maxWidth: 1200
    signal picked(int i)
    property bool navigable: visible
    property real focusRadius: height / 2
    function navAdjust(dir) { if (dir === "left") { step(-1); return true } if (dir === "right") { step(1); return true } return false }
    function navAccept() {}
    function step(d) { var n = (index + d + tabs.length) % tabs.length; root.picked(n) }
    activeFocusOnTab: true
    readonly property bool full: maxWidth >= tabs.length * 104 + 10
    readonly property real iconCell: Math.min(48, (maxWidth - 10 - 92) / Math.max(1, tabs.length - 1))
    implicitHeight: 48
    implicitWidth: row.implicitWidth + 10
    Glass { anchors.fill: parent; clear: true; radius: height / 2; depth: 0.55; tintStrength: Ui.inGame ? 0.62 : 0.46 }
    Item {
        id: blob
        readonly property Item target: rep.count > root.index && root.index >= 0 ? rep.itemAt(root.index) : null
        property real l: target ? target.x + 5 : 5
        property real r: target ? target.x + target.width + 5 : 5
        Behavior on l { enabled: !Theme.reduce; SpringAnimation { spring: 3.6; damping: 0.36; epsilon: 0.1 } }
        Behavior on r { enabled: !Theme.reduce; SpringAnimation { spring: 4.8; damping: 0.38; epsilon: 0.1 } }
        // at the ends the marker is squeezed against the rim, it never leaves the strip
        readonly property real a: Math.max(3, Math.min(root.width - 27, l)); readonly property real b: Math.min(root.width - 3, r)
        x: a; width: Math.max(24, b - a); y: 5; height: root.height - 10
        Rectangle { anchors.fill: parent; radius: height / 2; color: Theme.accent
            Rectangle { anchors.fill: parent; radius: height / 2; color: "transparent"; border.width: 1; border.color: Qt.rgba(1, 1, 1, 0.24) } }
    }
    Row {
        id: row; x: 5; y: 5; height: root.height - 10
        Repeater {
            id: rep; model: root.tabs
            Item {
                id: cell
                required property var modelData
                required property int index
                readonly property bool sel: root.index === index
                objectName: "tab_" + modelData.id
                readonly property bool labelled: root.full || sel
                width: root.full ? Math.max(84, c.implicitWidth + 24) : (sel ? 92 : root.iconCell)
                height: row.height
                Row {
                    id: c; anchors.centerIn: parent; spacing: 7
                    Icon { name: cell.modelData.icon; size: root.full ? 17 : 19; color: t.color; anchors.verticalCenter: parent.verticalCenter }
                    Txt { id: t; visible: cell.labelled; text: cell.modelData.t; role: "label"; anchors.verticalCenter: parent.verticalCenter
                        color: cell.sel ? Theme.accentInk : ma.containsMouse ? Theme.ink : Theme.ink2
                        Behavior on color { ColorAnimation { duration: 140 * Theme.motion } } }
                }
                MouseArea { id: ma; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                    onClicked: { Nav.showFocus = false; root.picked(cell.index) } }
                Tooltip { text: cell.modelData.t; shown: ma.containsMouse && !cell.labelled }
            }
        }
    }
}
