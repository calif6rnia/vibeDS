import QtQuick

FocusScope {
    id: root
    property alias text: input.text
    property string placeholder: ""
    property string icon: ""
    property bool clearable: false
    signal accepted(string text)
    property bool navigable: enabled && visible
    property real focusRadius: Theme.rCtl
    readonly property bool typing: input.activeFocus
    function navAccept() { input.forceActiveFocus(); input.selectAll() }
    function selectAll() { input.forceActiveFocus(); input.selectAll() }
    implicitWidth: 260; implicitHeight: 38
    Rectangle { anchors.fill: parent; radius: Theme.rCtl; color: Theme.dark ? Qt.rgba(0, 0, 0, 0.25) : Qt.rgba(1, 1, 1, 0.7); border.width: input.activeFocus ? 2 : 1; border.color: input.activeFocus ? Theme.accent : Theme.line }
    Icon { id: ic; visible: root.icon !== ""; name: root.icon; size: 17; color: Theme.ink3; x: 12; anchors.verticalCenter: parent.verticalCenter }
    TextInput {
        id: input
        focus: true
        anchors { left: parent.left; right: parent.right; leftMargin: ic.visible ? 36 : 13; rightMargin: 34; verticalCenter: parent.verticalCenter }
        font.family: Theme.fontText; font.pixelSize: 14; color: Theme.ink; selectByMouse: true; clip: true
        selectionColor: Theme.accent; selectedTextColor: Theme.accentInk
        activeFocusOnTab: true
        onAccepted: root.accepted(text)
        Keys.onDownPressed: Nav.move("down")
        Txt { visible: input.text === "" ; text: root.placeholder; tone: "3"; anchors.verticalCenter: parent.verticalCenter; width: parent.width }
    }
    IconButton { visible: root.clearable && input.text !== ""; size: 26; icon: "close"; anchors { right: parent.right; rightMargin: 6; verticalCenter: parent.verticalCenter } onClicked: input.text = "" }
}
