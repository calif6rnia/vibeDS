import QtQuick

FocusScope {
    id: root
    property string text: ""
    property string icon: ""
    property string kind: "normal"          // primary | normal | quiet | danger
    property bool busy: false
    property bool filledIcon: icon === "play" || icon === "stop"
    property string tip: ""
    signal clicked()
    readonly property alias held: area.pressed
    property bool navigable: enabled && visible
    property real focusRadius: height / 2
    property bool navPreferred: false
    function navAccept() { bump.restart(); root.clicked() }
    implicitHeight: 36
    implicitWidth: Math.max(36, row.implicitWidth + (text ? 32 : 16))
    opacity: enabled ? 1 : 0.7
    activeFocusOnTab: true
    readonly property color fg: !enabled ? Theme.ink2 : kind === "primary" ? Theme.accentInk : kind === "danger" ? Theme.danger : Theme.ink
    scale: area.pressed ? 0.965 : 1
    Behavior on scale { enabled: !Theme.reduce; SpringAnimation { spring: 5; damping: 0.32; epsilon: 0.001 } }
    SequentialAnimation { id: bump; PropertyAction { target: root; property: "scale"; value: Theme.reduce ? 1 : 0.95 } PauseAnimation { duration: 60 } PropertyAction { target: root; property: "scale"; value: 1 } }
    Rectangle {
        anchors.fill: parent; radius: height / 2
        color: !root.enabled ? (root.kind === "quiet" ? "transparent" : Theme.fill) : root.kind === "primary" ? (area.pressed ? Theme.accentPressed : area.containsMouse ? Theme.accentHover : Theme.accent)
             : area.pressed ? Theme.fillPressed
             : root.kind === "quiet" ? (area.containsMouse ? Theme.fillHover : "transparent")
             : (area.containsMouse ? Theme.fillHover : Theme.fill)
        Behavior on color { ColorAnimation { duration: (area.pressed ? 40 : 120) * Theme.motion } }
        Rectangle {                       // light catching the top edge
            anchors.fill: parent; anchors.margins: 0.5; radius: height / 2; color: "transparent"
            visible: root.kind !== "quiet"
            border.width: 1; border.color: root.kind === "primary" ? Qt.rgba(1, 1, 1, 0.22) : Theme.line
        }
    }
    Row {
        id: row; anchors.centerIn: parent; spacing: 7
        Icon { visible: root.icon !== ""; name: root.icon; size: 17; color: root.fg; filled: root.filledIcon; anchors.verticalCenter: parent.verticalCenter
            RotationAnimation on rotation { running: root.busy && !Theme.reduce; loops: Animation.Infinite; from: 0; to: 360; duration: 1000 } }
        Txt { visible: root.text !== ""; text: root.text; role: "label"; color: root.fg; font.weight: Font.DemiBold; anchors.verticalCenter: parent.verticalCenter }
    }
    MouseArea { id: area; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
        onClicked: { Nav.showFocus = false; root.forceActiveFocus(Qt.MouseFocusReason); root.clicked() } }
    Tooltip { text: root.tip; shown: area.containsMouse && root.tip !== "" }
}
