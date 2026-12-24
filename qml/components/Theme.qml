pragma Singleton
import QtQuick

QtObject {
    id: t
    // Cfg is a context property; every read is guarded so tools can load components alone.
    readonly property int mode: typeof Cfg !== "undefined" && Cfg && Cfg.ui_theme !== undefined ? Cfg.ui_theme : 0
    readonly property bool dark: mode === 1 || (mode === 2 && (typeof App !== "undefined" && App && App.systemDark !== undefined ? App.systemDark === true : Qt.styleHints.colorScheme === Qt.ColorScheme.Dark))
    readonly property bool reduce: typeof Cfg !== "undefined" && Cfg && Cfg.ui_reduce_motion === true
    readonly property real motion: reduce ? 0 : 1
    readonly property real glassAmount: typeof Cfg !== "undefined" && Cfg && Cfg.ui_glass !== undefined ? Cfg.ui_glass : 1

    readonly property color bg: dark ? "#0f1413" : "#e9edeb"
    readonly property color surface: dark ? "#1a201f" : "#fbfcfb"
    readonly property color glassTint: dark ? "#161c1b" : "#f7faf8"
    readonly property color fill: dark ? Qt.rgba(1, 1, 1, 0.075) : Qt.rgba(0.05, 0.13, 0.12, 0.055)
    readonly property color fillHover: dark ? Qt.rgba(1, 1, 1, 0.13) : Qt.rgba(0.05, 0.13, 0.12, 0.095)
    readonly property color fillPressed: dark ? Qt.rgba(1, 1, 1, 0.27) : Qt.rgba(0.05, 0.13, 0.12, 0.23)
    readonly property color card: dark ? Qt.rgba(1, 1, 1, 0.045) : Qt.rgba(1, 1, 1, 0.55)
    readonly property color cardHover: dark ? Qt.rgba(1, 1, 1, 0.085) : Qt.rgba(1, 1, 1, 0.82)
    readonly property color line: dark ? Qt.rgba(1, 1, 1, 0.09) : Qt.rgba(0.04, 0.12, 0.11, 0.09)
    readonly property color rim: dark ? Qt.rgba(1, 1, 1, 0.16) : Qt.rgba(1, 1, 1, 0.9)
    readonly property color ink: dark ? "#eef3f1" : "#13201e"
    readonly property color ink2: dark ? "#aab5b2" : "#4d5c59"
    readonly property color ink3: dark ? "#84908d" : "#66736f"
    readonly property color accent: dark ? "#57c9ba" : "#0d766e"
    readonly property color accentHover: dark ? "#6ed8ca" : "#0a665f"
    readonly property color accentPressed: dark ? "#3a9f92" : "#06433e"
    readonly property color accentInk: dark ? "#06211e" : "#ffffff"
    readonly property color accentSoft: dark ? Qt.rgba(0.34, 0.79, 0.73, 0.17) : Qt.rgba(0.05, 0.46, 0.43, 0.11)
    readonly property color warm: "#ffc65c"
    readonly property color danger: dark ? "#ff8f83" : "#b3362a"
    readonly property color ok: dark ? "#7fd694" : "#26803f"
    readonly property color scrim: dark ? Qt.rgba(0, 0, 0, 0.5) : Qt.rgba(0.06, 0.12, 0.11, 0.28)

    readonly property int rWin: 28
    readonly property int rCard: 18
    readonly property int rCtl: 12
    function sp(n) { return n * 4 }

    readonly property var families: Qt.fontFamilies()
    readonly property string fontText: pick(["Segoe UI Variable Text", "Segoe UI Variable", "Segoe UI", "Noto Sans"])
    readonly property string fontDisplay: pick(["Segoe UI Variable Display", "Segoe UI Variable", "Segoe UI", "Noto Sans"])
    readonly property string fontMono: pick(["Cascadia Mono", "Consolas", "Courier New"])
    function pick(list) {
        for (var i = 0; i < list.length; ++i) if (families.indexOf(list[i]) >= 0) return list[i]
        return Qt.application.font.family
    }

    // Shared glass inputs, set by Backdrop.qml
    property var blurSoft: null
    property var blurDeep: null
    property var blurNone: null            // half-size, not blurred
    property real winW: 1280
    property real winH: 800
    property point light: Qt.point(0.3, 0.0)   // normalised window position of the light

    function fmtTime(s) {
        s = Math.max(0, Math.floor(s || 0))
        var h = Math.floor(s / 3600), m = Math.floor(s / 60) % 60, r = s % 60
        return (h ? h + ":" + (m < 10 ? "0" : "") : "") + m + ":" + (r < 10 ? "0" : "") + r
    }
}
