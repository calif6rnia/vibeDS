import QtQuick

Rectangle {
    id: root
    property string title: ""
    property string subtitle: ""
    property real pad: 18
    property real gap: 0
    default property alias content: col.data
    property alias headerRight: hr.data
    width: parent ? parent.width : 400
    implicitHeight: outer.implicitHeight + pad * 2 - (title ? 2 : 0)
    height: implicitHeight
    radius: Theme.rCard
    color: Theme.card
    border.width: 1; border.color: Theme.dark ? Qt.rgba(1, 1, 1, 0.06) : Qt.rgba(1, 1, 1, 0.65)
    Column {
        id: outer; x: root.pad; y: root.pad; width: root.width - root.pad * 2; spacing: 8
        Item {
            width: parent.width; visible: root.title !== ""; height: visible ? Math.max(tc.implicitHeight, hr.height) + 2 : 0
            Column { id: tc; width: parent.width - hr.width - 12; anchors.verticalCenter: parent.verticalCenter
                Txt { text: root.title; role: "heading"; width: parent.width }
                Txt { text: root.subtitle; role: "caption"; tone: "2"; visible: text !== ""; width: parent.width; wrapMode: Text.WordWrap; topPadding: 2 }
            }
            Row { id: hr; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; spacing: 8 }
        }
        Column { id: col; width: parent.width; spacing: root.gap }
    }
}
