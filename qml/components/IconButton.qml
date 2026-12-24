import QtQuick

FocusScope {
    id: root
    property string icon: ""
    property string tip: ""
    property bool checked: false
    property bool filled: false
    property real size: 36
    property color color: checked ? Theme.accent : Theme.ink
    property bool plain: true
    signal clicked()
    property bool navigable: enabled && visible
    property real focusRadius: size / 2
    property bool navLow: false             // reachable sideways, never the first stop
    function navAccept() { root.clicked() }
    implicitWidth: size; implicitHeight: size
    opacity: enabled ? 1 : 0.38
    activeFocusOnTab: true
    scale: area.pressed ? 0.9 : 1
    Behavior on scale { enabled: !Theme.reduce; SpringAnimation { spring: 5; damping: 0.3; epsilon: 0.001 } }
    Rectangle { anchors.fill: parent; radius: height / 2
        color: area.pressed ? Theme.fillPressed : root.checked ? Theme.accentSoft : area.containsMouse ? Theme.fillHover : root.plain ? "transparent" : Theme.fill
        Behavior on color { ColorAnimation { duration: (area.pressed ? 40 : 120) * Theme.motion } } }
    Icon { anchors.centerIn: parent; name: root.icon; size: Math.round(root.size * 0.54); color: root.color; filled: root.filled }
    MouseArea { id: area; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
        onClicked: { Nav.showFocus = false; root.forceActiveFocus(Qt.MouseFocusReason); root.clicked() } }
    Tooltip { text: root.tip; shown: root.tip !== "" && (area.containsMouse || (root.activeFocus && Nav.showFocus)) }
}
