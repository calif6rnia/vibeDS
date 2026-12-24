import QtQuick
import "../components"

// Name entry and confirmation on top of the shared Sheet.
Sheet {
    id: sheet
    property bool nameField: false
    property string acceptText: "OK"
    property bool destructive: false
    property var onDone: null
    sheetWidth: 420
    function ask(t, m, ok, danger, cb) { nameField = false; title = t; text = m; acceptText = ok; destructive = danger; onDone = cb; show() }
    function askName(t, m, initial, ok, cb) { nameField = true; destructive = false; title = t; text = m; input.text = initial; acceptText = ok; onDone = cb; show(); Qt.callLater(() => input.selectAll()) }
    function accept() { var t = input.text.trim(); if (nameField && t === "") return; var cb = onDone; closeSheet(); if (cb) cb(t) }
    TextField { id: input; property bool navPreferred: true; visible: sheet.nameField; width: parent.width; height: 42; placeholder: "Name"; onAccepted: sheet.accept(); Accessible.name: "Name" }
    Item { visible: sheet.nameField; width: 1; height: 2 }   // keeps the field border clear of the scroll edge
    actions: [
        GlassButton { text: "Cancel"; onClicked: sheet.closeSheet() },
        GlassButton { objectName: "prompt_accept"; kind: sheet.destructive ? "danger" : "primary"; text: sheet.acceptText; enabled: !sheet.nameField || input.text.trim() !== ""; onClicked: sheet.accept() }
    ]
}
