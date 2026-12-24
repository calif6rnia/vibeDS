import QtQuick
import "components"

// Header, tabs and page area. Full: floats over the blurred game. Overlay: a side panel beside the live game.
Item {
    id: root
    property var shell
    property bool open: false
    property alias body: bodyItem
    readonly property bool side: shell.overlay
    readonly property bool tall: width < height
    // The side panel opens on the side away from the second screen, so changes to either screen stay in view.
    property bool dockLeft: false
    function pickSide() { if (side && open) dockLeft = Layout.hasSecond === true && Layout.dual !== true && Layout.secondRect.x + Layout.secondRect.width / 2 > width / 2 }
    readonly property bool second: Layout.hasSecond === true
    onSecondChanged: if (second) Qt.callLater(pickSide)      // turned on from this panel: step aside so it can be seen
    onSideChanged: pickSide()
    onOpenChanged: pickSide()
    readonly property real m: width < 760 ? 10 : 22
    readonly property var info: shell.gameInfo || ({})
    visible: open || opacity > 0.01
    enabled: open
    opacity: open ? 1 : 0
    Behavior on opacity { NumberAnimation { duration: 170 * Theme.motion; easing.type: Easing.OutCubic } }

    Item {
        id: frame
        readonly property real fw: root.side ? (root.tall ? root.width - root.m * 2 : Math.min(420, root.width - 20)) : Math.min(root.width - root.m * 2, 1320)
        width: fw
        height: root.side && root.tall ? root.height * 0.52 : root.height - root.m * 2
        x: root.side ? (root.dockLeft && !root.tall ? root.m : root.width - width - root.m) : (root.width - width) / 2
        y: (root.side && root.tall ? root.height - height - root.m : root.m) + (root.open ? 0 : 18 * Theme.motion)
        Behavior on x { enabled: !Theme.reduce && root.open; SpringAnimation { spring: 3; damping: 0.42; epsilon: 0.3 } }
        Behavior on y { enabled: !Theme.reduce; SpringAnimation { spring: 3.4; damping: 0.42; epsilon: 0.2 } }
        MouseArea { anchors.fill: parent; hoverEnabled: true; visible: Ui.inGame; onClicked: Nav.showFocus = false; onWheel: function (w) { w.accepted = true } }

        Glass {
            id: header
            width: parent.width; height: root.side ? 54 : (root.shell.compact ? 60 : 68); radius: height / 2
            clear: true; depth: 0.6; tintStrength: Ui.inGame ? 0.62 : 0.46
            Item {
                id: badge; anchors { left: parent.left; leftMargin: 11; verticalCenter: parent.verticalCenter } width: header.height - 22; height: width
                Rectangle { anchors.fill: parent; radius: width / 2; color: Ui.inGame ? "#ffffff" : "transparent"; visible: Ui.inGame }
                Image { id: gi; anchors.centerIn: parent; width: Math.min(32, parent.width - 10); height: width; visible: Ui.inGame && status === Image.Ready; source: Ui.inGame ? (Session.icon || "") : ""; smooth: false; fillMode: Image.PreserveAspectFit }
                Logo { anchors.centerIn: parent; size: parent.width - 6; visible: !gi.visible }
            }
            Column {
                anchors { left: badge.right; leftMargin: 11; right: right.left; rightMargin: 10; verticalCenter: parent.verticalCenter }
                Txt { width: parent.width; role: root.side ? "heading" : "title"; font.pixelSize: root.side ? 15 : (root.shell.compact ? 17 : 20); text: Ui.inGame ? (Session.title || "Game") : "Duolume" }
                Txt { width: parent.width; role: "caption"; tone: "2"; visible: text !== "" && !root.side
                    text: Ui.inGame ? [root.info.publisher || Session.subtitle || "", Session.state === "paused" && !root.shell.menuPaused ? "Paused" : ""].filter(function (s) { return s }).join("  \u00b7  ") : "Two screens, one light" }
            }
            Row {
                id: right; spacing: 6; anchors { right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter }
                Row { spacing: 6; anchors.verticalCenter: parent.verticalCenter; visible: Ui.inGame && !root.side && header.width > 780
                    Chip { visible: text !== ""; text: root.info.region || "" }
                    Chip { visible: root.info.revision !== undefined && root.info.homebrew !== true; text: "Rev " + (root.info.revision || 0) }
                    Chip { objectName: "chip_size"; visible: text !== ""; text: Ui.sizeText(root.info.sizeMB) }
                    Chip { objectName: "chip_code"; visible: text !== ""; text: Ui.codeText(Session.gameCode) }
                    Item { width: 4; height: 1 } }
                IconButton { visible: Ui.inGame; readonly property bool held: Session.state === "paused" && !root.shell.menuPaused; icon: held ? "play" : "pause"; checked: held; tip: held ? "Resume emulation" : "Pause emulation"; objectName: "btn_pause"; onClicked: root.shell.userPause() }
                IconButton { visible: Ui.inGame; icon: root.side ? "expand" : "overlay"; objectName: "btn_overlay"; tip: root.side ? "Full menu" : "Change settings while watching the game"; onClicked: root.shell.setOverlay(!Ui.overlay) }
                IconButton { visible: Ui.inGame; icon: "close"; objectName: "btn_close_menu"; tip: "Back to the game"; onClicked: root.shell.closeMenu() }
                IconButton { visible: !Ui.inGame && root.shell.tabIndex !== 0; icon: "plus"; objectName: "btn_add"; tip: "Add a game"; onClicked: root.shell.importRom() }
            }
        }
        TabStrip {
            id: tabs; objectName: "tabs"
            anchors { top: header.bottom; topMargin: 10; horizontalCenter: parent.horizontalCenter }
            height: root.side ? 44 : 48
            tabs: root.shell.tabs; index: root.shell.tabIndex; maxWidth: frame.width
            onPicked: function (i) { root.shell.tabIndex = i }
        }
        Glass {
            id: panel
            anchors { top: tabs.bottom; topMargin: 10; left: parent.left; right: parent.right; bottom: parent.bottom }
            clear: true; radius: Theme.rWin; depth: 1; tintStrength: Ui.inGame ? 0.80 : 0.62; lens: 34
            Item {
                id: bodyItem
                anchors.fill: parent; anchors.margins: root.side || root.shell.compact ? 14 : 22
                anchors.bottomMargin: 10
                Repeater {
                    model: root.shell.tabs
                    Loader {
                        id: ld
                        required property var modelData
                        required property int index
                        readonly property bool cur: root.shell.tabIndex === index
                        property bool visited: false
                        onCurChanged: if (cur) visited = true
                        Component.onCompleted: if (cur) visited = true
                        width: bodyItem.width; height: bodyItem.height
                        active: visited; asynchronous: false
                        source: "pages/" + modelData.page + ".qml"
                        objectName: "page_" + modelData.id
                        opacity: cur ? 1 : 0; visible: cur || opacity > 0.01; enabled: cur
                        y: cur ? 0 : 10 * Theme.motion
                        Behavior on opacity { NumberAnimation { duration: ld.cur ? 180 * Theme.motion : 0 } }
                        Behavior on y { enabled: ld.cur && !Theme.reduce; NumberAnimation { duration: 220; easing.type: Easing.OutCubic } }
                    }
                }
            }
        }
    }
    Connections { target: root.shell; function onTabIndexChanged() { Qt.callLater(function () { if (Nav.showFocus && root.open && Nav.current() !== tabs) Nav.focusFirst(bodyItem) }) } }
}
