import QtQuick
// Layout probe of U08: walks the visible items and lists texts that are cut, elided to nothing, or on top of each other.
Item {
    objectName: "u08"; width: 1; height: 1
    property int problems: 0
    property string text: ""
    property int seen: 0
    property var bad: null
    function walk(i, cx0, cy0, cx1, cy1, op, inFlick, grp, out) {
        if (!i.visible || op * i.opacity < 0.05) return
        op *= i.opacity
        var r = i.mapToItem(null, 0, 0, i.width, i.height), x0 = r.x, y0 = r.y, x1 = r.x + r.width, y1 = r.y + r.height
        // A scrolled page is judged over its whole length, not only the part in view
        if (i.flickableDirection !== undefined && i.contentHeight > i.height + 2) { grp = grp + String(i); cy0 = -100000; cy1 = 100000 }
        var flick = inFlick || i.contentX !== undefined && i.flickableDirection !== undefined && i.contentWidth > i.width + 2
        if (i.truncated !== undefined && i.text) {
            var tw = i.contentWidth, th = i.contentHeight, h = i.horizontalAlignment, v = i.verticalAlignment
            var tx = x0 + (h === Text.AlignRight ? i.width - tw : h === Text.AlignHCenter ? (i.width - tw) / 2 : 0), ty = y0 + (v === Text.AlignBottom ? i.height - th : v === Text.AlignVCenter ? (i.height - th) / 2 : 0)
            out.push({ kind: "text", s: String(i.text).slice(0, 40), x0: tx, y0: ty, x1: tx + tw, y1: ty + th, cx0: cx0, cy0: cy0, cx1: cx1, cy1: cy1, cut: i.truncated, w: i.width, flick: flick, grp: grp })
        } else if (i.navigable === true && i.width > 4 && i.width < root.width * 0.98) out.push({ kind: "ctl", s: i.objectName || String(i).split("(")[0], x0: x0, y0: y0, x1: x1, y1: y1, cx0: cx0, cy0: cy0, cx1: cx1, cy1: cy1, flick: flick, grp: grp })
        if (i.clip) { cx0 = Math.max(cx0, x0); cy0 = Math.max(cy0, y0); cx1 = Math.min(cx1, x1); cy1 = Math.min(cy1, y1) }
        for (var k = 0; k < i.children.length; ++k) walk(i.children[k], cx0, cy0, cx1, cy1, op, flick, grp, out)
    }
    function scan(start) {
        var o = [], bad = [], a, b, n, m
        walk(start, 0, 0, root.width, root.height, 1, false, "", o)
        for (n = 0; n < o.length; ++n) { a = o[n]; if (a.y1 <= a.cy0 + 1 || a.y0 >= a.cy1 - 1) { a.off = true; continue }
            if (!a.flick && (a.x0 < a.cx0 - 2 || a.x1 > a.cx1 + 2)) bad.push("cut " + a.kind + " '" + a.s + "' " + Math.round(a.x0) + ".." + Math.round(a.x1) + " in " + Math.round(a.cx0) + ".." + Math.round(a.cx1))
            if (a.cut && a.w < 40) bad.push("elided '" + a.s + "' w=" + Math.round(a.w)) }
        o = o.filter(function (q) { return !q.off })
        for (n = 0; n < o.length; ++n) for (m = n + 1; m < o.length; ++m) { a = o[n]; b = o[m]; if (a.kind !== b.kind || a.grp !== b.grp) continue
            var ox = Math.min(a.x1, b.x1, a.cx1, b.cx1) - Math.max(a.x0, b.x0, a.cx0, b.cx0), oy = Math.min(a.y1, b.y1, a.cy1, b.cy1) - Math.max(a.y0, b.y0, a.cy0, b.cy0)
            var inside = a.kind === "ctl" && (a.x0 >= b.x0 - 1 && a.x1 <= b.x1 + 1 && a.y0 >= b.y0 - 1 && a.y1 <= b.y1 + 1 || b.x0 >= a.x0 - 1 && b.x1 <= a.x1 + 1 && b.y0 >= a.y0 - 1 && b.y1 <= a.y1 + 1)
            if (ox > 3 && oy > 5 && !inside) bad.push("overlap " + a.kind + " '" + a.s + "' / '" + b.s + "' " + Math.round(ox) + "x" + Math.round(oy)) }
        seen = o.length; problems += bad.length
        text = root.width + "x" + root.height + " " + root.tabs[root.tabIndex].id + " items=" + o.length + " problems=" + bad.length + (bad.length ? " " + bad.slice(0, 8).join("; ") : "")
        return bad.length
    }
}
