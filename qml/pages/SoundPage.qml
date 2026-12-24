import QtQuick
import "../components"

Scroll {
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
}
