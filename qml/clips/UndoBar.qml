import QtQuick
import "../components"

// Bottom toast with a real undo: the removal is only carried out when the bar times out.
Item {
    id: bar
    property string message
    property var commit: null
    property var revert: null
    property bool shown: false
    function offer(text, onCommit, onRevert) {
        flush()
        message = text; commit = onCommit; revert = onRevert; shown = true
        timer.restart()
    }
    function flush() { timer.stop(); shown = false; var c = commit; commit = null; revert = null; if (c) c() }
    function undo() { timer.stop(); shown = false; var r = revert; commit = null; revert = null; if (r) r() }
    Component.onDestruction: if (commit) commit()
    Timer { id: timer; interval: 6000; onTriggered: bar.flush() }
    anchors.horizontalCenter: parent ? parent.horizontalCenter : undefined
    width: Math.min(row.implicitWidth + 28, (parent ? parent.width : 400) - 24)
    height: 52
    visible: opacity > 0.01
    opacity: shown ? 1 : 0
    y: (parent ? parent.height : 0) - (shown ? height + 58 : height - 8)   // above the shell toast
    z: 50
    Behavior on opacity { NumberAnimation { duration: 160 } }
    Behavior on y { enabled: !Cfg.ui_reduce_motion; SpringAnimation { spring: 4; damping: 0.4 } }
    Glass { anchors.fill: parent; radius: 26; tintStrength: 0.84; depth: 1 }
    Row {
        id: row
        anchors.centerIn: parent
        spacing: 14
        Text { anchors.verticalCenter: parent.verticalCenter; width: Math.min(implicitWidth, bar.parent.width - 150); elide: Text.ElideMiddle; text: bar.message; color: Theme.ink; font.family: Theme.fontText; font.pixelSize: 14; textFormat: Text.PlainText }
        GlassButton { anchors.verticalCenter: parent.verticalCenter; objectName: "undo_button"; text: "Undo"; onClicked: bar.undo() }
    }
}
