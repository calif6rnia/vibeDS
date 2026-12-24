import QtQuick
Column {
    id: root
    property string icon: ""
    property string title: ""
    property string text: ""
    default property alias actions: r.data
    width: Math.min(380, parent ? parent.width - 32 : 380)
    spacing: 10
    Icon { name: root.icon; size: 40; stroke: 1.4; color: Theme.ink3; anchors.horizontalCenter: parent.horizontalCenter }
    Txt { text: root.title; role: "heading"; width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap }
    Txt { text: root.text; tone: "2"; visible: text !== ""; width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap; lineHeight: 1.15 }
    Row { id: r; spacing: 10; anchors.horizontalCenter: parent.horizontalCenter; topPadding: 6 }
}
