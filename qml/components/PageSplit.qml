import QtQuick

// Settings page: scrolling column plus a side panel that sits on the right when wide and on top when narrow.
Item {
    id: root
    property Component side: null
    property real sideWidth: Math.min(420, width * 0.36)
    property bool sideInOverlay: false
    readonly property bool wide: width >= 860
    readonly property bool showSide: side !== null && (!Ui.overlay || sideInOverlay)
    default property alias content: col.data
    Scroll {
        id: sc
        anchors { fill: parent; rightMargin: root.wide && root.showSide ? root.sideWidth + 20 : 0 }
        Loader { width: parent.width; visible: active; active: root.showSide && !root.wide; sourceComponent: root.side }
        Column { id: col; width: parent.width; spacing: 14 }
    }
    Loader {
        active: root.showSide && root.wide; sourceComponent: root.side
        anchors { right: parent.right; top: parent.top } width: root.sideWidth
    }
}
