import QtQuick
// D14: drives one page with controller presses only (TestPad) and records what each control did.
Item {
    id: p; objectName: "d14"; width: 1; height: 1
    property bool busy: false
    property string text: ""
    property int stops: 0
    property int sliders: 0
    property int toggles: 0
    property int segs: 0
    property int bad: 0
    property var seq: []
    property var ring: null
    property var nav: null
    property var last: null
    property int remain: 0
    property bool onTabs: false
    property var seen: []
    property int rights: 0
    property bool again: false
    readonly property var bits: ({ a: 1, b: 2, up: 2048, down: 4096, left: 8192, right: 16384 })
    function say(s) { text += s + "; " }
    function fail(s) { bad++; say("BAD " + s) }
    function name(c) { return c.objectName || String(c).split("(")[0] + ":" + (c.text || "") }
    function val(c) { return c.options !== undefined ? c.value : c.checked !== undefined && typeof c.toggled === "function" ? c.checked : c.value }
    function kind(c) { return c.options !== undefined && typeof c.picked === "function" ? "seg" : typeof c.toggled === "function" ? "switch" : c.step !== undefined && c.from !== undefined ? "slider" : "other" }
    function press(k, then) { TestPad.set({ "buttons": bits[k] }); up.start(); next = then }
    property var next: null
    Timer { id: up; interval: 90; onTriggered: { TestPad.set({ "buttons": 0 }); settle.start() } }
    Timer { id: settle; interval: 110; onTriggered: { var n = p.next; p.next = null; if (n) n() } }
    function dig(i, n) { if (i.objectName === n) return i; for (var k = 0; k < i.children.length; ++k) { var r = dig(i.children[k], n); if (r) return r } return null }
    function start(max) { ring = dig(root.contentItem, "focus_ring"); text = root.tabs[root.tabIndex].id + ": "; stops = sliders = toggles = segs = bad = 0; seen = []; remain = max; rights = 0; busy = true; last = null; press("down", visit) }
    // the ring has to surround the focused control, and the control has to be inside the window
    function ringOk(c) {
        var h = ring.children[0], a = h.mapToItem(null, 0, 0), b = c.mapToItem(null, 0, 0)
        if (!nav.showFocus || ring.opacity < 0.9) { fail("no ring on " + name(c)); return }
        if (Math.abs(a.x + 4 - b.x) > 1.5 || Math.abs(a.y + 4 - b.y) > 1.5 || Math.abs(h.width - 8 - c.width) > 1.5 || Math.abs(h.height - 8 - c.height) > 1.5) fail("ring off " + name(c) + " by " + (a.x + 4 - b.x).toFixed(1) + "," + (a.y + 4 - b.y).toFixed(1))
        if (b.x < 0 || b.y < 0 || b.x + c.width > root.width + 1 || b.y + Math.min(c.height, 60) > root.height + 1) fail("outside " + name(c))
    }
    function visit() {
        var c = nav.current()
        if (!c) { fail("nothing focused"); busy = false; return }
        ringOk(c)
        if (seen.indexOf(c) >= 0) {           // the bottom of this column: once over to the other one
            if (c === last && !again) { again = true; press("down", visit); return }
            if (c === last && rights < 1) { rights++; last = null; press("right", visit); return }
            done(); return }
        seen.push(c); last = c; stops++; again = false
        var k = kind(c), v0 = val(c), n = name(c)
        if (n === "tabs") { remain--; press("down", visit); return }
        if (k === "slider") {
            var up1 = c.value + c.step <= c.to + 1e-6
            press(up1 ? "right" : "left", function () { var v1 = val(c); if (up1 ? !(v1 > v0) : !(v1 < v0)) fail(n + " " + v0 + " > " + v1)
                press(up1 ? "left" : "right", function () { if (Math.abs(val(c) - v0) > c.step * 0.6) fail(n + " not back " + v0 + " > " + val(c)); sliders++; say(n + " " + v0 + ">" + v1); go() }) })
        } else if (k === "switch") press("a", function () { var v1 = val(c); if (v1 === v0) fail(n + " did not toggle"); press("a", function () { if (val(c) !== v0) fail(n + " did not toggle back"); toggles++; say(n + " " + v0 + ">" + v1); go() }) })
        else if (k === "seg" && c.options.length > 1) { var i = c.index, steps = c.options.length
            var turn = function () { steps--; if (steps > 0) press("a", turn); else { if (val(c) !== v0) fail(n + " not back " + v0 + " > " + val(c)); segs++; say(n + " " + v0 + " x" + c.options.length); go() } }
            press("a", function () { if (val(c) === v0) fail(n + " did not change"); turn() })
        } else { say(n); go() }
    }
    function go() { if (--remain <= 0) done(); else press("down", visit) }
    function done() { say("stops=" + stops + " sliders=" + sliders + " switches=" + toggles + " segments=" + segs + " bad=" + bad); busy = false }
}
