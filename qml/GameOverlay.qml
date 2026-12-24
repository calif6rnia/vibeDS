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

    HoverHandler {
        id: move
        enabled: hud.live
        property point last: Qt.point(-1, -1)
        onPointChanged: {
            var p = point.position
            if (Math.abs(p.x - last.x) + Math.abs(p.y - last.y) > 3) { var first = last.x < 0; last = p; if (!first) { hud.awake = true; idle.restart() } }
        }
        onHoveredChanged: if (!hovered) { idle.restart() }
    }
    Timer { id: idle; interval: 2200; onTriggered: hud.awake = false }

    // Toolbar
    Item {
        id: bar
        width: tools.implicitWidth + 16; height: tools.implicitHeight + 14
        anchors.horizontalCenter: parent.horizontalCenter
        y: hud.barShown ? 14 : -height * 0.5
        opacity: hud.barShown ? 1 : 0
        visible: opacity > 0.01
        enabled: hud.barShown
        Behavior on y { enabled: !Cfg.ui_reduce_motion; SpringAnimation { spring: 4; damping: 0.42; epsilon: 0.2 } }
        Behavior on opacity { NumberAnimation { duration: 170 } }
        HoverHandler { id: barHover }
        Glass { anchors.fill: parent; radius: height / 2; tintStrength: 0.76; depth: 0.9 }
        MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons }
        Row {
            id: tools
            anchors.centerIn: parent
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

    // Badges, bottom left
    Row {
        anchors { left: parent.left; bottom: parent.bottom; margins: 14 }
        spacing: 8
        visible: !App.menuOpen && !Replay.active
        component Badge: Rectangle { property alias text: bt.text; property bool dot: false; height: 28; radius: 14; width: br.implicitWidth + 22; color: "#a8101319"; border.width: 1; border.color: "#24ffffff"
            Row { id: br; anchors.centerIn: parent; spacing: 7
                Rectangle { visible: parent.parent.dot; width: 9; height: 9; radius: 4.5; color: "#ff453a"; anchors.verticalCenter: parent.verticalCenter
                    SequentialAnimation on opacity { running: Replay.recording && !Cfg.ui_reduce_motion; loops: Animation.Infinite; NumberAnimation { to: 0.35; duration: 700; easing.type: Easing.InOutSine } NumberAnimation { to: 1; duration: 700; easing.type: Easing.InOutSine } } }
                Text { id: bt; color: "white"; font.family: Theme.fontText; font.pixelSize: 13; font.weight: Font.Medium; font.features: ({ "tnum": 1 }) } } }
        Badge { visible: Replay.recording; dot: true; text: Fmt.short(Replay.recordSeconds) }
        Badge { visible: Cfg.disp_show_fps; text: Session.fps.toFixed(0) + " fps" }
        Badge { visible: Session.fastForward; text: Session.speed.toFixed(1) + "× speed" }
    }

    // Pause state
    Item {
        anchors.centerIn: parent
        width: pr.implicitWidth + 44; height: 56
        readonly property bool on: Session.state === "paused" && hud.live
        opacity: on ? 1 : 0; visible: opacity > 0.01; scale: on ? 1 : 0.92
        Behavior on opacity { NumberAnimation { duration: 150 } }
        Behavior on scale { enabled: !Cfg.ui_reduce_motion; SpringAnimation { spring: 4.5; damping: 0.42; epsilon: 0.001 } }
        Glass { anchors.fill: parent; radius: 28; tintStrength: 0.78 }
        Row { id: pr; anchors.centerIn: parent; spacing: 10
            Icon { name: "pause"; size: 20; color: Theme.ink; anchors.verticalCenter: parent.verticalCenter }
            Text { text: "Paused"; color: Theme.ink; font.family: Theme.fontText; font.pixelSize: 17; font.weight: Font.DemiBold; anchors.verticalCenter: parent.verticalCenter } }
        TapHandler { onTapped: Session.setPaused(false) }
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
