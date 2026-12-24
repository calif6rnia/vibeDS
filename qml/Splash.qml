import QtQuick
import "components"

// Opening moment: the two panes part and the light appears between them.
Rectangle {
    id: root
    color: Theme.bg
    Row { anchors.centerIn: parent; spacing: 18
        Logo { id: logo; size: 76; spread: 0 }
        Txt { id: word; text: "Duolume"; role: "display"; font.pixelSize: 46; font.letterSpacing: -1.2; opacity: 0; anchors.verticalCenter: parent.verticalCenter }
    }
    SequentialAnimation {
        running: root.visible
        ParallelAnimation {
            NumberAnimation { target: logo; property: "spread"; from: 0; to: 1; duration: 520 * Theme.motion; easing.type: Easing.OutBack }
            SequentialAnimation { PauseAnimation { duration: 160 * Theme.motion } NumberAnimation { target: word; property: "opacity"; to: 1; duration: 300 * Theme.motion } }
        }
        PauseAnimation { duration: 420 }
        NumberAnimation { target: root; property: "opacity"; to: 0; duration: 260 * Theme.motion; easing.type: Easing.InQuad }
    }
}
