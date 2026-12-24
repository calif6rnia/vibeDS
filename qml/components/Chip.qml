import QtQuick
Rectangle {
    property alias text: t.text
    property bool accent: false
    implicitWidth: t.implicitWidth + 16; implicitHeight: 22; radius: 11
    color: accent ? Theme.accentSoft : Theme.fill
    Txt { id: t; anchors.centerIn: parent; role: "caption"; tone: parent.accent ? "accent" : "2"; font.weight: Font.Medium }
}
