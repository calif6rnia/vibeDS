import QtQuick
import QtQuick.Dialogs
import "../components"
import "../clips"
import "../clips/fmt.js" as Fmt

FocusScope {
    id: page
    readonly property bool wide: width >= 860
    readonly property bool inGame: Session.state === "running" || Session.state === "paused"
    readonly property string needGame: "Start a game to use states"
    property string selected                 // path of the selected named state
    property var hidden: ({})                // paths waiting for the undo timer
    property var bySlot: ({})
    property int namedCount: 0
    property real now: Date.now()
    readonly property var current: { rev; return findPath(selected) }
    property int rev: 0
    readonly property var resumeEntry: States.hasResume === true ? { name: "Resume", time: States.resumeTime, thumb: States.resumeThumb || "", compatible: true } : null
    property bool settled: false      // cards only glide after the first layout
    Timer { running: page.visible; interval: 900; onTriggered: page.settled = true }

    Timer { interval: 20000; running: page.visible; repeat: true; onTriggered: page.now = Date.now() }
    function findPath(p) { if (p === "") return null; for (var i = 0; i < rows.count; i++) { var o = rows.objectAt(i); if (o && o.path === p) return o } return null }
    function rebuild() {
        var m = {}, n = 0
        for (var i = 0; i < rows.count; i++) { var o = rows.objectAt(i); if (!o) continue; if (o.slot >= 1 && o.slot <= 8) m[o.slot] = o; else if (!hidden[o.path]) n++ }
        bySlot = m; namedCount = n; rev++; now = Date.now()
    }
    Instantiator {
        id: rows
        model: States
        delegate: QtObject {
            required property int index
            required property int slot
            required property string name
            required property var time
            required property string thumb
            required property string path
            required property bool compatible
            onTimeChanged: later.restart()
            onThumbChanged: later.restart()
        }
        onObjectAdded: later.restart()
        onObjectRemoved: later.restart()
    }
    Timer { id: later; interval: 0; onTriggered: page.rebuild() }

    function loadCurrent() { var c = current; if (!c || !inGame) return; if (!c.compatible) { App.toast("This state belongs to a different game or version"); return } States.load(c.index) }
    function removeCurrent() {
        var c = current; if (!c) return
        var p = c.path, n = c.name
        sheet.ask("Delete “" + n + "”?", "The state is removed from this device. You can undo for a few seconds.", "Delete", true, () => {
            var h = Object.assign({}, hidden); h[p] = true; hidden = h; selected = ""; rebuild()
            undo.offer("Deleted “" + n + "”", () => { var o = findPath(p); if (o) States.remove(o.index); page.unhide(p) }, () => page.unhide(p))
        })
    }
    function unhide(p) { var h = Object.assign({}, hidden); delete h[p]; hidden = h; rebuild() }
    function saveNew() { sheet.askName("Save new state", "Keeps the exact moment you are in now.", "State " + (namedCount + 1), "Save", (t) => States.save(t)) }
    readonly property bool canRename: typeof States.rename === "function"
    function renameCurrent() { var c = current; if (c && canRename) sheet.askName("Rename state", "", c.name, "Rename", (t) => States.rename(c.index, t)) }

    FileDialog {
        id: importDialog
        title: "Import a melonDS state"
        nameFilters: ["melonDS states (*.ml1 *.ml2 *.ml3 *.ml4 *.ml5 *.ml6 *.ml7 *.ml8 *.ml9 *.mln)", "All files (*)"]
        onAccepted: States.importState(selectedFile)
    }
    FileDialog {
        id: exportDialog
        title: "Export state"
        fileMode: FileDialog.SaveFile
        defaultSuffix: "ml1"
        nameFilters: ["melonDS state (*.ml1 *.ml2 *.ml3 *.ml4 *.ml5 *.ml6 *.ml7 *.ml8 *.ml9)", "All files (*)"]
        onAccepted: { var c = page.current; if (c) States.exportState(c.index, selectedFile) }
    }

    Flickable {
        id: flick
        anchors.fill: parent
        contentHeight: Math.max(slots.y + slots.height, saved.y + saved.height) + 96
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        function ensureVisible(it) { if (moving) return; var y = it.mapToItem(contentItem, 0, 0).y, m = 20; if (y < contentY + m) contentY = Math.max(0, y < 90 ? 0 : y - m); else if (y + it.height > contentY + height - m) contentY = Math.min(Math.max(0, contentHeight - height), y + it.height - height + m) }
        Behavior on contentY { enabled: !flick.moving && !Cfg.ui_reduce_motion; SmoothedAnimation { duration: 180 } }

        Column {
            id: slots
            x: 20; y: 16
            width: page.wide ? Math.min(400, Math.max(330, page.width * 0.3)) : page.width - 40
            spacing: 8
            Text { text: "Quick slots"; color: Theme.ink2; font.family: Theme.fontText; font.pixelSize: 13; font.weight: Font.DemiBold; bottomPadding: 2 }
            Repeater {
                model: 9
                SlotRow {
                    required property int index
                    width: slots.width
                    slot: index
                    entry: index === 0 ? page.resumeEntry : page.bySlot[index] || null
                    now: page.now
                    canSave: page.inGame; canLoad: page.inGame
                    onSaveRequested: States.saveSlot(slot)
                    onLoadRequested: { if (slot === 0 && typeof States.loadResume === "function") States.loadResume(); else States.loadSlot(slot) }
                }
            }
        }
        Column {
            id: saved
            x: page.wide ? slots.x + slots.width + 28 : 20
            y: page.wide ? 16 : slots.y + slots.height + 28
            width: page.width - x - 20
            spacing: 14
            Text { text: "Saved states"; color: Theme.ink2; font.family: Theme.fontText; font.pixelSize: 13; font.weight: Font.DemiBold }
            Flow {
                width: parent.width; spacing: 8
                GlassButton { objectName: "states_save_new"; text: "Save new state"; icon: "plus"; kind: "primary"; enabled: page.inGame; onClicked: page.saveNew() }
                GlassButton { text: "Import"; icon: "import"; enabled: page.inGame; onClicked: importDialog.open() }
                GlassButton { text: "Load"; icon: "play"; enabled: page.inGame && !!page.current && page.current.compatible; onClicked: page.loadCurrent() }
                GlassButton { text: "Rename"; icon: "edit"; visible: page.canRename; enabled: !!page.current; onClicked: page.renameCurrent() }
                GlassButton { text: "Export"; icon: "export"; enabled: !!page.current; onClicked: exportDialog.open() }
                GlassButton { objectName: "states_delete"; text: "Delete"; icon: "trash"; enabled: !!page.current; onClicked: page.removeCurrent() }
            }
            Text {
                width: parent.width; wrapMode: Text.WordWrap
                visible: !page.inGame || page.namedCount > 0
                text: !page.inGame ? page.needGame + "." : page.current ? (page.current.compatible ? "Press Enter to load “" + page.current.name + "”." : "“" + page.current.name + "” was made by a different game or version, so it cannot be loaded here.") : "Select a state to load, export or delete it."
                color: page.current && !page.current.compatible && page.inGame ? Theme.danger : Theme.ink2; font.family: Theme.fontText; font.pixelSize: 13; textFormat: Text.PlainText
            }
            Grid {
                id: grid
                width: parent.width
                columns: Math.max(1, Math.floor((width + 14) / ((width > 1300 ? 300 : 230) + 14)))
                readonly property real cell: Math.min(420, (width - (columns - 1) * 14) / columns)
                spacing: 14
                move: Transition { enabled: page.settled; NumberAnimation { properties: "x,y"; duration: Cfg.ui_reduce_motion ? 0 : 220; easing.type: Easing.OutCubic } }
                Repeater {
                    model: States
                    MediaCard {
                        objectName: "state_card_" + name.replace(/ /g, "_")
                        required property int index
                        required property int slot
                        required property string name
                        required property var time
                        required property string thumb
                        required property string path
                        required property bool compatible
                        visible: (slot < 1 || slot > 8) && !page.hidden[path]
                        width: grid.cell; height: implicitHeight
                        image: thumb; title: name; detail: Fmt.ago(time, page.now)
                        note: compatible ? "" : "Different game or version"
                        dimmed: !compatible
                        selected: page.selected === path
                        onClicked: page.selected = path
                        onActivated: { page.selected = path; page.loadCurrent() }
                        onRemoveRequested: { page.selected = path; page.removeCurrent() }
                        onRenameRequested: { page.selected = path; page.renameCurrent() }
                    }
                }
            }
            Item {
                width: parent.width; height: 210
                visible: page.namedCount === 0
                Column {
                    anchors.centerIn: parent; width: Math.min(360, parent.width); spacing: 8
                    Icon { anchors.horizontalCenter: parent.horizontalCenter; name: "states"; size: 34; color: Theme.ink3 }
                    Text { width: parent.width; horizontalAlignment: Text.AlignHCenter; text: "No saved states yet"; color: Theme.ink; font.family: Theme.fontText; font.pixelSize: 17; font.weight: Font.DemiBold }
                    Text { width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap; text: "Save a named state to come back to this exact moment. States from melonDS can be imported too."; color: Theme.ink2; font.family: Theme.fontText; font.pixelSize: 13; lineHeight: 1.15 }
                }
            }
        }
    }
    UndoBar { id: undo }
    PromptSheet { id: sheet }
}
