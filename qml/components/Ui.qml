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
    function toast(s) { if (typeof App !== "undefined" && App) App.toast(s) }
}
