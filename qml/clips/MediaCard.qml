import QtQuick
import QtQuick.Effects
import "../components"

// Large thumbnail card used by the state library and the clip library.
Item {
    id: card
    property url image
    property string title
    property string detail
    property string badge            // shown on the picture (duration, "Different game")
    property string note             // small line under the detail, e.g. why a state cannot be loaded
    property bool dimmed: false
    property bool selected: false
    property string placeholderIcon: "image"
    default property alias overlay: overlayBox.data
    signal clicked()
    signal activated()
    signal menuRequested()
    signal removeRequested()
    signal renameRequested()

    implicitHeight: frame.height + label.height + 26
    activeFocusOnTab: true
    property bool navigable: enabled && visible
    property real focusRadius: 18
    function navAccept() { card.activated() }
    Accessible.role: Accessible.Button
    Accessible.name: title + ", " + detail
    Accessible.onPressAction: card.clicked()
    scale: tap.pressed ? 0.975 : 1
    Behavior on scale { enabled: !Cfg.ui_reduce_motion; SpringAnimation { spring: 5; damping: 0.42; epsilon: 0.001 } }

    Keys.onReturnPressed: card.activated()
    Keys.onEnterPressed: card.activated()
    Keys.onSpacePressed: card.clicked()
    Keys.onDeletePressed: card.removeRequested()
    Keys.onPressed: (e) => { if (e.key === Qt.Key_F2) { card.renameRequested(); e.accepted = true } }
    onActiveFocusChanged: if (activeFocus) card.clicked()

    Rectangle {
        anchors.fill: parent
        radius: 18
        color: card.selected ? Theme.accentSoft : (hover.hovered ? Theme.cardHover : Theme.card)
        border.width: card.selected ? 2 : 1
        border.color: card.selected ? Theme.accent : Theme.line
        Behavior on color { ColorAnimation { duration: 140 } }
        Behavior on border.color { ColorAnimation { duration: 140 } }
    }
    HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
    TapHandler { id: tap; onTapped: { Nav.showFocus = false; card.forceActiveFocus(Qt.MouseFocusReason); card.clicked() } onDoubleTapped: card.activated() }
    TapHandler { acceptedButtons: Qt.RightButton; onTapped: { card.clicked(); card.menuRequested() } }

    Item {
        id: frame
        x: 8; y: 8
        width: parent.width - 16
        height: Math.round(width * 9 / 16)
        Rectangle { anchors.fill: parent; radius: 12; color: Theme.fill }
        Image {
            id: img
            anchors.fill: parent
            source: card.image
            sourceSize.width: 720
            fillMode: Image.PreserveAspectCrop
            // State pictures hold both screens stacked: show the one that is the main screen
            verticalAlignment: implicitHeight > implicitWidth ? (Cfg.disp_main === 1 ? Image.AlignTop : Image.AlignBottom) : Image.AlignVCenter
            asynchronous: true
            smooth: true
            visible: false
        }
        Rectangle { id: mask; anchors.fill: parent; radius: 12; visible: false; layer.enabled: true; antialiasing: true }
        MultiEffect {
            anchors.fill: parent
            source: img
            visible: img.status === Image.Ready
            maskEnabled: true
            maskSource: mask
            maskThresholdMin: 0.5
            maskSpreadAtMin: 1.0
            saturation: card.dimmed ? -0.85 : 0
            opacity: card.dimmed ? 0.55 : 1
        }
        Icon { anchors.centerIn: parent; name: card.placeholderIcon; size: 28; color: Theme.ink3; visible: img.status !== Image.Ready }
        Rectangle {
            visible: card.badge !== ""
            anchors { right: parent.right; bottom: parent.bottom; margins: 8 }
            width: badgeText.implicitWidth + 16; height: 22; radius: 11
            color: "#b010131a"
            Text { id: badgeText; anchors.centerIn: parent; text: card.badge; color: "white"; font.family: Theme.fontText; font.pixelSize: 12; font.weight: Font.Medium; font.features: ({ "tnum": 1 }) }
        }
        Item { id: overlayBox; anchors.fill: parent; anchors.margins: 8 }
    }
    Column {
        id: label
        anchors { left: parent.left; right: parent.right; top: frame.bottom; leftMargin: 14; rightMargin: 14; topMargin: 8 }
        spacing: 1
        Text { width: parent.width; text: card.title; color: Theme.ink; elide: Text.ElideRight; font.family: Theme.fontText; font.pixelSize: 14; font.weight: Font.DemiBold; textFormat: Text.PlainText }
        Text { width: parent.width; text: card.detail; color: Theme.ink2; elide: Text.ElideRight; font.family: Theme.fontText; font.pixelSize: 12; textFormat: Text.PlainText }
        Text { width: parent.width; visible: card.note !== ""; text: card.note; color: Theme.danger; elide: Text.ElideRight; font.family: Theme.fontText; font.pixelSize: 12; textFormat: Text.PlainText }
    }
}
