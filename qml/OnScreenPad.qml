import QtQuick
import "components"

// On-screen DS buttons. Uses the reserved strip in portrait, floats over the picture otherwise. Multi-touch capable.
Item {
    id: root
    signal menu()
    readonly property rect pr: Layout.padRect && Layout.padRect.width > 0 ? Layout.padRect : (height > width ? Qt.rect(0, height * 0.62, width, height * 0.38) : Qt.rect(0, 0, width, height))
    readonly property bool strip: Layout.padReserved === true || height > width
    readonly property real u: Math.max(34, Math.min(66, Math.min(pr.width / 9.2, pr.height / (strip ? 5.4 : 7))))
    function press(a, d) { if (typeof Pad.press === "function") Pad.press(a, d) }
    component Key: Item {
        id: k
        property string act; property string label; property string icon; property real rad: height / 2
        readonly property bool down: tp.count > 0 || ma.pressed
        onDownChanged: root.press(act, down)
        Component.onDestruction: if (down) root.press(act, false)
        scale: down ? 0.93 : 1
        Behavior on scale { enabled: !Theme.reduce; SpringAnimation { spring: 6; damping: 0.35; epsilon: 0.001 } }
        Glass { anchors.fill: parent; radius: k.rad; depth: 0.35; tintStrength: k.down ? 0.72 : root.strip ? 0.62 : 0.28; tint: k.down ? Theme.accent : Theme.glassTint; shadow: 0.7; pressed: k.down ? 1 : 0; lens: 16 }
        Txt { anchors.centerIn: parent; text: k.label; role: "label"; font.pixelSize: k.label.length > 1 && k.act !== "L" ? 13 : Math.round(root.u * 0.36); color: k.down ? Theme.accentInk : Theme.ink }
        Icon { anchors.centerIn: parent; name: k.icon; size: root.u * 0.5; color: k.down ? Theme.accentInk : Theme.ink; visible: k.icon !== "" }
        MultiPointTouchArea { id: tp; property int count: 0; anchors.fill: parent; mouseEnabled: false; onPressed: count = 1; onReleased: function (p) { count = touchPoints.length > p.length ? 1 : 0 } onCanceled: count = 0; touchPoints: [TouchPoint {}] }
        MouseArea { id: ma; anchors.fill: parent }
    }
    Item {
        x: root.pr.x; y: root.pr.y; width: root.pr.width; height: root.pr.height
        readonly property real cy: root.strip ? height * 0.50 : height * 0.60
        Key { act: "L"; label: "L"; x: 14; y: root.strip ? 12 : parent.height * 0.38; width: root.u * 1.9; height: root.u * 0.8 }
        Key { act: "R"; label: "R"; x: parent.width - width - 14; y: root.strip ? 12 : parent.height * 0.38; width: root.u * 1.9; height: root.u * 0.8 }
        Item { id: dpad; width: root.u * 3; height: width; x: 14; y: parent.cy - height / 2
            Key { act: "Up"; icon: "up"; x: root.u; width: root.u; height: root.u; rad: root.u * 0.28 }
            Key { act: "Down"; icon: "down"; x: root.u; y: root.u * 2; width: root.u; height: root.u; rad: root.u * 0.28 }
            Key { act: "Left"; icon: "left"; y: root.u; width: root.u; height: root.u; rad: root.u * 0.28 }
            Key { act: "Right"; icon: "right"; x: root.u * 2; y: root.u; width: root.u; height: root.u; rad: root.u * 0.28 } }
        Item { width: root.u * 3; height: width; x: parent.width - width - 14; y: parent.cy - height / 2
            Key { act: "X"; label: "X"; x: root.u; width: root.u; height: root.u }
            Key { act: "B"; label: "B"; x: root.u; y: root.u * 2; width: root.u; height: root.u }
            Key { act: "Y"; label: "Y"; y: root.u; width: root.u; height: root.u }
            Key { act: "A"; label: "A"; x: root.u * 2; y: root.u; width: root.u; height: root.u } }
        Row { spacing: 10; anchors.horizontalCenter: parent.horizontalCenter; y: parent.height - 48
            Key { act: "Select"; label: "Select"; width: 78; height: 36 }
            Glass { width: 44; height: 36; radius: 18; depth: 0.35; tintStrength: 0.5; lens: 16; shadow: 0.7; IconButton { anchors.centerIn: parent; icon: "menu"; size: 34; objectName: "btn_menu"; onClicked: root.menu() } }
            Key { act: "Start"; label: "Start"; width: 78; height: 36 } }
    }
}
