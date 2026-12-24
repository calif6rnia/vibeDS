import QtQuick
import QtQuick.Window
import QtQuick.Dialogs
import Duolume 1.0
import "components"
import "fullscreen.js" as Full

Window {
    id: root
    width: 1280; height: 800
    minimumWidth: 480; minimumHeight: 480
    visible: true
    title: Ui.inGame && Session.title ? Session.title + " \u2013 Duolume" : "Duolume"
    readonly property bool systemBackdrop: App.backdropActive === true && Cfg.ui_backdrop === true
    color: systemBackdrop && !Ui.inGame ? "transparent" : Theme.bg

    readonly property string state: Session.state || "idle"
    readonly property bool inReplay: Replay.active === true
    readonly property bool showMenu: !inReplay && state !== "loading" && state !== "error" && (App.menuOpen === true || !Ui.inGame)
    readonly property bool overlay: Ui.overlay && Ui.inGame
    readonly property bool compact: width < 760
    property int tabIndex: 0
    readonly property var tabs: [
        { id: "games", t: "Games", icon: "games", page: "GamesPage" }, { id: "states", t: "States", icon: "states", page: "StatesPage" },
        { id: "clips", t: "Clips", icon: "clips", page: "ClipsPage" }, { id: "display", t: "Display", icon: "display", page: "DisplayPage" },
        { id: "graphics", t: "Graphics", icon: "graphics", page: "GraphicsPage" }, { id: "sound", t: "Sound", icon: "sound", page: "SoundPage" },
        { id: "controls", t: "Controls", icon: "controls", page: "ControlsPage" }, { id: "cheats", t: "Cheats", icon: "key", page: "CheatsPage" },
        { id: "profile", t: "Profile", icon: "profile", page: "ProfilePage" }, { id: "system", t: "System", icon: "system", page: "SystemPage" }]
    property var gameInfo: ({})
    property string lastPath: ""

    // ---- commands (also used by automation scripts)
    function openTab(id) { for (var i = 0; i < tabs.length; ++i) if (tabs[i].id === id) { tabIndex = i; return true } return false }
    function launch(path) {
        if (!Session.launch(path)) return false     // damaged or missing: the message was shown, whatever was running goes on
        lastPath = path; Ui.gamePath = path
        gameInfo = typeof Library.infoForPath === "function" ? (Library.infoForPath(path) || {}) : {}
        App.menuOpen = false; return true
    }
    // An explicit pause or resume overrides what the menu would do on close.
    function userPause() { if (wantsPause) { menuPaused = !menuPaused } else Session.togglePause() }
    function openMenu() { App.menuOpen = true }
    function closeMenu() { if (Ui.inGame) App.menuOpen = false }
    function toggleMenu() { if (inReplay || !Ui.inGame) return; App.menuOpen = !App.menuOpen }
    function setOverlay(on) { Ui.overlay = on; if (on) App.menuOpen = true }
    function goBack() {
        if (Nav.back()) return
        if (inReplay) { Replay.close(); return }
        if (state === "error") { Session.stop(); return }
        if (App.menuOpen && Ui.inGame) App.menuOpen = false
    }
    // Scrolls a control into view by objectName (automation and deep links)
    function findItem(name, item) {
        item = item || content
        if (!item.visible) return null
        if (item.objectName === name) return item
        for (var i = 0; i < item.children.length; ++i) { var r = findItem(name, item.children[i]); if (r) return r }
        return null
    }
    function showItem(name) { var f = findItem(name); if (!f) return false; var p = f.parent; while (p) { if (typeof p.ensureVisible === "function") p.ensureVisible(f); p = p.parent } return true }
    property var probe: ({})
    readonly property alias compare: split
    function importRom() { romDialog.open() }
    function importFolder() { folderDialog.open() }
    function importSave() { saveDialog.open() }
    function toggleFullscreen() { Cfg.disp_fullscreen = !Cfg.disp_fullscreen }
    function act(a, down, slot, save) {
        if (a === "fastforward") { Session.fastForward = down; return }
        if (a === "compare") { split.key(down); return }
        if (!down) return
        switch (a) {
        case "menu": toggleMenu(); break
        case "pause": userPause(); break
        case "framestep": Session.stepFrame(); break
        case "quickslot": if (save) States.saveSlot(slot); else States.loadSlot(slot); break
        case "swap": Cfg.disp_main = Cfg.disp_main === 0 ? 1 : 0; break
        case "expand": Layout.toggleSecond(); break
        case "record": if (Replay.recording) Replay.stopRecording(""); else if (Ui.inGame) Replay.startRecording(); break
        case "screenshot": if (Ui.inGame) { var p = Session.screenshot(); if (p) App.toast("Screenshot saved") } break
        case "fullscreen": toggleFullscreen(); break
        case "overlay": if (!Ui.inGame || inReplay) break; if (overlay && App.menuOpen) closeMenu(); else setOverlay(true); break
        }
    }

    Component.onCompleted: { Nav.root = content; Nav.primary = menu.body; Ui.shell = root; Ui.gameView = view; content.forceActiveFocus(); if (startMaximized) show(Full.Maximized); applyFullscreen() }
    // A game can also start from the command line or a script: look its details up again once it runs.
    onStateChanged: {
        if (state === "idle" || state === "error") menuPaused = false
        if (state === "running" && gameInfo.gameCode !== Session.gameCode)
            for (var i = 0; i < (Library.count || 0); ++i) { var m = Library.info(i); if (m && m.gameCode === Session.gameCode) { gameInfo = m; lastPath = m.path || ""; Ui.gamePath = lastPath; break } }
    }
    // ---- full screen follows the setting, including the one saved last time. The rules are in fullscreen.js
    property int restoreVisibility: Window.Windowed
    readonly property bool wantFullscreen: Cfg.disp_fullscreen === true
    property bool realWindow: App.testMode !== true      // main.cpp: a test keeps a plain window unless its script asks for the real one
    property bool startMaximized: false
    // Tests only (script line "# window area WxH"): this rectangle plays the monitor and shownMode the state of the window, so nothing on the PC is covered.
    property rect testScreen: Qt.rect(0, 0, 0, 0)
    readonly property bool pretend: testScreen.width > 0
    property int pretendMode: Full.Windowed
    property rect pretendPlace: Qt.rect(0, 0, 0, 0)
    readonly property int shownMode: pretend ? pretendMode : visibility
    property bool maximizePending: false
    function show(mode) {
        if (!pretend) { visibility = mode; return }
        if (pretendMode === Full.Windowed) pretendPlace = Qt.rect(x, y, width, height)
        pretendMode = mode
        var r = mode === Full.Windowed ? pretendPlace : testScreen
        x = r.x; y = r.y; width = r.width; height = mode === Full.Maximized ? r.height - 40 : r.height     // 40: a pretend taskbar
    }
    function applyFullscreen() {
        if (!realWindow && !pretend) return
        var r = Full.request({ restore: restoreVisibility, pending: maximizePending }, wantFullscreen, shownMode)
        restoreVisibility = r.restore; maximizePending = r.show.length > 1
        if (r.show.length) show(r.show[0])
        if (maximizePending) Qt.callLater(finishRestore)
    }
    function finishRestore() { if (!maximizePending) return; maximizePending = false; show(Full.Maximized) }
    onWantFullscreenChanged: applyFullscreen()
    onShownModeChanged: modeSettled.restart()
    Timer { id: modeSettled; interval: 300; onTriggered: if ((root.realWindow || root.pretend) && !root.maximizePending && Full.setting(root.wantFullscreen, root.shownMode) !== root.wantFullscreen) Cfg.disp_fullscreen = false }
    onInReplayChanged: if (inReplay) App.menuOpen = true     // keeps the controller on the editor; closing it returns to Clips
    onShowMenuChanged: { if (showMenu) Qt.callLater(function () { if (Nav.showFocus) Nav.focusFirst(menu.body) }); else content.forceActiveFocus() }
    Binding { target: Layout; property: "windowWidth"; value: view.width; when: Layout.windowWidth !== undefined; restoreMode: Binding.RestoreNone }
    Binding { target: Layout; property: "windowHeight"; value: view.height; when: Layout.windowHeight !== undefined; restoreMode: Binding.RestoreNone }

    Connections { target: App; ignoreUnknownSignals: true; function onToastRequested(t) { toast.show(t) } }
    Connections { target: States; ignoreUnknownSignals: true; function onNotice(t) { toast.show(t) } }
    Connections { target: Session; ignoreUnknownSignals: true; function onNotice(t) { toast.show(t) } }
    Connections { target: Replay; ignoreUnknownSignals: true; function onNotice(t) { if (!root.inReplay) toast.show(t) } }
    Connections { target: Profiles; ignoreUnknownSignals: true; function onNotice(t) { toast.show(t) } }

    // The full menu pauses the game; it resumes on close only if the menu paused it. Overlay mode keeps it running.
    property bool menuPaused: false
    readonly property bool wantsPause: showMenu && Ui.inGame && !Ui.overlay
    onWantsPauseChanged: Qt.callLater(syncPause)      // deferred: Session.state feeds wantsPause
    function syncPause() {
        if (wantsPause) { if (state === "running") { menuPaused = true; Session.setPaused(true) } }
        else if (menuPaused && !inReplay) { menuPaused = false; if (state === "paused") Session.setPaused(false) }
    }
    Connections { target: Library; ignoreUnknownSignals: true
        function onImportFailed(f, r) { toast.show(r) }
        function onImported(p, t) { toast.show(t + " added") } }
    Connections { target: Pad; ignoreUnknownSignals: true
        function onNavigate(dir) { if (root.showMenu || Nav.modals.length || root.inReplay || root.state === "error") Nav.move(dir) }
        function onAccept() { Nav.accept() }
        function onBack() { root.goBack() }
        function onMenu() { root.toggleMenu() }
        function onTab(d) { if (root.showMenu && !Nav.modals.length) { Nav.showFocus = true; root.tabIndex = (root.tabIndex + d + root.tabs.length) % root.tabs.length } }
        function onHotkey(a, down, slot, save) { root.act(a, down, slot, save) } }

    Item {
        id: content
        anchors.fill: parent; focus: true
        function wantsMenuKeys() { return root.showMenu || Nav.modals.length > 0 || root.inReplay || root.state === "error" }
        Keys.onPressed: function (e) {
            if (Pad.capturing) { if (typeof Pad.handleKey === "function") Pad.handleKey(e.key, true, e.modifiers, e.isAutoRepeat); e.accepted = true; return }
            if (e.key === Qt.Key_Return && (e.modifiers & Qt.AltModifier)) { if (!e.isAutoRepeat) root.toggleFullscreen(); e.accepted = true; return }
            if (e.key === Qt.Key_Escape) {
                var what = Full.escape({ closable: Nav.modals.length > 0 || root.state === "error" || root.inReplay, inGame: Ui.inGame, full: root.wantFullscreen })
                if (what === "back") root.goBack(); else if (what === "leave") Cfg.disp_fullscreen = false; else root.toggleMenu()
                e.accepted = true; return }
            if (wantsMenuKeys()) {
                var d = e.key === Qt.Key_Left ? "left" : e.key === Qt.Key_Right ? "right" : e.key === Qt.Key_Up ? "up" : e.key === Qt.Key_Down ? "down" : ""
                if (d) { Nav.move(d); e.accepted = true; return }
                if (e.key === Qt.Key_Return || e.key === Qt.Key_Enter || e.key === Qt.Key_Space) { Nav.accept(); e.accepted = true; return }
                if (e.key === Qt.Key_PageUp || e.key === Qt.Key_PageDown) { if (root.showMenu) root.tabIndex = (root.tabIndex + (e.key === Qt.Key_PageUp ? -1 : 1) + root.tabs.length) % root.tabs.length; e.accepted = true; return }
                if (e.key === Qt.Key_Tab || e.key === Qt.Key_Backtab) { Nav.showFocus = true; return }
            }
            if (split.on && (e.modifiers & Qt.ShiftModifier) && (e.key === Qt.Key_Left || e.key === Qt.Key_Right)) { split.set(split.pos + (e.key === Qt.Key_Left ? -0.02 : 0.02)); e.accepted = true; return }
            if (typeof Pad.handleKey !== "function") return
            // F-keys and other shortcuts work in the menu; DS buttons only reach the game while it is in front
            if (!wantsMenuKeys() || (e.key >= Qt.Key_F1 && e.key <= Qt.Key_F35)) {
                var r = Pad.handleKey(e.key, true, e.modifiers, e.isAutoRepeat)
                if (r && r.consumed) { e.accepted = true; if (r.action && !(e.isAutoRepeat && r.action !== "framestep")) root.act(r.action, true, r.slot || 0, r.save === true) }
            }
        }
        Keys.onReleased: function (e) {
            if (e.isAutoRepeat || typeof Pad.handleKey !== "function") return
            var r = Pad.handleKey(e.key, false, e.modifiers, false)
            if (r && r.consumed) { e.accepted = true; if (r.action) root.act(r.action, false, r.slot || 0, r.save === true) }
        }

        // ---- everything glass can refract
        Backdrop {
            id: back; anchors.fill: parent
            ShaderEffect {
                anchors.fill: parent; visible: !view.visible
                property real dark: Theme.dark ? 1 : 0
                property size size: Qt.size(width, height)
                property real time: 0
                property color baseIn: Qt.rgba(Theme.bg.r, Theme.bg.g, Theme.bg.b, root.systemBackdrop ? 0.62 : 1)
                property color accent: Theme.accent
                property color warm: Theme.warm
                fragmentShader: "qrc:/shaders/ui/ambient.frag.qsb"
            }
            Rectangle { anchors.fill: parent; visible: view.visible; color: "#050807" }
            GameView { id: view; objectName: "gameView"; anchors.fill: parent; visible: Ui.inGame || root.inReplay }
            Rectangle { visible: pad.visible && pad.strip; x: pad.pr.x; y: pad.pr.y; width: pad.pr.width; height: pad.pr.height; color: Theme.dark ? "#141b1a" : "#dfe6e3" }
        }

        MouseArea {
            id: stageMouse
            anchors.fill: parent; enabled: Ui.inGame && !root.inReplay && (!root.showMenu || root.overlay)
            acceptedButtons: Qt.LeftButton | Qt.MiddleButton | Qt.RightButton | Qt.BackButton | Qt.ForwardButton
            property bool touching: false
            // the other buttons are bound like keys (code: 0x200000 | button); returns false when nothing is bound to it
            function bound(button, down, mods) {
                var r = Pad.handleKey(0x200000 | button, down, mods, false)
                if (r && r.consumed && r.action) root.act(r.action, down, r.slot || 0, r.save === true)
                return !!(r && r.consumed)
            }
            function send(x, y, down, drag) {
                var t = drag && typeof Layout.touchDrag === "function" ? Layout.touchDrag(x, y) : Layout.touchAt(x, y)
                if (!t || (!drag && t.hit !== undefined && !t.touch)) return false
                Pad.setPointer(t.x || 0, t.y || 0, down); return true
            }
            onPressed: function (m) { Nav.showFocus = false; if (m.button !== Qt.LeftButton) { if (!bound(m.button, true, m.modifiers) && m.button === Qt.MiddleButton) Layout.toggleSecond(); return } content.forceActiveFocus(); touching = send(m.x, m.y, true, false) }
            onPositionChanged: function (m) { if (touching) send(m.x, m.y, true, true) }
            onReleased: function (m) { if (m.button !== Qt.LeftButton) { bound(m.button, false, m.modifiers); return } if (touching) { send(m.x, m.y, false, true); touching = false } }
            // The pen goes up when the menu opens over a press; the rest of that press is ignored, whichever item gets it
            function lift() { if (touching) Pad.setPointer(0, 0, false); touching = false }
            onEnabledChanged: if (!enabled) lift()
            Connections { target: App; function onMenuOpenChanged() { stageMouse.lift() } }
            onCanceled: { lift(); [Qt.RightButton, Qt.MiddleButton, Qt.BackButton, Qt.ForwardButton].forEach(function (b) { bound(b, false, 0) }) }
        }
        HoverHandler { id: stageHover; onPointChanged: Theme.light = Qt.point(point.position.x / Math.max(1, content.width), point.position.y / Math.max(1, content.height)) }

        PipHandles { anchors.fill: parent; pointer: stageHover.point.position; pointerIn: stageHover.hovered; visible: Ui.inGame && !root.inReplay && (!root.showMenu || root.overlay) }
        SplitCompare { id: split; objectName: "split_compare"; anchors.fill: parent; view: view; usable: Ui.inGame && !root.inReplay && Cfg.gfx_remaster !== false; visible: shown && (!root.showMenu || root.overlay) }
        OnScreenPad { id: pad; anchors.fill: parent; visible: Ui.inGame && !root.inReplay && Cfg.disp_onscreen_pad === true && !root.showMenu; onMenu: root.toggleMenu() }
        Loader { id: hud; anchors.fill: parent; active: Ui.inGame && !root.inReplay; visible: !root.showMenu || root.overlay; source: "GameOverlay.qml" }

        // ---- blurred veil over the running game while the full menu is open
        ShaderEffect {
            anchors.fill: parent; property var source: back.deepTexture
            opacity: root.showMenu && Ui.inGame && !root.overlay ? 1 : 0; visible: opacity > 0.005
            Behavior on opacity { NumberAnimation { duration: 220 * Theme.motion; easing.type: Easing.OutCubic } }
            Rectangle { anchors.fill: parent; color: Theme.dark ? Qt.rgba(0.02, 0.05, 0.05, 0.42) : Qt.rgba(0.94, 0.97, 0.96, 0.30) }
        }
        MouseArea { anchors.fill: parent; visible: root.showMenu && Ui.inGame && !root.overlay; onClicked: root.closeMenu(); hoverEnabled: true; onWheel: function (w) { w.accepted = true } }

        MenuShell { id: menu; anchors.fill: parent; shell: root; open: root.showMenu }
        Loader { id: editor; anchors.fill: parent; active: root.inReplay; source: "ReplayEditor.qml"; focus: active; onLoaded: item.forceActiveFocus() }
        LoadingView { anchors.fill: parent; shown: root.state === "loading"; info: root.gameInfo }
        ErrorView { anchors.fill: parent; shown: root.state === "error"; shell: root }
        DropArea {
            id: drop; anchors.fill: parent
            onEntered: function (d) { d.accepted = d.hasUrls }
            onDropped: function (d) { for (var i = 0; i < d.urls.length; ++i) Library.importRom(d.urls[i]); root.openTab("games") }
            Rectangle { anchors.fill: parent; anchors.margins: 12; radius: Theme.rWin; visible: drop.containsDrag; color: Theme.accentSoft; border.width: 2.5; border.color: Theme.accent
                Glass { anchors.centerIn: parent; width: 260; height: 56; radius: 28; tintStrength: 0.8
                    Txt { anchors.centerIn: parent; text: "Drop to add to your library"; role: "label" } } }
        }
        Toast { id: toast; objectName: "toast"        // clear of the on-screen buttons: between L and R in the portrait strip, above Select and Start otherwise
            lift: pad.visible ? 62 : 26; topAt: pad.visible && pad.strip ? pad.pr.y + 12 : -1
            room: pad.visible && pad.strip ? Math.max(120, pad.pr.width - 2 * (14 + pad.u * 1.9) - 20) : Theme.winW - 32 }
        MouseArea {      // while a key is being chosen, a mouse button counts as well; left clicks still reach the page
            anchors.fill: parent; z: 100; visible: Pad.capturing === true && Pad.captureDevice === "key"
            acceptedButtons: Qt.RightButton | Qt.MiddleButton | Qt.BackButton | Qt.ForwardButton
            onPressed: function (m) { Pad.handleKey(0x200000 | m.button, true, 0, false) }
        }
        FocusRing { objectName: "focus_ring"; target: { void root.activeFocusItem; var f = root.activeFocusItem; while (f && f.navigable !== true) f = f.parent; return f } }
        Splash { anchors.fill: parent; enabled: false; visible: opacity > 0 && App.testMode !== true }
    }

    FileDialog { id: romDialog; title: "Add a game"; fileMode: FileDialog.OpenFiles; nameFilters: ["Nintendo DS games (*.nds *.srl *.dsi *.zip *.7z)", "All files (*)"]
        onAccepted: { for (var i = 0; i < selectedFiles.length; ++i) Library.importRom(selectedFiles[i]) } }
    FolderDialog { id: folderDialog; title: "Add a folder of games"; onAccepted: Library.addFolder(selectedFolder) }
    FileDialog { id: saveDialog; title: "Import a save file"; nameFilters: ["Save files (*.sav *.dsv *.bin)", "All files (*)"]; onAccepted: Session.importSave(selectedFile) }
}
