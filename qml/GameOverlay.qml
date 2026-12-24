import QtQuick
import "components"
import "clips/fmt.js" as Fmt

// In-game HUD. Fill the game view with it. It never takes keyboard focus and only its own buttons catch clicks.
Item {
    id: hud
    anchors.fill: parent
    readonly property bool inGame: Session.state === "running" || Session.state === "paused"
    readonly property bool live: inGame && !App.menuOpen && !Replay.active
    property bool awake: false
    readonly property bool barShown: live && (awake || barHover.hovered)
    property Item focusBefore: null
    // Toolbar buttons take focus when clicked; hand it straight back so game keys keep working
    function giveBack() { if (focusBefore && focusBefore.visible) focusBefore.forceActiveFocus() }
    onBarShownChanged: if (barShown) focusBefore = Window.activeFocusItem
    component Tool: IconButton { activeFocusOnTab: false; navigable: false; onClicked: hud.giveBack() }
    visible: inGame

    // Where the toolbar can sit without covering the game: the bar above the picture, a bar beside it, or ("edge") hidden until the pointer rests on the top edge.
    readonly property bool padOn: Cfg.disp_onscreen_pad === true
    readonly property real barLong: 8 * 36 + 7 * tools.spacing + 16
    readonly property real barThick: 50
    readonly property rect picture: {
        var a = Layout.mainRect, b = Layout.secondRect
        if (!Layout.dual && !Layout.secondExpanded) return a
        var x = Math.min(a.x, b.x), y = Math.min(a.y, b.y)
        return Qt.rect(x, y, Math.max(a.x + a.width, b.x + b.width) - x, Math.max(a.y + a.height, b.y + b.height) - y)
    }
    function coversInset(x, y, w, h) { if (!Layout.hasSecond || Layout.dual || Layout.secondExpanded) return false; var r = Layout.secondRect; return x < r.x + r.width && x + w > r.x && y < r.y + r.height && y + h > r.y }
    readonly property string barPlace: {
        var p = picture, rightGap = width - p.x - p.width
        if (p.y >= barThick + 8 && !coversInset((width - barLong) / 2, 0, barLong, p.y)) return "top"
        if (!padOn && height >= barLong + 40) {
            if (rightGap >= barThick + 8 && !coversInset(width - rightGap, (height - barLong) / 2, rightGap, barLong)) return "right"
            if (p.x >= barThick + 8 && !coversInset(0, (height - barLong) / 2, p.x, barLong)) return "left"
        }
        return "edge"
    }
    readonly property bool barSide: barPlace === "left" || barPlace === "right"
    onBarPlaceChanged: { awake = false; dwell.stop() }
    Timer { id: dwell; interval: 180; onTriggered: { hud.awake = true; idle.restart() } }
    Timer { id: hintIdle; interval: 1500; onTriggered: hud.hint = false }
    property bool hint: false
    function pointerMoved(p) {
        if (barPlace !== "edge") { awake = true; idle.restart(); return }
        hint = true; hintIdle.restart()
        if (p.y <= 8) { if (!awake && !dwell.running) dwell.start() }
        else { dwell.stop(); if (p.y > barThick + 40) awake = false }
    }
    // A thin handle shows where the hidden toolbar is
    Rectangle { objectName: "hud_handle"; anchors.horizontalCenter: parent.horizontalCenter; y: 2; width: 64; height: 4; radius: 2; color: "#e6ffffff"; border.width: 1; border.color: "#60000000"
        visible: opacity > 0.01; opacity: hud.live && hud.barPlace === "edge" && hud.hint && !hud.barShown ? 0.8 : 0
        Behavior on opacity { NumberAnimation { duration: 170 } } }

    HoverHandler {
        id: move
        enabled: hud.live
        property point last: Qt.point(-1, -1)
        onPointChanged: {
            var p = point.position
            if (Math.abs(p.x - last.x) + Math.abs(p.y - last.y) > 3) { var first = last.x < 0; last = p; if (!first) hud.pointerMoved(p) }
        }
        onHoveredChanged: if (!hovered) { dwell.stop(); idle.restart() }
    }
    Timer { id: idle; interval: 2200; onTriggered: hud.awake = false }

    // Toolbar
    Item {
        id: bar
        objectName: "hud_bar"
        width: tools.implicitWidth + 16; height: tools.implicitHeight + 14
        x: Math.round(hud.barPlace === "right" ? (hud.width + hud.picture.x + hud.picture.width - width) / 2 : hud.barPlace === "left" ? (hud.picture.x - width) / 2 : (hud.width - width) / 2)
        // only the way in and out is animated: in a new place it never glides over the touch screen
        property real slide: hud.barShown ? 1 : 0
        y: hud.barSide ? Math.round((hud.height - height) / 2) : -height * 0.5 * (1 - slide) + slide * (hud.barPlace === "top" ? Math.round((hud.picture.y - height) / 2) : 14)
        opacity: hud.barShown ? 1 : 0
        visible: opacity > 0.01
        enabled: hud.barShown
        Behavior on slide { enabled: !Cfg.ui_reduce_motion; SpringAnimation { spring: 4; damping: 0.42; epsilon: 0.003 } }
        Behavior on opacity { NumberAnimation { duration: 170 } }
        HoverHandler { id: barHover }
        Glass { anchors.fill: parent; radius: Math.min(width, height) / 2; tintStrength: 0.76; depth: 0.9 }
        MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons }
        Grid {
            id: tools
            anchors.centerIn: parent
            columns: hud.barSide ? 1 : 8
            spacing: hud.width < 560 ? 0 : 4
            Tool { icon: "menu"; tip: "Menu  Esc"; onClicked: App.menuOpen = true }
            Tool { icon: Session.state === "paused" ? "play" : "pause"; tip: Session.state === "paused" ? "Resume" : "Pause"; onClicked: Session.togglePause() }
            Tool { icon: "ff"; tip: Session.fastForward ? "Normal speed" : "Fast forward"; checked: Session.fastForward; onClicked: Session.fastForward = !Session.fastForward }
            Tool { icon: "save"; tip: "Save to slot 1"; onClicked: States.saveSlot(1) }
            Tool { icon: Replay.recording ? "stop" : "record"; tip: Replay.recording ? "Stop and save clip" : "Record a clip"; filled: true; color: "#e5372b"
                onClicked: { if (Replay.recording) Replay.stopRecording("Clip " + new Date().toLocaleString(Qt.locale(), "d MMM HH.mm")); else Replay.startRecording() } }
            Tool { icon: "camera"; tip: "Screenshot"; onClicked: { var p = Session.screenshot(); App.toast(p ? "Screenshot saved: " + Fmt.fileName(p) : "The screenshot could not be saved") } }
            Tool { icon: "swap"; tip: Layout.hasSecond ? (Layout.secondExpanded ? "Shrink second screen" : "Expand second screen") : "Swap main screen"; checked: Layout.secondExpanded
                onClicked: { if (Layout.hasSecond) Layout.toggleSecond(); else Cfg.disp_main = Cfg.disp_main ? 0 : 1 } }
            Tool { objectName: "hud_fullscreen"; icon: "expand"; tip: Cfg.disp_fullscreen ? "Leave full screen" : "Full screen  F11"; onClicked: Cfg.disp_fullscreen = !Cfg.disp_fullscreen }
        }
    }

    // Badges: bottom left (bottom right when the inset is there). In portrait they sit in the free middle of the control strip.
    Row {
        id: badges
        readonly property bool strip: hud.padOn && Layout.padReserved === true
        readonly property bool dodge: hud.coversInset(0, hud.height - 46, 14 + width, 46)
        x: Math.round(strip ? Layout.padRect.x + (Layout.padRect.width - width) / 2 : dodge ? hud.width - width - 14 : 14)
        y: strip ? hud.height - 86 : hud.height - height - 14
        spacing: 8
        visible: !App.menuOpen && !Replay.active
        component Badge: Rectangle { property alias text: bt.text; property bool dot: false; property string icon: ""; height: 28; radius: 14; width: br.implicitWidth + 22; color: "#a8101319"; border.width: 1; border.color: "#24ffffff"
            Row { id: br; anchors.centerIn: parent; spacing: 7
                Icon { visible: name !== ""; name: parent.parent.icon; size: 14; color: "white"; anchors.verticalCenter: parent.verticalCenter }
                Rectangle { visible: parent.parent.dot; width: 9; height: 9; radius: 4.5; color: "#ff453a"; anchors.verticalCenter: parent.verticalCenter
                    SequentialAnimation on opacity { running: Replay.recording && !Cfg.ui_reduce_motion; loops: Animation.Infinite; NumberAnimation { to: 0.35; duration: 700; easing.type: Easing.InOutSine } NumberAnimation { to: 1; duration: 700; easing.type: Easing.InOutSine } } }
                Text { id: bt; color: "white"; font.family: Theme.fontText; font.pixelSize: 13; font.weight: Font.Medium; font.features: ({ "tnum": 1 }) } } }
        Badge { objectName: "paused_pill"; visible: Session.state === "paused" && hud.live; icon: "pause"; text: "Paused"; TapHandler { onTapped: Session.setPaused(false) } }
        Badge { visible: Replay.recording; dot: true; text: Fmt.short(Replay.recordSeconds) }
        Badge { visible: Cfg.disp_show_fps; text: Session.fps.toFixed(0) + " fps" }
        Badge { visible: Session.fastForward; text: Session.speed.toFixed(1) + "× speed" }
    }

    // Stylus: Pad.stylusX/Y are DS touch pixels, 0..255 and 0..191
    Item {
        id: stylus
        readonly property bool secondIsTouch: Layout.hasSecond && (Layout.mainIsBottom !== undefined ? !Layout.mainIsBottom : Cfg.disp_main === 1)
        readonly property rect area: secondIsTouch ? Layout.secondRect : Layout.mainRect
        visible: hud.live && Pad.stylusVisible === true && area.width > 0
        readonly property var at: { Layout.mainRect; Layout.secondRect; Layout.rotation; return typeof Layout.touchToWindow === "function" ? Layout.touchToWindow(Pad.stylusX || 0, Pad.stylusY || 0) : null }
        x: at ? at.x : area.x + ((Pad.stylusX || 0) + 0.5) / 256 * area.width
        y: at ? at.y : area.y + ((Pad.stylusY || 0) + 0.5) / 192 * area.height
        Rectangle { x: -width / 2; y: -height / 2; width: 28; height: 28; radius: 14; color: Pad.stylusDown ? "#55ffffff" : "#1effffff"; border.width: 2; border.color: "white"; scale: Pad.stylusDown ? 0.72 : 1
            Behavior on scale { enabled: !Cfg.ui_reduce_motion; SpringAnimation { spring: 6; damping: 0.4 } }
            Rectangle { anchors.fill: parent; anchors.margins: -1; radius: 15; color: "transparent"; border.width: 1; border.color: "#80000000" } }
        Rectangle { x: -3; y: -3; width: 6; height: 6; radius: 3; color: Theme.accent; border.width: 1; border.color: "white" }
    }
}
