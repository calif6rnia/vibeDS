import QtQuick
import "../components"

PageSplit {
    id: page
    readonly property bool std: Cfg.gfx_remaster === false
    readonly property string off: std ? " " : ""       // the banner explains it once for the whole page
    readonly property string noAo: off || (Cfg.gfx_ao === 0 ? "Turn on ambient occlusion first" : "")
    readonly property string noSun: off || (!Cfg.gfx_shadows ? "Turn on sun shadows first" : "")
    readonly property string noLight: off || (!Cfg.gfx_shadows && !Cfg.gfx_shading && !Cfg.gfx_rim ? "Turn on sun shadows, sun shading or rim light first" : "")
    readonly property string noSub: off || (Cfg.gfx_subdiv === 0 ? "Turn on added detail first" : "")
    property bool comparing: false
    Binding { target: Ui.gameView; property: "compareStandard"; value: page.comparing; when: Ui.gameView !== null; restoreMode: Binding.RestoreNone }

    component Master: Column {
        width: parent ? parent.width : 300; spacing: 12
        Segmented { objectName: "seg_remaster"; width: parent.width; stretch: true; implicitHeight: 40; options: [{ v: false, t: "Standard" }, { v: true, t: "Remaster" }]; value: Cfg.gfx_remaster === true; onPicked: function (v) { Cfg.gfx_remaster = v } }
        Txt { width: parent.width; wrapMode: Text.WordWrap; role: "caption"; tone: "2"; text: page.std ? "The original picture, pixel for pixel." : "Sharper art, rounder models and modern light, drawn live from your game." }
        Flow { width: parent.width; spacing: 8
            GlassButton { objectName: "btn_compare"; icon: "compare"; text: page.comparing ? "Standard" : "Hold to compare"; enabled: Ui.inGame && !page.std
                onClicked: flash.restart()                       // a tap or controller press shows it for a moment
                onHeldChanged: if (held) page.comparing = true; else if (!flash.running) page.comparing = false
                Timer { id: flash; interval: 1200; onTriggered: page.comparing = false; onRunningChanged: if (running) page.comparing = true } }
            GlassButton { objectName: "btn_split"; readonly property bool on: Ui.shell !== null && Ui.shell.compare.on; icon: on ? "check" : "compare"; text: "Side by side"; kind: on ? "primary" : "normal"; enabled: Ui.inGame && !page.std
                onClicked: { var c = Ui.shell.compare; if (c.on) c.stop(); else { if (!Ui.overlay) Ui.shell.setOverlay(true); c.start() } } }
            GlassButton { objectName: "btn_gfx_reset"; icon: "reset"; text: "Reset all"; onClicked: { CfgStore.resetAll("gfx_"); CfgStore.resetAll("cam_") } } }
        Column { visible: Ui.inGame && Ui.shell !== null && Ui.shell.compare.on && !page.std; width: parent.width; spacing: 4
            Txt { text: "Divider"; role: "caption"; tone: "2" }
            GlassSlider { objectName: "split_slider"; width: parent.width; from: 0; to: 1; step: 0.02; value: Ui.shell ? Ui.shell.compare.pos : 0.5; format: function (v) { return Math.round(v * 100) + " %" }; onMoved: function (v) { Ui.shell.compare.set(v) } } }
    }
    side: Component { Card { title: "Picture"; gap: 14
        ScreenPreview { width: parent.width; compare: page.comparing }
        Master {}
        Txt { visible: Ui.inGame && typeof Stats !== "undefined" && Stats && Stats.sceneW > 0; role: "caption"; tone: "3"; width: parent.width
            text: visible ? Stats.sceneW + " \u00d7 " + Stats.sceneH + "   " + Number(Stats.gpuMs || 0).toFixed(1) + " ms GPU" : "" }
    } }
    Card { visible: Ui.overlay; title: "Picture"; Master {} }

    Rectangle { visible: page.std; width: parent.width; height: 54; radius: Theme.rCard; color: Theme.accentSoft
        Txt { anchors { left: parent.left; leftMargin: 18; right: onb.left; rightMargin: 12; verticalCenter: parent.verticalCenter } text: "Standard shows the original picture. These settings apply to Remaster."; role: "label"; wrapMode: Text.WordWrap }
        GlassButton { id: onb; objectName: "btn_remaster_on"; anchors { right: parent.right; rightMargin: 9; verticalCenter: parent.verticalCenter } kind: "primary"; text: "Turn on"; onClicked: Cfg.gfx_remaster = true } }
    Card {
        id: sty; title: "Style"; gap: 10
        property int rev: 0
        Connections { target: CfgStore; function onOverridesChanged() { sty.rev++ } }
        readonly property var list: CfgStore.styleList()
        readonly property var now: { for (var i = 0; i < list.length; ++i) if (list[i].id === Cfg.gfx_style) return list[i]; return list[0] }
        readonly property bool changed: { void rev; return CfgStore.styleChanged() }
        Segmented { objectName: "ctl_style"; width: parent.width; stretch: true; implicitHeight: 40; enabled: !page.std; options: sty.list.map(function (s) { return { v: s.id, t: s.name } }); value: sty.now.id; onPicked: function (v) { CfgStore.applyStyle(v) } }
        Txt { objectName: "style_text"; width: parent.width; wrapMode: Text.WordWrap; role: "caption"; tone: "2"
            text: sty.now.text + (sty.changed ? ", with your changes" : "") + ". " + (Ui.inGame ? "Saved for this game only." : "Used by every game that has no style of its own.") }
        GlassButton { objectName: "btn_style_again"; visible: sty.changed && !page.std; icon: "reset"; text: "Undo my changes"; onClicked: CfgStore.applyStyle(sty.now.id) }
    }
    Card {
        title: "Lighting"
        SegmentRow { objectName: "set_ao"; key: "gfx_ao"; title: "Ambient occlusion"; desc: "Soft contact shade where surfaces meet"; options: [{ v: 0, t: "Off" }, { v: 1, t: "SSAO" }, { v: 2, t: "MXAO" }]; reason: page.off }
        SliderRow { key: "gfx_ao_distance"; title: "Occlusion distance"; from: 0.2; to: 3; step: 0.1; decimals: 1; reason: page.noAo }
        SliderRow { key: "gfx_ao_strength"; title: "Occlusion strength"; from: 0; to: 1; step: 0.05; reason: page.noAo }
        SwitchRow { key: "gfx_vertex_ao"; title: "Replace baked shading"; desc: "Uses measured occlusion instead of the shading stored in models"; reason: page.off }
        SwitchRow { objectName: "set_shadows"; key: "gfx_shadows"; title: "Sun shadows"; desc: "Shadows cast by the sun"; reason: page.off }
        SliderRow { key: "gfx_shadow_strength"; title: "Shadow strength"; from: 0; to: 1; step: 0.05; reason: page.noSun }
        SwitchRow { objectName: "set_shading"; key: "gfx_shading"; title: "Sun shading"; desc: "Bright sides towards the sun, dark sides away from it"; reason: page.off }
        SliderRow { key: "gfx_shading_strength"; title: "Shading strength"; from: 0; to: 1; step: 0.05; reason: page.off || (!Cfg.gfx_shading ? "Turn on sun shading first" : "") }
        SliderRow { key: "gfx_sun_azimuth"; title: "Sun direction"; from: 0; to: 360; step: 5; decimals: 0; suffix: "\u00b0"; reason: page.noLight }
        SliderRow { key: "gfx_sun_elevation"; title: "Sun height"; from: 10; to: 85; step: 1; decimals: 0; suffix: "\u00b0"; reason: page.noLight }
        SwitchRow { objectName: "set_sun_auto"; key: "gfx_sun_auto"; title: "Follow time of day"; desc: "Higher, softer sun by day, low and strong light at night"; reason: page.noLight }
        SegmentRow { objectName: "set_rt"; key: "gfx_rt"; title: "Ray tracing"; reason: page.off
            desc: ["Experimental. Traced on the graphics card's shader cores", "Experimental. Sun shadows traced on the graphics card's shader cores", "Experimental. Shadows, occlusion and one bounce of coloured light, traced on the graphics card's shader cores", "Experimental. Also reflections on water and room floors, traced on the graphics card's shader cores"][Cfg.gfx_rt || 0]
            options: [{ v: 0, t: "Off" }, { v: 1, t: "Shadows" }, { v: 2, t: "Shadows + light" }, { v: 3, t: "Full" }] }
        SwitchRow { objectName: "set_rim"; key: "gfx_rim"; title: "Rim light"; desc: "Light along the edges of objects"; reason: page.off }
        SliderRow { key: "gfx_rim_strength"; title: "Rim strength"; from: 0; to: 1; step: 0.05; reason: page.off || (!Cfg.gfx_rim ? "Turn on rim light first" : "") }
    }
    Card {
        title: "Models"
        SegmentRow { key: "gfx_subdiv"; title: "Added detail"; desc: "Splits every triangle into smaller ones"; options: [{ v: 0, t: "Off" }, { v: 1, t: "4\u00d7" }, { v: 2, t: "16\u00d7" }]; reason: page.off }
        SwitchRow { objectName: "set_smooth"; key: "gfx_smooth"; title: "Smoothed models"; desc: "Rounds the new triangles into curves"; reason: page.noSub }
        SliderRow { key: "gfx_smooth_amount"; title: "Smoothing amount"; from: 0; to: 1; step: 0.05; reason: page.noSub || (!Cfg.gfx_smooth ? "Turn on smoothed models first" : "") }
        SwitchRow { key: "gfx_billboards"; title: "Billboard models"; desc: "Replaces flat pictures with 3D models"; reason: page.off }
        SwitchRow { key: "gfx_replacements"; title: "Replacement models"; desc: "Uses the models built by the game profile"; reason: page.off }
        SwitchRow { objectName: "set_wireframe"; key: "gfx_wireframe"; title: "Wireframe"; desc: "Shows the triangles"; reason: page.off }
    }
    Card {
        title: "Textures and sharpness"
        SegmentRow { key: "gfx_texfilter"; title: "Texture filter"; desc: "How texture pixels become smooth art"; reason: page.off
            options: [{ v: 0, t: "Off" }, { v: 1, t: "Soft" }, { v: 2, t: "Cubic" }, { v: 3, t: "Painted" }, { v: 4, t: "Fitted" }] }
        SegmentRow { key: "gfx_sprites"; title: "Characters"; desc: "Small figures that games draw as flat pictures"; options: [{ v: 0, t: "Pixels" }, { v: 1, t: "Clean edges" }, { v: 2, t: "Like textures" }]; reason: page.off }
        SegmentRow { key: "gfx_texscale"; title: "Texture upscaling"; desc: "Redraws game textures at 2 or 4 times their size"; options: [{ v: 1, t: "1\u00d7" }, { v: 2, t: "2\u00d7" }, { v: 4, t: "4\u00d7" }]; reason: page.off || (Cfg.gfx_texfilter < 2 ? "Choose the Cubic, Painted or Fitted filter first" : "") }
        SliderRow { key: "gfx_scale"; title: "3D resolution"; from: 0; to: 8; step: 1; decimals: 0; format: function (v) { return v < 1 ? "Auto" : Math.round(v) + "\u00d7" }; reason: page.off
            // size of the big picture (the menu itself only draws a small preview)
            readonly property int lines: !Ui.inGame || typeof Stats === "undefined" || !Stats || !Stats.fullH || !Cfg.gfx_remaster ? 0 : Cfg.gfx_scale > 0 ? 192 * Cfg.gfx_scale : Stats.fullAuto ? Stats.fullH
                : 192 * Math.min(8, Math.ceil(Layout.mainRect.height * Screen.devicePixelRatio / 192 - 0.02))
            readonly property string now: lines > 0 ? ". Now " + 2 * Math.round(lines * Stats.fullW / Stats.fullH / 2) + " \u00d7 " + lines : ""
            desc: (Cfg.gfx_scale < 1 ? "Fits the picture and your graphics card" : "Multiple of the original 256 \u00d7 192") + now }
        SegmentRow { key: "gfx_msaa"; title: "Edge smoothing"; options: [{ v: 0, t: "Off" }, { v: 2, t: "2\u00d7" }, { v: 4, t: "4\u00d7" }, { v: 8, t: "8\u00d7" }]; reason: page.off }
    }
    Card {
        title: "Motion"
        SwitchRow { objectName: "set_interp"; key: "gfx_interp"; title: "Frame interpolation"; desc: "Motion follows the refresh rate of your monitor: every picture shows a new, evenly spaced position"; reason: page.off || (Cfg.disp_lowdelay ? "Turn off lowest delay first" : "") }
        SwitchRow { objectName: "set_lowdelay"; key: "disp_lowdelay"; title: "Lowest delay"; desc: "Shows every game frame the moment it is ready, without interpolation. Buttons react sooner, motion is less smooth." }
        SwitchRow { key: "gfx_temporal"; title: "Temporal stability"; desc: "Follows motion to calm shimmer and noise"; reason: page.off }
    }
    Card {
        title: "Camera"
        SliderRow { key: "cam_zoom"; title: "Zoom"; desc: "Widens the view without moving the camera"; from: 0.5; to: 2; step: 0.02; suffix: "\u00d7"; reason: page.off }
        SliderRow { key: "cam_perspective"; title: "Perspective"; desc: "Flatter, or deeper"; from: -1; to: 1; step: 0.02; reason: page.off }
    }
    Card {
        title: "Inspect"
        SegmentRow { objectName: "set_view"; key: "gfx_view"; title: "3D view"; reason: page.off
            desc: ["See what the renderer works with", "Colour is the direction of movement, brightness the speed", "Near is bright, far is dark", "Colour is the direction each surface faces"][Cfg.gfx_view || 0]
            options: [{ v: 0, t: "Picture" }, { v: 1, t: "Motion" }, { v: 2, t: "Depth" }, { v: 3, t: "Normals" }] }
    }
    Card {
        title: "2D and text"
        SegmentRow { key: "gfx_uifilter"; title: "2D layers"; desc: "Menus, sprites and backgrounds"; options: [{ v: 0, t: "Pixels" }, { v: 1, t: "Soft" }, { v: 2, t: "Clean edges" }]; reason: page.off }
        SwitchRow { key: "gfx_hires_font"; title: "Flex font"; desc: "Redraws each letter from its pixels, same style and spacing"; reason: page.off }
        SwitchRow { key: "gfx_auto_font"; title: "Find letters by itself"; desc: "Redraws text in any game, also without a profile for its font"; reason: page.off || (Cfg.gfx_hires_font ? "" : "Turn on Flex font first") }
        SwitchRow { key: "gfx_hires_icons"; title: "High-resolution icons"; desc: "Uses upscaled item icons from the profile"; reason: page.off }
    }
    Card {
        title: "Colour and shaders"
        SliderRow { key: "gfx_exposure"; title: "Exposure"; from: 0.5; to: 2; step: 0.05; reason: page.off }
        SliderRow { key: "gfx_contrast"; title: "Contrast"; from: 0.5; to: 1.5; step: 0.05; reason: page.off }
        SliderRow { key: "gfx_saturation"; title: "Saturation"; from: 0; to: 2; step: 0.05; reason: page.off }
        SliderRow { key: "gfx_bloom"; title: "Bloom"; from: 0; to: 1; step: 0.05; reason: page.off }
        SliderRow { key: "gfx_vignette"; title: "Vignette"; from: 0; to: 1; step: 0.05; reason: page.off }
        SliderRow { key: "gfx_warmth"; title: "Warmth"; desc: "Cool moonlight, or warm sunlight"; from: -1; to: 1; step: 0.05; reason: page.off }
        SliderRow { key: "gfx_dof"; title: "Depth blur"; desc: "Softens what is in front of and behind the character"; from: 0; to: 1; step: 0.05; reason: page.off }
        SliderRow { key: "gfx_dof_range"; title: "Sharp zone"; desc: "Depth around the character that stays sharp"; from: 0; to: 0.9; step: 0.05; reason: page.off || (Cfg.gfx_dof > 0 ? "" : "Turn on depth blur first") }
        SliderRow { key: "gfx_sharpen"; title: "Sharpen"; from: 0; to: 1; step: 0.05; reason: page.off }
        SettingRow {
            id: shr; key: "gfx_shader"; title: "Shader"; reason: page.off
            property var files: list()
            function list() { return [""].concat(typeof App.shaderFiles === "function" ? App.shaderFiles() : []) }
            readonly property string problem: Cfg.gfx_shader && typeof Stats !== "undefined" && Stats && Stats.shaderError ? Stats.shaderError.trim() : ""
            desc: problem ? "This shader does not work, so the picture is shown without it.\n" + problem.split("\n").slice(0, 3).join("\n") : files.length > 1 ? "Files in the shaders folder of your data folder" : "Put a .glsl file in the shaders folder to use it here"
            Row { spacing: 8
                GlassButton { objectName: "btn_shader"; text: Cfg.gfx_shader || "None"; icon: "swap"; tip: "Next shader"; enabled: shr.files.length > 1
                    onClicked: { shr.files = shr.list(); var i = shr.files.indexOf(Cfg.gfx_shader || ""); Cfg.gfx_shader = shr.files[(i + 1) % shr.files.length] } }
                IconButton { icon: "folder"; tip: "Open the shaders folder"; plain: false; onClicked: App.openPath(App.dataDir + "/shaders") }
            }
        }
    }
    Item { width: 1; height: 8 }
}
