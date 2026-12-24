pragma Singleton
import QtQuick

// Spatial focus navigation shared by keyboard and controller.
QtObject {
    id: nav
    property Item root: null
    property Item primary: null         // where focus starts when nothing has it (the page area)
    property var modals: []
    property bool showFocus: false      // true after keyboard/controller use, false after pointer use
    readonly property Item scope: modals.length ? modals[modals.length - 1] : root

    function push(item) { var m = modals.slice(); if (m.indexOf(item) < 0) m.push(item); modals = m }
    function pop(item) { modals = modals.filter(function (x) { return x !== item }) }

    function collect(item, out) {
        if (!item || !item.visible || !item.enabled) return
        if (item.navigable === true) out.push(item)
        var c = item.children
        for (var i = 0; i < c.length; ++i) collect(c[i], out)
    }
    function current() {
        var w = scope ? scope.Window.window : null
        var f = w ? w.activeFocusItem : null
        while (f && f.navigable !== true) f = f.parent
        if (!f) return null
        var p = f; while (p && p !== scope) p = p.parent
        return p && f.visible && f.enabled ? f : null
    }
    function focus(item) {
        if (!item) return
        item.forceActiveFocus(Qt.OtherFocusReason)
        var p = item.parent
        while (p) { if (typeof p.ensureVisible === "function") { p.ensureVisible(item) } p = p.parent }
    }
    function focusFirst(within) {
        if (!within && !modals.length && primary && focusFirst(primary)) return true
        var a = []; collect(within || scope, a)
        for (var i = 0; i < a.length; ++i) if (a[i].navPreferred === true) { focus(a[i]); return true }
        for (i = 0; i < a.length; ++i) if (a[i].navLow !== true) { focus(a[i]); return true }
        if (a.length) { focus(a[0]); return true }
        return false
    }
    function move(dir) {
        showFocus = true
        var cur = current()
        if (!cur) { focusFirst(); return }
        if (typeof cur.navAdjust === "function" && cur.navAdjust(dir)) return
        var a = []; collect(scope, a)
        var r = scope
        var c0 = cur.mapToItem(r, 0, 0), cw = cur.width, ch = cur.height
        var cx = c0.x + cw / 2, cy = c0.y + ch / 2
        var best = null, bestScore = 1e9
        // sideways: first look at the same height, then anywhere clearly on that side (the preview column)
        for (var pass = 0; pass < 2 && !best; ++pass) for (var i = 0; i < a.length; ++i) {
            var it = a[i]
            if (it === cur || (it.navLow === true && (dir === "down" || (dir === "up" && !modals.length)))) continue
            var p = it.mapToItem(r, 0, 0), w = it.width, h = it.height
            var main, cross
            if (dir === "left" || dir === "right") {
                main = dir === "right" ? p.x + w / 2 - cx : cx - (p.x + w / 2)
                var gapY = Math.max(0, Math.max(p.y - (c0.y + ch), c0.y - (p.y + h)))
                cross = gapY * 4 + Math.abs(p.y + h / 2 - cy) * 0.6
                if (pass === 0 && gapY > 40) continue
                if (dir === "right" ? p.x < c0.x + cw / 2 : p.x + w > c0.x + cw / 2) continue
            } else {
                main = dir === "down" ? p.y + h / 2 - cy : cy - (p.y + h / 2)
                var gapX = Math.max(0, Math.max(p.x - (c0.x + cw), c0.x - (p.x + w)))
                cross = gapX * 1.5 + Math.abs(p.x + w / 2 - cx) * 0.12
            }
            if (main < 4) continue
            var s = main + cross
            if (s < bestScore) { bestScore = s; best = it }
        }
        if (best) focus(best)
    }
    function accept() {
        showFocus = true
        var cur = current()
        if (!cur) { focusFirst(); return }
        if (typeof cur.navAccept === "function") cur.navAccept()
    }
    // returns true when a modal consumed the request
    function back() {
        if (modals.length) { var m = modals[modals.length - 1]; if (typeof m.navBack === "function") m.navBack(); return true }
        return false
    }
}
