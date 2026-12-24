import QtQuick
import QtQuick.Dialogs

// The card in the GBA slot of one DS game: choice, GBA game file and its save. Used on the System page and in the details of a game.
Column {
    id: root
    property string path: ""                // file of the DS game, "" = none
    readonly property var c: { void GbaSlot.revision; return GbaSlot.card(path) }
    readonly property bool game: c.kind === 1
    property bool asking: false             // "GBA game" was picked, but no file is known yet: the slot is unchanged until one is chosen
    readonly property int shown: asking && !game ? 1 : c.kind
    onPathChanged: asking = false
    onGameChanged: asking = false
    SettingRow {
        title: "Card"; reason: root.path === "" ? "Start a game, or open the details of a game on the Games page" : ""
        desc: ["Nothing is in the slot", "Some DS games unlock extras when a certain GBA game is in the slot", "8 MB of extra memory for the few programs that use it", Cfg.in_rumble ? "Shakes your controller in DS games that support it" : "Rumble is turned off on the Controls page, so nothing shakes"][root.shown]
        want: seg.implicitWidth
        Segmented { id: seg; objectName: "seg_gba"; options: [{ v: 0, t: "Empty" }, { v: 1, t: "GBA game" }, { v: 2, t: "Memory Pak" }, { v: 3, t: "Rumble Pak" }]; value: root.shown
            // With the controller the file window opens from the button below only: it would trap the choice on the way to the other cards
            onPicked: function (v) { if (v === 1 && GbaSlot.games.length === 0) { root.asking = true; if (!Nav.showFocus) gameDialog.open() } else { root.asking = false; GbaSlot.choose(root.path, v) } } }
    }
    SettingRow {
        visible: root.shown === 1; title: root.c.title || "GBA game"; desc: !root.game ? "No file chosen yet, the slot stays as it was" : [root.c.code, root.c.sizeKB >= 1024 ? Math.round(root.c.sizeKB / 1024) + " MB" : root.c.sizeKB ? root.c.sizeKB + " KB" : "", String(root.c.file || "").replace(/([\/\\])/g, "$1\u200b")].filter(function (s) { return s }).join("  \u00b7  ")
        GlassButton { objectName: "btn_gba_file"; icon: "folder"; text: "Choose file"; onClicked: gameDialog.open() }
    }
    Txt { objectName: "gba_warning"; visible: root.game && text !== ""; text: root.c.warning || ""; role: "caption"; tone: root.c.missing ? "danger" : "2"; width: parent.width; wrapMode: Text.WordWrap; lineHeight: 1.1; bottomPadding: 10 }
    Repeater {
        model: root.game ? GbaSlot.games.filter(function (g) { return g.id !== root.c.id }) : []
        SettingRow { id: other; required property var modelData; required property int index; title: modelData.title || modelData.code; desc: modelData.missing ? "File not found" : "Used before  \u00b7  " + String(modelData.file).replace(/^.*[\/\\]/, "")
            GlassButton { objectName: "btn_gba_use_" + other.index; text: "Insert"; enabled: !other.modelData.missing; onClicked: GbaSlot.choose(root.path, 1, other.modelData.id) } }
    }
    SettingRow {
        visible: root.game; title: "Save of the GBA game"
        desc: (root.c.hasSave ? "Kept in Duolume's own folder" : root.c.saveText ? "No save yet" : "This file does not say how it saves. Import a save if you have one.") + (root.c.saveText ? "  \u00b7  " + root.c.saveText : "")
        GlassButton { objectName: "btn_gba_save"; icon: "save"; text: "Import save"; onClicked: saveDialog.open() }
    }
    SettingRow {
        objectName: "row_gba_pending"; visible: root.c.pending === true; title: "In the slot now: " + (root.c.inserted || ""); desc: "The change takes effect the next time the game starts. Save in the game before you restart."
        GlassButton { objectName: "btn_gba_restart"; kind: "primary"; icon: "reset"; text: "Restart now"; onClicked: Ui.shell.launch(root.path) }
    }
    FileDialog { id: gameDialog; title: "Choose a GBA game"; nameFilters: ["GBA games (*.gba *.agb *.zip *.7z)", "All files (*)"]; onAccepted: GbaSlot.addGame(root.path, selectedFile) }
    FileDialog { id: saveDialog; title: "Import a save of the GBA game"; nameFilters: ["Save files (*.sav *.srm *.bin)", "All files (*)"]; onAccepted: GbaSlot.importSave(root.path, selectedFile) }
}
