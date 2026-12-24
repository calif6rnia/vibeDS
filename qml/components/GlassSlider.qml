import QtQuick

FocusScope {
    id: root
    property real from: 0
    property real to: 1
    property real step: 0.01
    property real value: 0
    property int decimals: 2
    property string suffix: ""
    property bool showValue: true
    property var format: null               // optional function(v) -> string
    signal moved(real v)
    signal released()
    property bool navigable: enabled && visible
    property real focusRadius: 12
    property alias pressed: area.pressed
    function set(v) { v = Math.round((v - from) / step) * step + from; v = Math.max(from, Math.min(to, v)); if (Math.abs(v - value) > step * 0.01) root.moved(Number(v.toFixed(5))) }
    function navAdjust(dir) { if (dir === "left") { set(value - step); return true } if (dir === "right") { set(value + step); return true } return false }
    signal accepted()
    function navAccept() { accepted() }
    implicitWidth: 250; implicitHeight: 28
    opacity: enabled ? 1 : 0.4
    activeFocusOnTab: true
    readonly property real frac: to > from ? Math.max(0, Math.min(1, (value - from) / (to - from))) : 0
    Item {
        id: track
        anchors.left: parent.left; anchors.right: val.visible ? val.left : parent.right; anchors.rightMargin: val.visible ? 12 : 0
        height: parent.height
        readonly property real run: width - 26
        Rectangle { anchors.verticalCenter: parent.verticalCenter; x: 0; width: parent.width; height: 6; radius: 3; color: Theme.dark ? Qt.rgba(1, 1, 1, 0.15) : Qt.rgba(0.05, 0.13, 0.12, 0.13) }
        Rectangle { anchors.verticalCenter: parent.verticalCenter; width: knob.x + knob.width / 2; height: 6; radius: 3; color: Theme.accent }
        Rectangle {
            id: knob
            property real sq: area.pressed ? 1 : 0
            Behavior on sq { enabled: !Theme.reduce; SpringAnimation { spring: 4; damping: 0.25 } }
            width: 26 + 6 * sq; height: 20 - 2 * sq; radius: height / 2
            anchors.verticalCenter: parent.verticalCenter
            x: root.frac * track.run - 3 * sq
            Behavior on x { enabled: !Theme.reduce && !area.drag; SpringAnimation { spring: 5; damping: 0.36; epsilon: 0.1 } }
            gradient: Gradient { GradientStop { position: 0; color: "#ffffff" } GradientStop { position: 1; color: "#eef2f0" } }
            border.width: 1; border.color: Qt.rgba(0, 0, 0, 0.07)
            Rectangle { z: -1; anchors.fill: parent; anchors.topMargin: 2; anchors.bottomMargin: -2; radius: height / 2; color: Qt.rgba(0, 0, 0, 0.16) }
        }
        MouseArea {
            id: area; anchors.fill: parent; preventStealing: true; cursorShape: Qt.PointingHandCursor
            property real ox: 0; property real ov: 0; property bool drag: false
            function at(m) {
                if (m.modifiers & Qt.ShiftModifier) root.set(ov + (m.x - ox) / track.run * (root.to - root.from) * 0.15)
                else { root.set(root.from + (m.x - 13) / track.run * (root.to - root.from)); ox = m.x; ov = root.value }
            }
            onPressed: function (m) { drag = false; Nav.showFocus = false; root.forceActiveFocus(Qt.MouseFocusReason); ox = m.x; ov = root.value; at(m) }
            onPositionChanged: function (m) { if (pressed) { drag = true; at(m) } }
            onReleased: { drag = false; root.released() }
        }
    }
    Txt {
        id: val; visible: root.showValue; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter
        width: 52; horizontalAlignment: Text.AlignRight; role: "label"; tone: "2"
        text: (root.format ? root.format(root.value) : Number(root.value).toFixed(root.decimals)) + root.suffix
        font.features: ({ "tnum": 1 })
    }
}
