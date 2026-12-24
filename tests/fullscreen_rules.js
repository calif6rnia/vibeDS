// node duolume/tests/fullscreen_rules.js : checks qml/fullscreen.js against a model of a Windows window, over every order of 7 events.
const fs = require("fs"), path = require("path")
const F = new Function(fs.readFileSync(path.join(__dirname, "../qml/fullscreen.js"), "utf8").replace(".pragma library", "") + "; return {request, setting, escape, Windowed, Minimized, Maximized, Full}")()
let bad = 0, runs = 0; const fail = (m, h) => { if (bad++ < 5) console.log("FAIL", m, h.join(" ")) }
// events: K = F11/Alt+Enter/button, M = maximize or restore button (windowed only), O = Windows takes the window out of full screen, I = the deferred second step runs, S = the settle timer runs
function run(order, start) {
    let w = start, base = start, set = false, st = { restore: F.Windowed, pending: false }; const h = [start]
    const later = () => { if (st.pending) { st.pending = false; w = F.Maximized } }
    const apply = () => { const r = F.request(st, set, w); if (r.show.some(x => x === F.Maximized) && r.show[0] !== F.Windowed) fail("maximized in one step", h); st = { restore: r.restore, pending: r.show.length > 1 }; if (r.show.length) w = r.show[0] }
    const settle = () => { if (!st.pending) { const n = F.setting(set, w); if (n !== set) { set = n; apply() } } }
    for (const e of order) { h.push(e)
        if (e === "K") { if (set && w !== F.Full) { later(); settle() } set = !set; apply() }
        else if (e === "M") { later(); if (!set) { w = w === F.Maximized ? F.Windowed : F.Maximized; base = w } }
        else if (e === "O") { if (w === F.Full) { w = F.Windowed; base = w; settle(); if (set) fail("setting still on after Windows left full screen", h) } }
        else if (e === "I") later()
        else if (e === "S") { later(); settle() }
        if (set && w !== F.Full) fail("setting on, window not full", h)
        if (!set && w === F.Full) fail("setting off, window full", h) }
    later(); settle(); if (set) { set = false; apply(); later() }
    if (w !== base) fail("came back to " + w + " instead of " + base, h); runs++
}
const ev = "KMOIS"; (function all(o) { if (o.length === 7) { run(o, F.Windowed); run(o, F.Maximized); return } for (const e of ev) all(o + e) })("")
const eq = (a, b, m) => { if (JSON.stringify(a) !== JSON.stringify(b)) { bad++; console.log("FAIL", m, a, b) } }
eq(F.request({ restore: 4, pending: false }, false, F.Minimized).show, [2, 4], "off while minimized")
eq(F.setting(true, F.Minimized), true, "a minimized full screen window keeps the setting"); eq(F.setting(true, F.Full), true, "full stays")
eq([F.escape({ closable: true, inGame: true, full: true }), F.escape({ inGame: true, full: true }), F.escape({ full: true }), F.escape({})], ["back", "menu", "leave", "menu"], "Esc")
console.log(bad ? "FAIL " + bad : "PASS " + runs + " event orders"); process.exit(bad ? 1 : 0)
