import QtQuick
import "../components"
import "../clips/fmt.js" as Fmt

Item {
    id: page
    readonly property int total: Library.totalCount !== undefined ? Library.totalCount : (Library.count || 0)
    readonly property bool empty: total === 0
    property var sheetInfo: ({})
    property int sheetIndex: -1
    readonly property bool sheetRuns: Ui.inGame && !!sheetInfo.path && Ui.gamePath === sheetInfo.path

    readonly property var gbaCard: { void GbaSlot.revision; return GbaSlot.card(sheetInfo.path || "") }
    function showInfo(i) { sheetIndex = i; sheetInfo = Library.info(i) || ({}); infoSheet.show() }

    // ---- first run / empty library
    Item {
        anchors.fill: parent; visible: page.empty
        Column {
            anchors.centerIn: parent; width: Math.min(460, parent.width); spacing: 14
            Logo { size: 84; anchors.horizontalCenter: parent.horizontalCenter }
            Txt { text: "Add your first game"; role: "display"; font.pixelSize: 28; width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap }
            Txt { text: "Drop a .nds file anywhere in this window, or choose one. Duolume reads your files where they are and keeps saves in its own folder."; tone: "2"; width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap; lineHeight: 1.2 }
            Row { anchors.horizontalCenter: parent.horizontalCenter; spacing: 10; topPadding: 8
                GlassButton { objectName: "btn_import_empty"; kind: "primary"; icon: "plus"; text: "Add a game"; implicitHeight: 42; navPreferred: true; onClicked: Ui.shell.importRom() }
                GlassButton { objectName: "btn_folder_empty"; icon: "folder"; text: "Add a folder"; implicitHeight: 42; onClicked: Ui.shell.importFolder() } }
        }
    }

    Column {
        id: top; width: parent.width; spacing: 12; visible: !page.empty
        // ---- the game that is running
        Rectangle {
            visible: Ui.inGame; width: parent.width; height: visible ? now.height + 24 : 0; radius: Theme.rCard; color: Theme.accentSoft
            Flow {
                id: now; x: 14; y: 12; width: parent.width - 28; spacing: 8
                GlassButton { objectName: "btn_resume"; kind: "primary"; icon: "play"; text: "Resume"; navPreferred: true; onClicked: Ui.shell.closeMenu() }
                GlassButton { objectName: "btn_reset"; icon: "reset"; text: "Reset"; onClicked: resetSheet.show() }
                GlassButton { objectName: "btn_stop"; icon: "stop"; text: "Stop"; onClicked: Session.stop() }
                GlassButton { objectName: "btn_import_save"; icon: "save"; text: "Import save"; onClicked: Ui.shell.importSave() }
                GlassButton { objectName: "btn_screenshot"; icon: "camera"; text: "Screenshot"; onClicked: { var p = Session.screenshot(); if (p) Ui.toast("Screenshot saved") } }
                GlassButton { visible: (CfgStore.overrideCount || 0) > 0; icon: "system"; text: CfgStore.overrideCount + " game settings"; onClicked: Ui.shell.openTab("system") }
            }
        }
        Item {
            id: tools
            width: parent.width; height: narrow ? 84 : 38
            readonly property bool narrow: width < 720
            SearchField { id: search; objectName: "field_search"; placeholder: "Search " + page.total + (page.total === 1 ? " game" : " games"); width: tools.narrow ? parent.width : 280
                onTextChanged: if (Library.searchText !== undefined) Library.searchText = text }
            Row {
                anchors.right: parent.right; anchors.bottom: parent.bottom; spacing: 8
                Segmented { objectName: "seg_sort"; anchors.verticalCenter: parent.verticalCenter; options: [{ v: "recent", t: "Recent" }, { v: "title", t: "Title" }, { v: "playtime", t: "Time" }]; value: Library.sortBy || "recent"; onPicked: function (v) { Library.sortBy = v } }
                IconButton { objectName: "btn_rescan"; icon: "loop"; tip: "Look for new games"; plain: false; onClicked: Library.rescan() }
                IconButton { objectName: "btn_folder"; icon: "folder"; tip: "Add a folder of games"; plain: false; onClicked: Ui.shell.importFolder() }
                GlassButton { objectName: "btn_import"; icon: "plus"; text: tools.narrow ? "" : "Add a game"; tip: tools.narrow ? "Add a game" : ""; kind: Ui.inGame ? "normal" : "primary"; onClicked: Ui.shell.importRom() }
            }
        }
        Row { visible: Library.scanning === true; spacing: 12; width: parent.width
            ProgressLine { width: Math.min(260, parent.width * 0.4); value: Library.scanProgress || 0; anchors.verticalCenter: parent.verticalCenter }
            Txt { text: Library.scanStatus || "Looking for games"; role: "caption"; tone: "2"; width: parent.width - 280 } }
    }
    EmptyState { visible: !page.empty && rep.count === 0; anchors.centerIn: parent; icon: "search"; title: "No matches"; text: "Try a different title or publisher." }

    Scroll {
        id: sc
        visible: !page.empty
        anchors { top: top.bottom; topMargin: 14; left: parent.left; right: parent.right; bottom: parent.bottom }
        Flow {
            id: flow; width: parent.width; spacing: 16; topPadding: 4; bottomPadding: 14; leftPadding: 4
            readonly property int cols: Math.max(page.width < 560 ? 2 : 1, Math.floor((width - 8 + spacing) / (212 + spacing)))
            readonly property real cardW: Math.min(250, Math.floor((width - 10 - spacing * (cols - 1)) / cols))
            Repeater {
                id: rep; model: Library
                Cartridge { width: flow.cardW; onInfo: page.showInfo(index) }
            }
        }
    }

    component Cartridge: FocusScope {
        id: card
        required property int index
        required property var model
        signal info()
        property bool navigable: true
        property bool navPreferred: index === 0 && !Ui.inGame
        property real focusRadius: 20
        readonly property bool missing: model.missing === true
        readonly property bool current: Ui.inGame && Ui.gamePath === model.path
        function navAccept() { play() }
        function play() { if (missing) { Ui.toast("The file has moved. Add the game again to play it."); return } if (current) Ui.shell.closeMenu(); else Ui.shell.launch(model.path) }
        objectName: "card_" + index
        height: 268
        activeFocusOnTab: true
        scale: ma.pressed ? 0.975 : 1
        Behavior on scale { enabled: !Theme.reduce; SpringAnimation { spring: 4; damping: 0.35; epsilon: 0.001 } }
        Rectangle {                                     // shell
            anchors.fill: parent; radius: 20; topRightRadius: 34
            color: ma.containsMouse || card.activeFocus ? Theme.cardHover : Theme.card
            border.width: 1; border.color: card.current ? Theme.accent : Theme.dark ? Qt.rgba(1, 1, 1, 0.08) : Qt.rgba(1, 1, 1, 0.8)
            Behavior on color { ColorAnimation { duration: 140 * Theme.motion } }
        }
        MouseArea { id: ma; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; acceptedButtons: Qt.LeftButton | Qt.RightButton
            onClicked: function (m) { Nav.showFocus = false; card.forceActiveFocus(); if (m.button === Qt.RightButton) card.info() }
            onDoubleClicked: card.play() }
        Rectangle {                                     // label
            id: label; x: 10; y: 10; width: parent.width - 20; height: 116; radius: 12; topRightRadius: 25
            color: Theme.dark ? Qt.rgba(0.34, 0.79, 0.73, 0.10) : Qt.rgba(0.05, 0.46, 0.43, 0.09)
            Rectangle { anchors.centerIn: parent; width: 80; height: 80; radius: 18; color: Theme.dark ? "#26302e" : "#ffffff"
                Image { id: img; anchors.centerIn: parent; width: 64; height: 64; source: card.model.icon || ""; smooth: false; asynchronous: true; fillMode: Image.PreserveAspectFit; visible: status === Image.Ready }
                Logo { anchors.centerIn: parent; size: 46; visible: !img.visible; opacity: 0.55 } }
        }
        Column {
            x: 14; anchors.top: label.bottom; anchors.topMargin: 11; width: parent.width - 28; spacing: 3
            Txt { text: card.model.shortTitle || card.model.title || "Untitled"; role: "body"; font.weight: Font.DemiBold; width: parent.width }
            Txt { text: card.missing ? "File not found" : [card.model.publisher, card.model.region, Ui.sizeText(card.model.sizeMB)].filter(function (s) { return s }).join("  \u00b7  "); tone: card.missing ? "danger" : "2"; role: "caption"; width: parent.width }
            Row { spacing: 6; topPadding: 4; height: 26
                Chip { visible: card.model.hasProfile === true; accent: true; text: "Profile" }
                Txt { anchors.verticalCenter: parent.verticalCenter; role: "caption"; tone: "3"; text: card.current ? "Playing now" : card.model.playMinutes > 0 ? (card.model.playMinutes >= 60 ? Math.floor(card.model.playMinutes / 60) + " h " : "") + Math.round(card.model.playMinutes % 60) + " min played" : card.model.lastPlayed > 0 ? card.model.lastPlayedText : "Not played yet" } }
        }
        GlassButton { objectName: "btn_play_" + card.index; anchors { left: parent.left; right: more.left; bottom: parent.bottom; leftMargin: 12; rightMargin: 6; bottomMargin: 12 }
            navigable: false; activeFocusOnTab: false; kind: card.missing ? "normal" : "primary"; icon: "play"; text: card.current ? "Resume" : "Play"; enabled: !card.missing; onClicked: card.play() }
        IconButton { id: more; objectName: "btn_info_" + card.index; icon: "more"; tip: "Details"; plain: false; anchors { right: parent.right; bottom: parent.bottom; margins: 12 } onClicked: card.info() }
    }

    Sheet {
        id: infoSheet; title: page.sheetInfo.title || "Game details"; sheetWidth: 500
        Repeater {
            model: { var s = page.sheetInfo, r = [["Publisher", s.publisher], ["Game ID", Ui.codeText(s.gameCode)], ["Region", s.region], ["Revision", s.revision !== undefined ? "Rev " + s.revision : ""], ["Size", Ui.sizeText(s.sizeMB)], ["Last played", Ui.inGame && Ui.gamePath === s.path ? "Playing now" : s.lastPlayed ? String(s.lastPlayedText).replace(/^Played t/, "T").replace(/^Played y/, "Y").replace(/^Played /, "") : "Never"], ["Time played", s.playMinutes ? Fmt.plural(Math.round(s.playMinutes), "minute", "minutes") : s.lastPlayed ? "Less than a minute" : ""], ["Profile", s.hasProfile ? "Available" : "None"], ["GBA slot", page.gbaCard.name + (page.gbaCard.missing ? " (file not found)" : page.gbaCard.pending ? " (from the next start)" : "")], ["File", String(s.path || "").replace(/([\/\\])/g, "$1\u200b")]]; return r.filter(function (x) { return x[1] }) }
            Item { id: ir; required property var modelData; width: parent ? parent.width : 0; height: Math.max(20, v.y + v.contentHeight + 4)
                Txt { text: ir.modelData[0]; tone: "3"; role: "label"; width: 92 }
                Txt { id: v; x: 100; width: ir.width - 100; text: String(ir.modelData[1]); role: "label"; wrapMode: Text.Wrap } }
        }
        GlassButton { objectName: "btn_gba"; text: "Change the GBA slot"; onClicked: { infoSheet.closeSheet(); gbaSheet.show() } }
        actions: [
            GlassButton { objectName: "btn_remove"; kind: "danger"; icon: "trash"; text: "Remove"; onClicked: { infoSheet.closeSheet(); removeSheet.show() } },
            GlassButton { icon: "folder"; text: "Show file"; onClicked: App.reveal(page.sheetInfo.path || "") },
            GlassButton { objectName: "btn_sheet_play"; kind: "primary"; icon: "play"; text: page.sheetRuns ? "Resume" : "Play"; enabled: page.sheetInfo.missing !== true; navPreferred: true; onClicked: { infoSheet.closeSheet(); if (page.sheetRuns) Ui.shell.closeMenu(); else Ui.shell.launch(page.sheetInfo.path) } }
        ]
    }
    Sheet {
        id: gbaSheet; title: "GBA slot"; text: "For " + (page.sheetInfo.title || "this game") + ". Every DS game keeps its own card."; sheetWidth: 680
        GbaSlotRows { width: parent.width; path: page.sheetInfo.path || "" }
        actions: [ GlassButton { objectName: "btn_gba_done"; kind: "primary"; text: "Done"; navPreferred: true; onClicked: gbaSheet.closeSheet() } ]
    }
    Sheet {
        id: removeSheet; title: "Remove from the library?"; text: "The game file and its save stay where they are. Only the entry in this list goes away."
        actions: [ GlassButton { text: "Cancel"; onClicked: removeSheet.closeSheet() }, GlassButton { objectName: "btn_remove_confirm"; kind: "danger"; text: "Remove"; onClicked: { Library.remove(page.sheetIndex); removeSheet.closeSheet() } } ]
    }
    Sheet {
        id: resetSheet; title: "Reset the game?"; text: "Anything since your last save in the game is lost."
        actions: [ GlassButton { text: "Cancel"; onClicked: resetSheet.closeSheet() }, GlassButton { objectName: "btn_reset_confirm"; kind: "primary"; text: "Reset"; onClicked: { resetSheet.closeSheet(); Session.reset(); Ui.shell.closeMenu() } } ]
    }
}
