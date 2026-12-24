import QtQuick
import "../components"

Scroll {
    id: page
    maxContentWidth: 860
    function doc(t, names) { var s = ""; for (var i = 0; i < names.length && !s; ++i) s = App.readText(names[i]) || ""; lic.title = t; lic.text = s.replace(/\*\*|^# .*\r?\n+/gm, "") || names[0] + " was not found next to the application."; lic.show() }
    Card {
        title: "Appearance"
        SegmentRow { objectName: "set_theme"; key: "ui_theme"; title: "Theme"; options: [{ v: 0, t: "Light" }, { v: 1, t: "Dark" }, { v: 2, t: "System" }] }
        SliderRow { key: "ui_glass"; title: "Glass"; desc: "How strongly panels bend what is behind them"; from: 0; to: 1.5; step: 0.05; format: function (v) { return Math.round(v * 100) + "%" } }
        SwitchRow { key: "ui_backdrop"; title: "Desktop backdrop"; desc: "Lets your desktop show softly through the library" }
        SwitchRow { objectName: "set_motion"; key: "ui_reduce_motion"; title: "Reduce motion"; desc: "Replaces springs and slides with instant changes" }
    }
    Card {
        title: "Where changes are saved"; subtitle: (CfgStore.overrideCount || 0) === 0 ? "This game uses your settings for all games" : CfgStore.overrideCount + (CfgStore.overrideCount === 1 ? " setting is" : " settings are") + " different for this game"
        SettingRow { title: "Apply changes to"; desc: "Appearance and volume always apply to all games"; reason: Ui.needGame ? "Start a game to save settings only for it" : ""
            Segmented { objectName: "seg_scope"; options: [{ v: "global", t: "All games" }, { v: "game", t: "This game" }]; value: CfgStore.scope; onPicked: function (v) { CfgStore.scope = v } } }
        SettingRow { title: "Settings for this game"; desc: "Marked with a yellow dot next to each setting"
            GlassButton { objectName: "btn_clear_overrides"; text: "Clear"; icon: "reset"; enabled: (CfgStore.overrideCount || 0) > 0; onClicked: { CfgStore.clearOverrides(); Ui.toast("This game uses your settings for all games again") } } }
    }
    Card {
        title: "Emulation"
        SwitchRow { key: "emu_jit"; title: "Fast processor core"; desc: "Turn off only if a game misbehaves. Applies the next time a game starts." }
        SwitchRow { key: "emu_wide_cull"; title: "Keep objects at wide edges"; desc: "Stops games from hiding things outside the original 4:3 picture" }
        SegmentRow { key: "emu_ff_speed"; title: "Fast forward speed"; options: [{ v: 2, t: "2\u00d7" }, { v: 3, t: "3\u00d7" }, { v: 4, t: "4\u00d7" }, { v: 8, t: "8\u00d7" }] }
        SwitchRow { key: "emu_pause_unfocused"; title: "Pause in the background"; desc: "When another window is in front" }
        SwitchRow { key: "emu_autoresume"; title: "Continue where you left off"; desc: "Restores the state saved when the game was closed" }
    }
    Card {
        title: "GBA slot"; subtitle: Ui.inGame ? "For " + (Session.title || "this game") + " only. Every DS game keeps its own card." : "Every DS game keeps its own card"
        GbaSlotRows { objectName: "gba_rows"; width: parent.width; path: Ui.inGame ? Ui.gamePath : "" }
    }
    Card {
        title: "Data"
        SettingRow { title: "Data folder"; desc: App.dataDir || ""
            GlassButton { objectName: "btn_data"; icon: "folder"; text: "Open"; onClicked: App.openPath(App.dataDir) } }
        SettingRow { title: "Graphics driver"; Txt { objectName: "gpu_driver"; role: "label"; tone: "2"; text: App.gpuDriver || "Not detected"; width: Math.min(implicitWidth, page.width * 0.5) } }
        SettingRow { title: "Graphics card"; desc: App.gpuProblem || ""; Txt { objectName: "gpu_name"; role: "label"; tone: "2"; text: App.gpuName || "Not detected"; width: Math.min(implicitWidth, page.width * 0.5) } }
    }
    Card {
        title: "About"; gap: 14
        Row { spacing: 14
            Logo { size: 52 }
            Column { anchors.verticalCenter: parent.verticalCenter; spacing: 2
                Txt { text: "Duolume " + (App.version || ""); role: "heading" }
                Txt { text: "Two screens, one light"; role: "caption"; tone: "2" } } }
        Txt { width: parent.width; wrapMode: Text.WordWrap; role: "label"; tone: "2"; lineHeight: 1.2; text: "Free software under the GNU General Public License, version 3. Emulation core: melonDS by its contributors. Duolume is not affiliated with Nintendo and includes no games." }
        Flow { width: parent.width; spacing: 10
            GlassButton { objectName: "btn_license"; icon: "info"; text: "Licence"; onClicked: page.doc("Licence", ["LICENSE.txt"]) }
            GlassButton { objectName: "btn_notices"; text: "Third-party notices"; onClicked: page.doc("Third-party notices", ["licenses/NOTICES.md"]) }
            GlassButton { objectName: "btn_quit"; icon: "power"; text: "Quit"; onClicked: App.quit() } }
    }
    Item { width: 1; height: 8 }
    Sheet { id: lic; sheetWidth: 680 }
}
