import QtQuick
import Duolume 1.0

// Miniature of the real window: the live main screen plus the current placement of both screens.
Item {
    id: root
    readonly property real ww: typeof Layout !== "undefined" && Layout && Layout.windowWidth ? Layout.windowWidth : Theme.winW
    readonly property real wh: typeof Layout !== "undefined" && Layout && Layout.windowHeight ? Layout.windowHeight : Theme.winH
    readonly property real k: Math.min(width / Math.max(1, ww), Math.max(120, Math.min(300, Theme.winH * 0.32)) / Math.max(1, wh))
    property bool compare: false
    height: Math.round(wh * k)
    readonly property rect mr: typeof Layout !== "undefined" && Layout && Layout.mainRect ? Layout.mainRect : Qt.rect(0, 0, ww, wh)
    readonly property rect sr: typeof Layout !== "undefined" && Layout && Layout.secondRect ? Layout.secondRect : Qt.rect(0, 0, 0, 0)
    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        width: root.ww * root.k; height: root.wh * root.k; radius: 10; color: Theme.dark ? "#060908" : "#1b2422"; clip: true
        Rectangle { x: root.mr.x * root.k; y: root.mr.y * root.k; width: root.mr.width * root.k; height: root.mr.height * root.k; color: Theme.dark ? "#1d3431" : "#24504b"
            Loader { anchors.fill: parent; active: Ui.inGame && root.visible; sourceComponent: GameView { preview: true; compareStandard: root.compare } }
            Txt { visible: !Ui.inGame; anchors.centerIn: parent; text: "Main screen"; role: "caption"; color: "#dff3ef" } }
        Rectangle { visible: typeof Layout !== "undefined" && Layout && Layout.hasSecond === true
            x: root.sr.x * root.k; y: root.sr.y * root.k; width: root.sr.width * root.k; height: root.sr.height * root.k; radius: 3
            color: Theme.dark ? "#2f5752" : "#3d7a73"; border.width: 1; border.color: Qt.rgba(1, 1, 1, 0.4)
            Txt { anchors.centerIn: parent; visible: parent.width > 54; text: "Second"; role: "caption"; font.pixelSize: 10; color: "#dff3ef" } }
    }
}
