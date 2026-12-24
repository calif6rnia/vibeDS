import QtQuick

FocusScope {
    id: root
    property bool checked: false
    signal toggled(bool v)
    property bool navigable: enabled && visible
    property real focusRadius: 14
    function navAccept() { root.toggled(!root.checked) }
    implicitWidth: 50; implicitHeight: 28
    opacity: enabled ? 1 : 0.4
    activeFocusOnTab: true
    Rectangle {
        anchors.fill: parent; radius: height / 2
        color: root.checked ? Theme.accent : (Theme.dark ? Qt.rgba(1, 1, 1, 0.17) : Qt.rgba(0.05, 0.13, 0.12, 0.17))
        Behavior on color { ColorAnimation { duration: 180 * Theme.motion } }
        Rectangle { anchors.fill: parent; radius: height / 2; color: "transparent"; border.width: 1; border.color: Qt.rgba(0, 0, 0, Theme.dark ? 0.25 : 0.06) }
    }
    Rectangle {
        id: knob
        property real stretch: area.pressed ? 6 : 0
        Behavior on stretch { enabled: !Theme.reduce; SpringAnimation { spring: 4; damping: 0.3 } }
        width: 28 + stretch; height: 22; radius: 11; y: 3
        x: root.checked ? root.width - width - 3 : 3
        Behavior on x { enabled: !Theme.reduce; SpringAnimation { spring: 4.2; damping: 0.34; epsilon: 0.05 } }
        color: "#ffffff"
        gradient: Gradient { GradientStop { position: 0; color: "#ffffff" } GradientStop { position: 1; color: "#eef2f0" } }
        Rectangle { z: -1; anchors.fill: parent; anchors.topMargin: 2; anchors.bottomMargin: -2; radius: 11; color: Qt.rgba(0, 0, 0, 0.14) }
    }
    MouseArea { id: area; anchors.fill: parent; cursorShape: Qt.PointingHandCursor
        onClicked: { Nav.showFocus = false; root.forceActiveFocus(Qt.MouseFocusReason); root.toggled(!root.checked) } }
}
