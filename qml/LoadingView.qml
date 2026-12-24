import QtQuick
import "components"

Rectangle {
    id: root
    property bool shown: false
    property var info: ({})
    color: Theme.dark ? "#0c1110" : "#e9edeb"
    opacity: shown ? 1 : 0; visible: opacity > 0.005; enabled: shown
    Behavior on opacity { NumberAnimation { duration: 260 * Theme.motion; easing.type: Easing.InOutQuad } }
    MouseArea { anchors.fill: parent; hoverEnabled: true }
    Rectangle { anchors.centerIn: col; anchors.verticalCenterOffset: -40; width: 420; height: 420; radius: 210; opacity: 0.5
        gradient: Gradient { GradientStop { position: 0; color: "transparent" } GradientStop { position: 1; color: "transparent" } } }
    Column {
        id: col; anchors.centerIn: parent; spacing: 20; width: Math.min(360, root.width - 48)
        Rectangle { anchors.horizontalCenter: parent.horizontalCenter; width: 104; height: 104; radius: 28; color: Theme.surface; border.width: 1; border.color: Theme.line
            scale: root.shown ? 1 : 0.86
            Behavior on scale { enabled: !Theme.reduce; SpringAnimation { spring: 3; damping: 0.3; epsilon: 0.001 } }
            Image { id: ic; anchors.centerIn: parent; width: 64; height: 64; smooth: false; fillMode: Image.PreserveAspectFit; source: Session.icon || root.info.icon || ""; visible: status === Image.Ready }
            Logo { anchors.centerIn: parent; size: 58; visible: !ic.visible } }
        Txt { width: parent.width; horizontalAlignment: Text.AlignHCenter; role: "title"; text: Session.title || root.info.title || "Loading"; wrapMode: Text.WordWrap }
        ProgressLine { width: parent.width; value: Session.loadProgress || 0 }
        Txt { width: parent.width; horizontalAlignment: Text.AlignHCenter; role: "label"; tone: "2"; text: Session.loadStage || "Preparing" }
    }
}
