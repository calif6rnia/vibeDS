import QtQuick
import "../components"

PageSplit {
    id: page
    sideWidth: Math.min(400, width * 0.4)
    readonly property var groups: { var g = [], b = Pad.bindings || []; for (var i = 0; i < b.length; ++i) { var n = b[i].group || "Buttons", f = null; for (var k = 0; k < g.length; ++k) if (g[k].name === n) f = g[k]; if (!f) { f = { name: n, items: [] }; g.push(f) } f.items.push(b[i]) } return g }
    property string lit: ""
    Connections { target: Pad; ignoreUnknownSignals: true
        function onNavigate(d) { page.flash(d) } function onAccept() { page.flash("a") } function onBack() { page.flash("b") } function onTab(d) { page.flash(d < 0 ? "l" : "r") }
        function onBindingSwapped(a, o, c) { var b = Pad.bindings.find(function (x) { return x.action === o }); Ui.toast("Swapped with " + (b ? b.label : o)) } }
    function flash(a) { lit = a; litT.restart() }
    Timer { id: litT; interval: 220; onTriggered: page.lit = "" }

    component Btn: Rectangle { property string a; property string t: ""; property real cx; property real cy; property real s: 9; readonly property real u: parent.u; readonly property bool on: page.lit === a
        width: s * u; height: width; radius: width / 2; x: cx * u - width / 2; y: cy * u - height / 2; color: on ? Theme.accent : Theme.fillHover; scale: on ? 1.15 : 1
        Behavior on scale { enabled: !Theme.reduce; SpringAnimation { spring: 6; damping: 0.3; epsilon: 0.01 } }
        Txt { anchors.centerIn: parent; text: parent.t; role: "caption"; font.pixelSize: Math.max(9, parent.height * 0.42); font.weight: Font.DemiBold; color: parent.on ? Theme.accentInk : Theme.ink } }
    component Shoulder: Rectangle { property string a; property string t; readonly property real u: parent.u; y: 2 * u; width: 20 * u; height: 6 * u; radius: height / 2; color: page.lit === a ? Theme.accent : Theme.fillHover
        Txt { anchors.centerIn: parent; text: parent.t; role: "caption"; font.pixelSize: 10; font.weight: Font.DemiBold; color: page.lit === parent.a ? Theme.accentInk : Theme.ink } }

    side: Component { Card { title: Pad.connected ? (Pad.name || "Controller") : "No controller connected"; subtitle: Pad.connected ? "Press a button to see it here" : "Connect one at any time. The keyboard always works."
        gap: 12
        Item {
            id: dg
            width: Math.min(parent.width, 360); height: 54 * u; opacity: Pad.connected ? 1 : 0.55
            anchors.horizontalCenter: parent.horizontalCenter
            readonly property real u: width / 100
            Rectangle { x: 6 * dg.u; y: 9 * dg.u; width: 88 * dg.u; height: 43 * dg.u; radius: 21 * dg.u; color: Theme.fill; border.width: 1; border.color: Theme.line }
            Shoulder { a: "l"; t: "L"; x: 14 * u }
            Shoulder { a: "r"; t: "R"; x: 66 * u }
            Btn { a: "up"; cx: 25; cy: 20 }
            Btn { a: "down"; cx: 25; cy: 36 }
            Btn { a: "left"; cx: 17; cy: 28 }
            Btn { a: "right"; cx: 33; cy: 28 }
            Btn { a: "x"; t: "X"; cx: 75; cy: 20 }
            Btn { a: "b"; t: "B"; cx: 75; cy: 36 }
            Btn { a: "y"; t: "Y"; cx: 67; cy: 28 }
            Btn { a: "a"; t: "A"; cx: 83; cy: 28 }
            Btn { a: "ls"; cx: 42; cy: 41; s: 12 }
            Btn { a: "rs"; cx: 58; cy: 41; s: 12 }
            Btn { a: "select"; cx: 45; cy: 21; s: 5 }
            Btn { a: "start"; cx: 55; cy: 21; s: 5 }
        }
        Txt { width: parent.width; wrapMode: Text.WordWrap; role: "caption"; tone: "2"; lineHeight: 1.2; text: "The right stick aims the stylus and the right trigger holds it down. Click the left stick to enlarge the second screen. The left mouse button is the stylus; the other mouse buttons can be bound like keys." }
        GlassButton { objectName: "btn_reset_bindings"; icon: "reset"; text: "Restore default controls"; onClicked: { Pad.resetBindings(); Ui.toast("Default controls restored") } }
    } }
    Card {
        title: "Sticks and touch"
        SwitchRow { objectName: "set_lstick"; key: "in_leftstick_touch"; title: "Left stick steers by touch"; desc: "For games that move with the stylus" }
        SwitchRow { key: "in_rightstick_stylus"; title: "Right stick aims the stylus" }
        SliderRow { key: "in_stylus_speed"; title: "Stylus speed"; from: 0.25; to: 3; step: 0.05; suffix: "\u00d7"; reason: Cfg.in_rightstick_stylus ? "" : "Turn on stylus aiming first" }
        SliderRow { key: "in_deadzone"; title: "Dead zone"; desc: "Ignores small stick movement"; from: 0; to: 0.5; step: 0.01; format: function (v) { return Math.round(v * 100) + "%" } }
        SwitchRow { key: "in_rumble"; title: "Rumble" }
    }
    Repeater {
        model: page.groups
        Card {
            id: grp; required property var modelData; title: modelData.name
            headerRight: [ Txt { text: "Key or mouse"; role: "caption"; tone: "3"; width: Ui.overlay ? 92 : 128; horizontalAlignment: Text.AlignHCenter }, Txt { text: "Controller"; role: "caption"; tone: "3"; width: Ui.overlay ? 92 : 128; horizontalAlignment: Text.AlignHCenter } ]
            Repeater { model: grp.modelData.items
                SettingRow { id: br; required property var modelData; title: modelData.label; desc: modelData.conflict ? "Also used by another action" : ""
                    Row { spacing: 8
                        Bind { action: br.modelData.action; device: "key"; label: br.modelData.key || "" }
                        Bind { action: br.modelData.action; device: "pad"; label: br.modelData.pad || "" } } } }
        }
    }
    Item { width: 1; height: 8 }
    component Bind: GlassButton {
        property string action; property string device; property string label
        readonly property bool cap: Pad.capturing === true && Pad.captureAction === action && Pad.captureDevice === device
        objectName: "bind_" + device + "_" + action
        width: Ui.overlay ? 92 : 128; kind: cap ? "primary" : "normal"
        text: cap ? (device === "key" ? "Press a key" : "Press a button") : (label || "Not set")
        tip: device === "key" ? "Key or mouse button" : "Controller"
        enabled: device === "key" || Pad.connected === true
        onClicked: { if (cap) Pad.cancelCapture(); else Pad.beginCapture(action, device) }
    }
}
