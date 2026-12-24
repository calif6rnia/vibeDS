import QtQuick
import QtQuick.Effects
import "../components"
import "fmt.js" as Fmt

Item {
    id: row
    property int slot: 0
    property var entry: null          // {index,name,time,thumb,compatible} or null
    property bool canSave: true
    property bool canLoad: true
    property real now: Date.now()
    readonly property bool filled: entry !== null && entry !== undefined
    readonly property string keyName: slot > 0 ? "F" + (slot + 4) : ""
    signal saveRequested()
    signal loadRequested()
    implicitHeight: 62
    Rectangle { anchors.fill: parent; radius: 16; color: hv.hovered ? Theme.cardHover : Theme.card; border.width: 1; border.color: Theme.line; Behavior on color { ColorAnimation { duration: 140 } } }
    HoverHandler { id: hv }
    Item {
        id: pic
        x: 7; anchors.verticalCenter: parent.verticalCenter; width: 82; height: 48
        Rectangle { anchors.fill: parent; radius: 10; color: Theme.fill }
        Image { id: im; anchors.fill: parent; source: row.filled && row.entry.thumb ? row.entry.thumb : ""; sourceSize.width: 240; fillMode: Image.PreserveAspectCrop; verticalAlignment: implicitHeight > implicitWidth ? (Cfg.disp_main === 1 ? Image.AlignTop : Image.AlignBottom) : Image.AlignVCenter; asynchronous: true; visible: false }
        Rectangle { id: mk; anchors.fill: parent; radius: 10; visible: false; layer.enabled: true }
        MultiEffect { anchors.fill: parent; source: im; visible: im.status === Image.Ready; maskEnabled: true; maskSource: mk; maskThresholdMin: 0.5; maskSpreadAtMin: 1; saturation: row.filled && !row.entry.compatible ? -0.85 : 0 }
        Text { anchors.centerIn: parent; visible: im.status !== Image.Ready; text: row.filled ? (im.status === Image.Loading ? "" : "No picture") : "Empty"; color: Theme.ink2; font.family: Theme.fontText; font.pixelSize: 11 }
    }
    Column {
        anchors { left: pic.right; right: btns.left; leftMargin: 11; rightMargin: 6; verticalCenter: parent.verticalCenter }
        spacing: 1
        Row { spacing: 7
            Text { text: row.slot === 0 ? "Resume" : "Slot " + row.slot; color: Theme.ink; font.family: Theme.fontText; font.pixelSize: 14; font.weight: Font.DemiBold }
            Rectangle { visible: row.keyName !== ""; anchors.verticalCenter: parent.verticalCenter; width: kn.implicitWidth + 12; height: 18; radius: 6; color: Theme.fillHover
                Text { id: kn; anchors.centerIn: parent; text: row.keyName; color: Theme.ink2; font.family: Theme.fontText; font.pixelSize: 11 } }
        }
        Text {
            width: parent.width; elide: Text.ElideRight
            text: row.filled ? (row.entry.compatible ? (Fmt.ago(row.entry.time, row.now) || "Saved on exit") : "Not compatible") : row.slot === 0 ? "Saved on exit" : "Shift+" + row.keyName + " to save"
            color: row.filled && !row.entry.compatible ? Theme.danger : Theme.ink2; font.family: Theme.fontText; font.pixelSize: 12
        }
    }
    Row {
        id: btns
        anchors { right: parent.right; rightMargin: 9; verticalCenter: parent.verticalCenter }
        spacing: 6
        GlassButton { objectName: "slot_load_" + row.slot; visible: row.filled; height: 30; text: "Load"; enabled: row.canLoad && row.filled && row.entry.compatible; Accessible.name: "Load " + (row.slot ? "slot " + row.slot : "resume state"); onClicked: row.loadRequested() }
        GlassButton { visible: row.slot > 0; height: 30; text: "Save"; enabled: row.canSave; Accessible.name: "Save to slot " + row.slot; onClicked: row.saveRequested() }
    }
}
