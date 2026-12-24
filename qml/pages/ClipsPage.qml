import QtQuick
import "../components"
import "../clips"
import "../clips/fmt.js" as Fmt

FocusScope {
    id: page
    readonly property bool wide: width >= 900
    readonly property bool inGame: Session.state === "running" || Session.state === "paused"
    property string selected
    property var hidden: ({})
    property int rev: 0
    property bool settled: false      // cards only glide after the first layout
    Timer { running: page.visible; interval: 900; onTriggered: page.settled = true }
    property int shownCount: 0
    property real now: Date.now()
    property string verifyText
    property bool verifying: false
    readonly property var current: { rev; return findPath(selected) }

    onSelectedChanged: verifyText = ""
    Timer { interval: 20000; running: page.visible; repeat: true; onTriggered: page.now = Date.now() }
    function findPath(p) { if (p === "") return null; for (var i = 0; i < rows.count; i++) { var o = rows.objectAt(i); if (o && o.path === p) return o } return null }
    function rebuild() {
        var n = 0, first = ""
        for (var i = 0; i < rows.count; i++) { var o = rows.objectAt(i); if (o && !hidden[o.path]) { n++; if (first === "") first = o.path } }
        shownCount = n; rev++; now = Date.now()
        if (!findPath(selected) || hidden[selected]) selected = first
    }
    Instantiator {
        id: rows
        model: Replay
        delegate: QtObject {
            required property int index
            required property string name
            required property real duration
            required property int keyCount
            required property string path
            onNameChanged: later.restart()
        }
        onObjectAdded: later.restart()
        onObjectRemoved: later.restart()
    }
    Timer { id: later; interval: 0; onTriggered: page.rebuild() }

    function openCurrent() { var c = current; if (!c || Replay.exporting) return; Replay.open(c.index) }
    function toggleRecord() {
        if (Replay.recording) sheet.askName("Name this clip", "Recording continues until you save it.", "Clip " + (shownCount + 1), "Stop and save", (t) => Replay.stopRecording(t))
        else Replay.startRecording()
    }
    function renameCurrent() { var c = current; if (c) sheet.askName("Rename clip", "", c.name, "Rename", (t) => Replay.rename(c.index, t)) }
    function removeCurrent() {
        var c = current; if (!c) return
        var p = c.path, n = c.name
        sheet.ask("Delete “" + n + "”?", "The replay and its camera keys are removed. Exported videos stay where they are.", "Delete", true, () => {
            var h = Object.assign({}, hidden); h[p] = true; hidden = h; rebuild()
            undo.offer("Deleted “" + n + "”", () => { var o = findPath(p); if (o) Replay.remove(o.index); page.unhide(p) }, () => { page.unhide(p); selected = p })
        })
    }
    function unhide(p) { var h = Object.assign({}, hidden); delete h[p]; hidden = h; rebuild() }
    Timer { id: verifyRun; interval: 60; onTriggered: { var c = page.current; if (c) { if (!Replay.active) Replay.open(c.index); page.verifyText = String(Replay.verify() || "") } page.verifying = false } }

    Flickable {
        id: flick
        x: 0; y: 0
        width: page.wide ? page.width - side.width - 20 : page.width
        height: page.height
        contentHeight: lib.height + (page.wide ? 0 : panelHost.height + 28) + 100
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        function ensureVisible(it) { if (moving) return; var y = it.mapToItem(contentItem, 0, 0).y, m = 20; if (y < contentY + m) contentY = Math.max(0, y < 90 ? 0 : y - m); else if (y + it.height > contentY + height - m) contentY = Math.min(Math.max(0, contentHeight - height), y + it.height - height + m) }
        Behavior on contentY { enabled: !flick.moving && !Cfg.ui_reduce_motion; SmoothedAnimation { duration: 180 } }
        Column {
            id: lib
            x: 20; y: 16; width: parent.width - 40; spacing: 14
            Flow {
                width: parent.width; spacing: 8
                GlassButton {
                    objectName: "clips_record"
                    text: Replay.recording ? "Stop  " + Fmt.short(Replay.recordSeconds) : "Record a clip"
                    icon: Replay.recording ? "stop" : "record"; filledIcon: true; kind: Replay.recording ? "danger" : "primary"
                    enabled: page.inGame || Replay.recording
                    onClicked: page.toggleRecord()
                }
                GlassButton { objectName: "clips_open"; text: "Open"; icon: "play"; enabled: !!page.current && !Replay.exporting; onClicked: page.openCurrent() }
                GlassButton { text: "Rename"; icon: "edit"; enabled: !!page.current; onClicked: page.renameCurrent() }
                GlassButton { text: page.verifying ? "Verifying…" : "Verify"; icon: "check"; enabled: !!page.current && !page.verifying && !Replay.exporting && !Replay.recording; onClicked: { page.verifying = true; page.verifyText = ""; verifyRun.start() } }
                GlassButton { text: "Delete"; icon: "trash"; enabled: !!page.current && !Replay.exporting; onClicked: page.removeCurrent() }
            }
            Text {
                width: parent.width; wrapMode: Text.WordWrap; textFormat: Text.PlainText
                text: page.verifying ? "Replaying every input and comparing the result…" : page.verifyText !== "" ? page.verifyText
                    : Replay.recording ? "Recording. You can close the menu and keep playing."
                    : !page.inGame ? "Start a game to record a clip."
                    : page.shownCount > 0 ? "Clips save the starting state and every input, so you can move the camera afterwards." : ""
                visible: text !== ""
                color: page.verifyText !== "" ? Theme.ink : Theme.ink2; font.family: Theme.fontText; font.pixelSize: 13
            }
            Grid {
                id: grid
                width: parent.width
                columns: Math.max(1, Math.floor((width + 14) / ((width > 1300 ? 300 : 230) + 14)))
                readonly property real cell: Math.min(420, (width - (columns - 1) * 14) / columns)
                spacing: 14
                move: Transition { enabled: page.settled; NumberAnimation { properties: "x,y"; duration: Cfg.ui_reduce_motion ? 0 : 220; easing.type: Easing.OutCubic } }
                Repeater {
                    model: Replay
                    MediaCard {
                        id: mc
                        required property int index
                        required property string name
                        required property real duration
                        required property string thumb
                        required property string path
                        required property string gameTitle
                        required property var date
                        required property int keyCount
                        visible: !page.hidden[path]
                        width: grid.cell; height: implicitHeight
                        image: thumb; title: name
                        detail: Fmt.ago(date, page.now) + (gameTitle ? "  ·  " + gameTitle : "")
                        badge: Fmt.clock(duration)
                        placeholderIcon: "clips"
                        selected: page.selected === path
                        onClicked: page.selected = path
                        onActivated: { page.selected = path; page.openCurrent() }
                        onRemoveRequested: { page.selected = path; page.removeCurrent() }
                        onRenameRequested: { page.selected = path; page.renameCurrent() }
                        Rectangle {
                            visible: mc.keyCount > 0
                            anchors { left: parent.left; bottom: parent.bottom }
                            width: kr.implicitWidth + 16; height: 22; radius: 11; color: "#b010131a"
                            Row { id: kr; anchors.centerIn: parent; spacing: 7
                                Rectangle { width: 8; height: 8; radius: 1.5; rotation: 45; antialiasing: true; color: "#ffb020"; anchors.verticalCenter: parent.verticalCenter }
                                Text { text: Fmt.plural(mc.keyCount, "key", "keys"); color: "white"; font.family: Theme.fontText; font.pixelSize: 12; font.weight: Font.Medium } }
                        }
                    }
                }
            }
            Item {
                width: parent.width; height: 260
                visible: page.shownCount === 0
                Column {
                    anchors.centerIn: parent; width: Math.min(380, parent.width); spacing: 8
                    Icon { anchors.horizontalCenter: parent.horizontalCenter; name: "clips"; size: 34; color: Theme.ink3 }
                    Text { width: parent.width; horizontalAlignment: Text.AlignHCenter; text: "No clips yet"; color: Theme.ink; font.family: Theme.fontText; font.pixelSize: 17; font.weight: Font.DemiBold }
                    Text { width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap; text: "A clip stores the starting state and every input instead of a video. Open one later to move the camera, then export it at any size."; color: Theme.ink2; font.family: Theme.fontText; font.pixelSize: 13; lineHeight: 1.15 }
                }
            }
        }
        Item { id: narrowSlot; x: 20; y: lib.y + lib.height + 28; width: parent.width - 40; height: panelHost.height }
    }
    Item { id: side; visible: page.wide; anchors { right: parent.right; rightMargin: 20; top: parent.top; topMargin: 16; bottom: parent.bottom; bottomMargin: 16 }
        width: Math.min(360, Math.max(300, page.width * 0.27))
        Flickable { id: sideFlick; anchors.fill: parent; contentHeight: panelHost.height; clip: true; boundsBehavior: Flickable.StopAtBounds; interactive: contentHeight > height } }
    Item {
        id: panelHost
        parent: page.wide ? sideFlick.contentItem : narrowSlot
        width: parent ? parent.width : 300
        height: pc.height + 36
        Rectangle { anchors.fill: parent; radius: 20; color: Theme.card; border.width: 1; border.color: Theme.line }
        Column {
            id: pc
            x: 18; y: 18; width: parent.width - 36; spacing: 14
            Column { width: parent.width; spacing: 2
                Text { text: "Render video"; color: Theme.ink2; font.family: Theme.fontText; font.pixelSize: 13; font.weight: Font.DemiBold }
                Text { width: parent.width; elide: Text.ElideRight; textFormat: Text.PlainText; text: page.current ? page.current.name : "Record a clip first"; color: Theme.ink; font.family: Theme.fontText; font.pixelSize: 18; font.weight: Font.DemiBold }
                Text { visible: !!page.current; text: page.current ? Fmt.clock(page.current.duration) + "  ·  " + Fmt.plural(page.current.keyCount, "camera key", "camera keys") : ""; color: Theme.ink2; font.family: Theme.fontText; font.pixelSize: 13 }
            }
            ExportPanel { width: parent.width; clipIndex: page.current ? page.current.index : -1; clipName: page.current ? page.current.name : "" }
        }
    }
    Connections { target: Replay; ignoreUnknownSignals: true; function onVerifyFinished(text) { page.verifyText = text } }
    UndoBar { id: undo }
    PromptSheet { id: sheet }
}
