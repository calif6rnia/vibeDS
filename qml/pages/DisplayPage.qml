import QtQuick
import "../components"

PageSplit {
    id: page
    readonly property bool dual: Cfg.disp_layout === 1
    readonly property string pipOff: dual ? "Used by the single layout" : !Cfg.disp_pip ? "Turn on the second screen first" : ""
    function pct(v) { return Math.round(v * 100) + "%" }
    side: Component { Card { title: "Preview"; subtitle: Ui.inGame ? "Live picture at the current window size" : "Placement at the current window size"; gap: 12
        ScreenPreview { width: parent.width }
        GlassButton { objectName: "btn_overlay_mode"; icon: "overlay"; text: "Adjust over the game"; enabled: Ui.inGame; onClicked: Ui.shell.setOverlay(true) }
        Txt { visible: !Ui.inGame; text: "Start a game to adjust settings while you watch it."; role: "caption"; tone: "2"; width: parent.width; wrapMode: Text.WordWrap }
    } }
    Card {
        title: "Screens"
        SegmentRow { objectName: "set_layout"; key: "disp_layout"; title: "Screen layout"; desc: "One large screen, or both at once"; options: [{ v: 0, t: "Single" }, { v: 1, t: "Dual" }] }
        SegmentRow { objectName: "set_main"; key: "disp_main"; title: "Main screen"; desc: "The larger screen in the single layout"; options: [{ v: 0, t: "Touch" }, { v: 1, t: "Top" }]; reason: page.dual ? "Used by the single layout" : "" }
        SegmentRow { key: "disp_dual"; title: "Arrangement"; desc: "How the two screens sit together"; options: [{ v: 0, t: "Stacked" }, { v: 1, t: "Side by side" }]; reason: page.dual ? "" : "Used by the dual layout" }
        SwitchRow { key: "disp_touch_first"; title: "Touch screen first"; desc: "Touch screen on top, or on the left"; reason: page.dual ? "" : "Used by the dual layout" }
        SliderRow { key: "disp_split"; title: "Size balance"; desc: "Share of the space for the first screen"; from: 0.25; to: 0.75; step: 0.01; format: page.pct; reason: page.dual ? "" : "Used by the dual layout" }
        SliderRow { key: "disp_gap"; title: "Gap"; desc: "Space between the two screens"; from: 0; to: 96; step: 2; decimals: 0; suffix: " px"; reason: page.dual ? "" : "Used by the dual layout" }
        SegmentRow { key: "disp_rotation"; title: "Rotation"; desc: "Turn both screens, for games held like a book"; options: [{ v: 0, t: "0\u00b0" }, { v: 90, t: "90\u00b0" }, { v: 180, t: "180\u00b0" }, { v: 270, t: "270\u00b0" }] }
    }
    Card {
        title: "Picture"
        SegmentRow { objectName: "set_aspect"; key: "disp_aspect"; title: "Aspect ratio"; desc: "Shows more of the 3D world; 2D screens keep their shape"; options: [{ v: 0, t: "4:3" }, { v: 1, t: "16:9" }, { v: 2, t: "21:9" }, { v: 3, t: "Window" }] }
        SwitchRow { key: "disp_integer"; title: "Whole-number scaling"; desc: "Exact multiples of the original pixels" }
        SwitchRow { key: "disp_compose"; title: "Unified display"; desc: "Blends details from the other screen into the main one when the profile supports it"; reason: Profiles.current && Profiles.current.id && Cfg.profile_enabled ? "" : "Needs an active game profile" }
        SegmentRow { objectName: "set_join"; key: "disp_join"; title: "Join both screens"; desc: "One scene from both screens while the upper one shows the sky; menus and maps bring the normal layout back"; options: [{ v: 0, t: "Off" }, { v: 1, t: "Horizon" }, { v: 2, t: "Full sky" }]; reason: page.dual ? "Used by the single layout" : Profiles.current && Profiles.current.id === "acww" && Cfg.profile_enabled ? "" : "Needs a game profile that knows the sky" }
        SwitchRow { objectName: "set_fullscreen"; key: "disp_fullscreen"; title: "Full screen"; desc: "Alt+Enter switches at any time, or F11 unless changed in Controls" }
        SwitchRow { key: "disp_show_fps"; title: "Performance readout"; desc: "Frame rate in the corner of the game" }
        SwitchRow { key: "disp_onscreen_pad"; title: "On-screen buttons"; desc: "DS buttons for touch screens and portrait windows" }
    }
    Card {
        title: "Second screen"; subtitle: "Drag its handle on the game to move it, or its corner to resize it"
        SwitchRow { objectName: "set_pip"; key: "disp_pip"; title: "Picture-in-picture"; desc: "Shows the second screen over the main one"; reason: page.dual ? "Used by the single layout" : "" }
        SliderRow { key: "disp_pip_size"; title: "Size"; from: 0.1; to: 0.6; step: 0.01; format: page.pct; reason: page.pipOff }
        SliderRow { key: "disp_pip_opacity"; title: "Opacity"; from: 0.2; to: 1; step: 0.05; format: page.pct; reason: page.pipOff }
        SliderRow { key: "disp_pip_x"; title: "Horizontal position"; from: 0; to: 1; step: 0.01; format: page.pct; reason: page.pipOff }
        SliderRow { key: "disp_pip_y"; title: "Vertical position"; from: 0; to: 1; step: 0.01; format: page.pct; reason: page.pipOff }
    }
    Item { width: 1; height: 8 }
}
