import QtQuick
// Launch probe of E08 and P11: every progress message, plus stage, value and drawn bar on every rendered frame, and a picture of the loading page per stage.
FrameAnimation {
    id: p
    property Item view: null
    property Item bar: null
    property var msgs: []     // [ms, stage, progress] as the session announces them
    property var frames: []   // [ms, stage, progress, drawn bar 0..1, page opacity]
    property var pics: []     // [name, stage, progress, grab]
    property real t0: 0
    function find(i, f) { if (f(i)) return i; for (var k = 0; k < i.children.length; ++k) { var r = find(i.children[k], f); if (r) return r } return null }
    function begin() {
        view = find(root.contentItem, function (i) { return i.shown !== undefined && i.info !== undefined && i.color !== undefined }); if (!view) return false
        bar = find(view, function (i) { return i.indeterminate !== undefined && i.value !== undefined }); if (!bar) return false
        t0 = Date.now(); Session.loadChanged.connect(note); start(); return true
    }
    function note() { msgs.push([Date.now() - t0, Session.loadStage, Session.loadProgress]) }
    function snap() {
        var n = pics.length, q = [n, Session.loadStage, Session.loadProgress, null]; pics.push(q)
        view.grabToImage(function (g) { q[3] = g })
    }
    property string seen: ""
    property int since: 0
    onTriggered: {
        if (Session.state !== "loading" && !(view.opacity > 0.01)) return
        var fill = bar.children[1]; frames.push([Date.now() - t0, Session.loadStage, Session.loadProgress, fill.width / bar.width, view.opacity])
        if (Session.loadStage !== seen) { seen = Session.loadStage; since = 0; snap() } else if (++since % 6 === 0 && pics.length < 60) snap()
    }
    function save(dir) { var out = []; for (var k = 0; k < pics.length; ++k) { var q = pics[k]; if (!q[3]) continue; var f = "load_" + (k < 10 ? "0" : "") + k + ".png"; q[3].saveToFile(dir + "/" + f); out.push([f, q[1], q[2]]) } return out }
}
