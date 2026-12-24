import QtQuick
import "components"

Item {
    id: root
    property bool shown: false
    readonly property bool poweredOff: Session.error === "The game switched the console off." // the game ran and ended itself
    property var shell
    visible: shown; enabled: shown
    onShownChanged: if (shown) Qt.callLater(function () { Nav.focusFirst(panel) })
    MouseArea { anchors.fill: parent; hoverEnabled: true }
    Glass {
        id: panel; anchors.centerIn: parent; width: Math.min(480, root.width - 32); height: c.height + 56; tintStrength: 0.82
        Column {
            id: c; x: 28; y: 28; width: parent.width - 56; spacing: 12
            Icon { name: "alert"; size: 32; color: Theme.danger }
            Txt { objectName: "error_title"; text: root.poweredOff ? "The game has ended" : "This game could not start"; role: "title"; width: parent.width; wrapMode: Text.WordWrap }
            Txt { text: Session.error || "The game stopped unexpectedly."; tone: "2"; width: parent.width; wrapMode: Text.WordWrap; lineHeight: 1.15 }
            Txt { text: root.poweredOff ? "This is normal when you turn the console off or quit from inside the game." : "Your save file is untouched. Try again, or go back and choose another copy of the game."; tone: "2"; width: parent.width; wrapMode: Text.WordWrap; lineHeight: 1.15 }
            Flow { spacing: 10; topPadding: 8; width: parent.width
                GlassButton { kind: "primary"; icon: "reset"; text: root.poweredOff ? "Play again" : "Try again"; objectName: "btn_retry"; visible: root.shell.lastPath !== ""; onClicked: root.shell.launch(root.shell.lastPath) }
                GlassButton { text: "Back to games"; objectName: "btn_error_back"; onClicked: { Session.stop(); root.shell.openTab("games") } } }
        }
    }
}
