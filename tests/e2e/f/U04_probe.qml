import QtQuick
import "../../../qml/components"
// Motion probe of U04: records one item's geometry every rendered frame and grabs pictures of it while it moves.
FrameAnimation {
    id: p
    property var item: null
    property var keys: []
    property var rows: []
    property var last: null
    property real t0: 0
    function find(i, f) { if (f(i)) return i; for (var k = 0; k < i.children.length; ++k) { var r = find(i.children[k], f); if (r) return r } return null }
    // The moving part inside a control is the first child that has one of these properties
    function part(name, prop) { var c = root.findItem(name); return c ? find(c, function (i) { return i !== c && i[prop] !== undefined }) : null }
    function begin(i, k) { stop(); item = i; keys = k; rows = []; t0 = Date.now(); if (!i) return false; sample(); start(); return true }
    function sample() { var r = [Date.now() - t0]; for (var k = 0; k < keys.length; ++k) r.push(Number(item[keys[k]])); rows.push(r) }
    onTriggered: { sample(); if (film) snap() }
    // Film mode: a picture of the item itself on every frame, saved as film_NAME_NN.png
    property string film: ""
    property Item subject: null
    property var shots: []
    function snap() { if (shots.length > 45) return; var n = shots.length, l = shots; l.push(null); subject.grabToImage(function (g) { l[n] = g }) }
    function record(name, control, i, k) { subject = root.findItem(control); shots = []; film = name; return begin(i, k) }
    function save(dir) { stop(); var n = 0; for (var k = 0; k < shots.length; ++k) if (shots[k] && shots[k].saveToFile(dir + "/film_" + film + "_" + (k < 10 ? "0" : "") + k + ".png")) ++n; film = ""; shots = []; return n }
    // The panel of the licence sheet, open or not
    function sheet() { var s = find(root.contentItem, function (i) { return i.sheetWidth === 680 && i.title !== "GBA slot" }); return s ? s.children[1] : null }
    // moves = frames with a value strictly between start and end or past it; over = largest distance past the end; settle = ms until it stays within 0.5 % of the end
    function result() {
        stop(); var o = {}
        for (var c = 0; c < keys.length; ++c) {
            var f = rows[0][c + 1], l = rows[rows.length - 1][c + 1], d = l - f, moves = 0, over = 0, settle = 0, back = 0
            for (var j = 0; j < rows.length; ++j) { var q = d ? (rows[j][c + 1] - l) / d : 0
                if (d && Math.abs(q) > 0.0005 && Math.abs(q + 1) > 0.0005) ++moves
                over = Math.max(over, q); if (Math.abs(q) > 0.005) settle = rows[j][0] }
            o[keys[c]] = { from: +f.toFixed(3), to: +l.toFixed(3), moves: moves, over: +over.toFixed(4), settle: settle }
        }
        o.frames = rows.length
        return o
    }
    function csv() { return rows.map(function (r) { return r.map(function (v) { return +v.toFixed(3) }).join(",") }).join(" ") }
}
