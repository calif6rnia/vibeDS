import QtQuick

// Host for short messages; place once, call show(text).
Item {
    id: root
    function show(s) { if (!s) return; label.text = s; up = true; timer.restart() }
    property bool up: false
    property real lift: 26                       // distance from the bottom edge
    property real topAt: -1                      // when set: fixed distance from the top instead
    property real room: Theme.winW - 32          // widest message
    anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: topAt >= 0 ? parent.height - topAt - height : lift }
    width: pill.width; height: pill.height; z: 900
    Timer { id: timer; interval: 2800; onTriggered: root.up = false }
    Glass {
        id: pill; visible: opacity > 0.01
        width: Math.min(label.implicitWidth + 44, root.room); height: Math.max(44, label.implicitHeight + 24); radius: 22
        tintStrength: 0.74; depth: 0.9
        opacity: root.up ? 1 : 0
        y: root.up ? 0 : 24
        Behavior on opacity { NumberAnimation { duration: 180 * Theme.motion } }
        Behavior on y { enabled: !Theme.reduce; SpringAnimation { spring: 3.6; damping: 0.34; epsilon: 0.1 } }
        Txt { id: label; anchors.centerIn: parent; width: Math.min(implicitWidth, root.room - 44); role: "label"; wrapMode: Text.Wrap; maximumLineCount: 3 }
    }
}
