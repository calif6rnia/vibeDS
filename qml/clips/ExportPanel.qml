import QtQuick
import QtQuick.Dialogs
import "../components"
import "fmt.js" as Fmt

// Render settings and live export progress. Works on the open replay, or opens `clipIndex` first.
Column {
    id: panel; objectName: "ex_panel"
    property int clipIndex: -1
    property string clipName
    property real clipSeconds: 0
    property url output
    property int heightPx: 1080
    property int fps: 60
    property bool remastered: true
    property bool gameUi: true
    readonly property bool ready: clipIndex >= 0 || Replay.active
    readonly property bool failed: Replay.exportOk !== undefined ? !Replay.exportOk : /fail|error|cancel/i.test(Replay.exportResult || "")
    readonly property bool cancelled: failed && /^Export cancelled/.test(Replay.exportResult || "")
    readonly property string savedUrl: Replay.exportPath ? "file:///" + String(Replay.exportPath).replace(/\\/g, "/") : String(output)
    spacing: 14

    function start() {
        if (!Replay.active && clipIndex >= 0) Replay.open(clipIndex)
        Replay.exportVideo(output, { width: Math.round(heightPx * 16 / 9), height: heightPx, fps: fps, ui: gameUi, picture: remastered ? "remastered" : "standard" })
    }
    onClipNameChanged: output = ""

    component Caption: Text { color: Theme.ink2; font.family: Theme.fontText; font.pixelSize: 12; font.weight: Font.Medium }

    FileDialog {
        id: picker
        property bool thenStart: false
        title: "Save video as"
        fileMode: FileDialog.SaveFile
        defaultSuffix: "mp4"
        nameFilters: ["MP4 video (*.mp4)"]
        onAccepted: { panel.output = selectedFile; if (thenStart) { thenStart = false; panel.start() } }
        onRejected: thenStart = false
    }

    Column {
        width: parent.width; spacing: 14
        visible: !Replay.exporting
        enabled: panel.ready
        opacity: enabled ? 1 : 0.5
        Column { width: parent.width; spacing: 6
            Caption { text: "Picture" }
            Segmented { objectName: "ex_picture"; width: parent.width; stretch: true; options: [{ v: true, t: "Remastered" }, { v: false, t: "Standard" }]; value: panel.remastered; onPicked: (v) => panel.remastered = v }
            Text { width: parent.width; wrapMode: Text.WordWrap; color: Theme.ink2; font.family: Theme.fontText; font.pixelSize: 12; text: panel.remastered ? "Uses your current Graphics settings." : "The original DS picture, scaled up." }
        }
        Column { width: parent.width; spacing: 6
            Caption { text: "Size" }
            Segmented { objectName: "ex_size"; width: parent.width; stretch: true; options: [{ v: 720, t: "720p" }, { v: 1080, t: "1080p" }, { v: 1440, t: "1440p" }, { v: 2160, t: "2160p" }]; value: panel.heightPx; onPicked: (v) => panel.heightPx = v }
        }
        Column { width: parent.width; spacing: 6
            Caption { text: "Frame rate" }
            Segmented { objectName: "ex_fps"; width: parent.width; stretch: true; options: [{ v: 30, t: "30 fps" }, { v: 60, t: "60 fps" }]; value: panel.fps; onPicked: (v) => panel.fps = v }
        }
        Item { width: parent.width; height: 34
            Text { anchors.verticalCenter: parent.verticalCenter; text: "Include game UI"; color: Theme.ink; font.family: Theme.fontText; font.pixelSize: 14 }
            GlassSwitch { objectName: "ex_ui"; anchors { right: parent.right; verticalCenter: parent.verticalCenter } checked: panel.gameUi; onToggled: (v) => panel.gameUi = v; Accessible.name: "Include game UI" }
        }
        Column { width: parent.width; spacing: 6
            Caption { text: "Save to" }
            GlassButton { width: parent.width; icon: "folder"; text: panel.output == "" ? "Videos folder, automatic name" : Fmt.fileName(panel.output); onClicked: { picker.thenStart = false; picker.open() } }
        }
        GlassButton { objectName: "ex_start"; width: parent.width; kind: "primary"; icon: "export"; text: "Export video"; enabled: panel.ready; onClicked: panel.start() }
    }
    Column {
        width: parent.width; spacing: 10
        visible: Replay.exporting
        Item { width: parent.width; height: pct.implicitHeight
            Text { text: "Exporting"; anchors.baseline: pct.baseline; color: Theme.ink; font.family: Theme.fontText; font.pixelSize: 15; font.weight: Font.DemiBold }
            Text { id: pct; anchors.right: parent.right; text: Math.floor(Replay.exportProgress * 100) + "%"; color: Theme.accent; font.family: Theme.fontText; font.pixelSize: 26; font.weight: Font.DemiBold; font.features: ({ "tnum": 1 }) }
        }
        ProgressLine { width: parent.width; value: Replay.exportProgress }
        Text { width: parent.width; wrapMode: Text.WordWrap; text: Replay.exportStage; color: Theme.ink2; font.family: Theme.fontText; font.pixelSize: 12; font.features: ({ "tnum": 1 }) }
        GlassButton { objectName: "ex_cancel"; width: parent.width; text: "Cancel export"; icon: "close"; onClicked: Replay.cancelExport() }
    }
    Rectangle {
        width: parent.width; height: res.height + 24; radius: 14
        visible: !Replay.exporting && !!Replay.exportResult
        color: Theme.card; border.width: 1; border.color: Theme.line
        Column {
            id: res
            x: 12; y: 12; width: parent.width - 24; spacing: 8
            Row { spacing: 8
                Icon { name: panel.cancelled ? "close" : panel.failed ? "alert" : "check"; size: 18; color: panel.cancelled ? Theme.ink2 : panel.failed ? Theme.danger : Theme.ok }
                Text { text: panel.cancelled ? "Export cancelled" : panel.failed ? "Export did not finish" : "Video saved"; color: Theme.ink; font.family: Theme.fontText; font.pixelSize: 14; font.weight: Font.DemiBold }
            }
            Text { width: parent.width; wrapMode: Text.WrapAnywhere; maximumLineCount: 4; elide: Text.ElideRight; text: panel.cancelled ? "No video was saved." : Replay.exportResult || ""; color: Theme.ink2; font.family: Theme.fontText; font.pixelSize: 12; textFormat: Text.PlainText }
            Flow { width: parent.width; spacing: 8; visible: !panel.failed && panel.savedUrl !== ""
                GlassButton { text: "Play"; icon: "play"; onClicked: App.openUrl(panel.savedUrl) }
                GlassButton { text: "Show in folder"; icon: "folder"; onClicked: App.openUrl(panel.savedUrl.replace(/\/[^\/]*$/, "")) }
            }
        }
    }
}
