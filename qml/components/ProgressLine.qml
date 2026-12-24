import QtQuick
Item {
    id: root
    property real value: 0
    property bool indeterminate: false
    implicitWidth: 240; implicitHeight: 6
    Rectangle { anchors.fill: parent; radius: height / 2; color: Theme.dark ? Qt.rgba(1, 1, 1, 0.15) : Qt.rgba(0.05, 0.13, 0.12, 0.13) }
    Rectangle {
        height: parent.height; radius: height / 2; color: Theme.accent
        width: root.indeterminate ? parent.width * 0.3 : Math.max(height, parent.width * Math.max(0, Math.min(1, root.value || 0)))
        Behavior on width { enabled: !root.indeterminate && !Theme.reduce; NumberAnimation { duration: 110; easing.type: Easing.OutCubic } }
        SequentialAnimation on x { running: root.indeterminate && root.visible; loops: Animation.Infinite; alwaysRunToEnd: false
            NumberAnimation { from: 0; to: root.width * 0.7; duration: 900; easing.type: Easing.InOutSine }
            NumberAnimation { from: root.width * 0.7; to: 0; duration: 900; easing.type: Easing.InOutSine } }
    }
}
