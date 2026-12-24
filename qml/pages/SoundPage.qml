import QtQuick
import QtQuick.Dialogs
import "../components"

Scroll {
    id: page
    maxContentWidth: 760
    Card {
        title: "Output"
        SliderRow { objectName: "set_volume"; key: "snd_volume"; title: "Volume"; from: 0; to: 100; step: 1; decimals: 0; suffix: "%"; controlWidth: 340; reason: Cfg.snd_mute ? "Sound is muted" : "" }
        SwitchRow { objectName: "set_mute"; key: "snd_mute"; title: "Mute" }
    }
    Card {
        title: "Quality"
        SegmentRow { key: "snd_interp"; title: "Interpolation"; desc: "Smooths the low sample rates the DS plays"; options: [{ v: 0, t: "Off" }, { v: 1, t: "Linear" }, { v: 2, t: "Cosine" }, { v: 3, t: "Cubic" }] }
        SliderRow { key: "snd_latency"; title: "Latency"; desc: "Lower responds sooner, higher avoids crackle on busy computers"; from: 24; to: 160; step: 8; decimals: 0; suffix: " ms" }
    }
    Card {
        title: "DS microphone"; subtitle: "What games hear when they ask you to speak or blow"
        SegmentRow { objectName: "set_mic"; key: "snd_mic"; title: "Source"; options: [{ v: 0, t: "Off" }, { v: 1, t: "Sound file" }, { v: 2, t: "PC microphone" }]
            desc: Cfg.snd_mic === 2 ? (Mic.error || "The Windows default microphone. It is open only while a game runs or this page is shown.") : Cfg.snd_mic === 1 ? (Mic.error || "A WAV file, repeated") : "Only the blow key makes a sound" }
        SettingRow { visible: Cfg.snd_mic === 1; title: "Sound file"; desc: Mic.fileInfo || "No file chosen"
            Row { spacing: 8
                GlassButton { objectName: "btn_mic_restart"; visible: Mic.fileInfo !== ""; text: "From the start"; icon: "reset"; onClicked: Mic.restart() }
                GlassButton { objectName: "btn_mic_file"; text: "Choose"; icon: "folder"; onClicked: micDialog.open() } } }
        SliderRow { visible: Cfg.snd_mic !== 0; key: "snd_mic_gain"; title: "Input level"; from: 0; to: 4; step: 0.1; decimals: 1; suffix: "\u00d7" }
        SettingRow { title: "Level"; desc: Mic.live ? "The PC microphone is open" : "What the DS microphone hears now"
            ProgressLine { objectName: "mic_meter"; width: 240; height: 8; value: Mic.level } }
        SettingRow { title: "Blow"; desc: "Hold " + blowKey + " in a game. Change it under Controls."
            readonly property string blowKey: { var b = Pad.bindings; for (var i = 0; i < b.length; ++i) if (b[i].action === "blow") return [b[i].key, b[i].pad].filter(function (s) { return s }).join(" or ") || "the key you set"; return "" } }
    }
    FileDialog { id: micDialog; title: "Choose a sound for the microphone"; nameFilters: ["Sound files (*.wav)"]; onAccepted: Mic.chooseFile(selectedFile) }
    Binding { target: Mic; property: "preview"; value: true; when: page.visible }
}
