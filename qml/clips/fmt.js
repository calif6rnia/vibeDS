.pragma library
// The DS refresh rate: 33513982 / (355 * 263 * 6)
var FPS = 59.8261
function clock(sec) {
    if (!isFinite(sec) || sec < 0) sec = 0
    var cs = Math.round(sec * 100), m = Math.floor(cs / 6000), s = Math.floor(cs / 100) % 60, c = cs % 100
    return m + ":" + (s < 10 ? "0" : "") + s + "." + (c < 10 ? "0" : "") + c
}
function short(sec) {
    if (!isFinite(sec) || sec < 0) sec = 0
    var t = Math.floor(sec), m = Math.floor(t / 60), s = t % 60
    return m + ":" + (s < 10 ? "0" : "") + s
}
function frameTime(f) { return clock(f / FPS) }
function toMs(t) {
    if (t === undefined || t === null || t === "") return NaN
    if (typeof t === "number") return t < 1e11 ? t * 1000 : t
    if (t.getTime) return t.getTime()
    var p = Date.parse(t)
    return p
}
function ago(t, now) {
    var ms = toMs(t)
    if (isNaN(ms)) return t ? String(t) : ""
    var d = Math.max(0, (now - ms) / 1000)
    if (d < 45) return "Just now"
    if (d < 3600) { var m = Math.max(1, Math.round(d / 60)); return m + " min ago" }
    if (d < 86400) { var h = Math.round(d / 3600); return h + (h === 1 ? " hour ago" : " hours ago") }
    if (d < 86400 * 2) return "Yesterday"
    if (d < 86400 * 7) return Math.floor(d / 86400) + " days ago"
    return new Date(ms).toLocaleDateString(Qt.locale(), "d MMM yyyy")
}
function plural(n, one, many) { return n + " " + (n === 1 ? one : many) }
function fileName(u) { var s = String(u); return decodeURIComponent(s.substring(Math.max(s.lastIndexOf("/"), s.lastIndexOf("\\")) + 1)) }
