pragma Singleton
import QtQuick

// Shell state that pages may read. Main.qml is the only writer.
QtObject {
    readonly property string state: typeof Session !== "undefined" && Session ? (Session.state || "idle") : "idle"
    readonly property bool inGame: state === "running" || state === "paused"
    property bool overlay: false            // settings float beside the live game
    property var gameView: null
    property string gamePath: ""
    property var shell: null
    readonly property string needGame: inGame ? "" : "Start a game first"
    function sizeText(mb) { return !(mb > 0) ? "" : mb >= 1 ? Math.round(mb) + " MB" : Math.max(1, Math.round(mb * 1024)) + " KB" }
    function codeText(code) { return !code ? "" : /^[A-Z0-9]{4}$/.test(code) ? code : "Homebrew" }      // homebrew has "####" or nothing useful as its ID
    function toast(s) { if (typeof App !== "undefined" && App) App.toast(s) }
}
