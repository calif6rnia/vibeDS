import QtQuick
import "../components"

Item {
    id: page
    property int editing: -1
    property string err: ""
    readonly property bool ready: Cheats.available === true
    function edit(i, n, c) { editing = i; nameIn.text = n; codeIn.text = c; err = ""; sheet.show() }
    EmptyState { visible: !page.ready || rep.count === 0; anchors.centerIn: parent; icon: "key"
        title: page.ready ? "No cheats for this game" : "No game running"; text: page.ready ? "Paste an Action Replay code to add one. Codes are kept per game." : "Cheats belong to one game. Start a game to see its codes."
        GlassButton { objectName: "btn_cheat_add_empty"; visible: page.ready; kind: "primary"; icon: "plus"; text: "Add a cheat"; onClicked: page.edit(-1, "", "") } }
    Scroll {
        anchors.fill: parent; visible: page.ready && rep.count > 0; maxContentWidth: 820
        Card {
            title: "Cheats"; subtitle: (Cheats.activeCount || 0) + " active. Save a state first: some codes can break a save."
            headerRight: GlassButton { objectName: "btn_cheat_add"; icon: "plus"; text: "Add"; onClicked: page.edit(-1, "", "") }
            Repeater {
                id: rep; model: Cheats
                SettingRow { id: cr; required property int index; required property var model
                    readonly property int lines: String(model.code || "").trim().split("\n").length
                    title: model.name || "Unnamed"; desc: model.valid === false ? "This code is not valid" : lines + (lines === 1 ? " line" : " lines")
                    Row { spacing: 6
                        IconButton { icon: "edit"; tip: "Edit"; onClicked: page.edit(cr.index, cr.model.name, cr.model.code) }
                        IconButton { icon: "trash"; tip: "Delete"; onClicked: Cheats.remove(cr.index) }
                        GlassSwitch { objectName: "cheat_" + cr.index; anchors.verticalCenter: parent.verticalCenter; enabled: cr.model.valid !== false; checked: cr.model.enabled === true; onToggled: function (v) { Cheats.setEnabled(cr.index, v) } } } }
            }
        }
    }
    Sheet {
        id: sheet; title: page.editing < 0 ? "Add a cheat" : "Edit cheat"; sheetWidth: 480
        TextField { id: nameIn; objectName: "cheat_name"; width: parent.width; placeholder: "Name" }
        Rectangle { width: parent.width; height: 150; radius: Theme.rCtl; color: Theme.dark ? Qt.rgba(0, 0, 0, 0.25) : Qt.rgba(1, 1, 1, 0.7); border.width: codeIn.activeFocus ? 2 : 1; border.color: codeIn.activeFocus ? Theme.accent : Theme.line
            property bool navigable: true
            function navAccept() { codeIn.forceActiveFocus() }
            Flickable { anchors.fill: parent; anchors.margins: 12; contentHeight: codeIn.height; clip: true
                TextEdit { id: codeIn; objectName: "cheat_code"; width: parent.width; height: Math.max(126, implicitHeight); font.family: Theme.fontMono; font.pixelSize: 14; color: Theme.ink; selectByMouse: true; wrapMode: TextEdit.Wrap; selectionColor: Theme.accent
                    Txt { visible: codeIn.text === ""; text: "XXXXXXXX YYYYYYYY"; role: "mono"; font.pixelSize: 14; tone: "3" } } } }
        Txt { visible: page.err !== ""; text: page.err; tone: "danger"; role: "label"; width: parent.width; wrapMode: Text.WordWrap }
        actions: [ GlassButton { text: "Cancel"; onClicked: sheet.closeSheet() },
            GlassButton { objectName: "btn_cheat_save"; kind: "primary"; text: "Save"; onClicked: { page.err = (page.editing < 0 ? Cheats.add(nameIn.text, codeIn.text) : Cheats.edit(page.editing, nameIn.text, codeIn.text)) || ""; if (!page.err) sheet.closeSheet() } } ]
    }
}
