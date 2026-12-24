import QtQuick
import "../components"

// Compact live controls for Replay.cam.
Column {
    id: insp
    spacing: 2
    signal edited()
    component CamRow: Item {
        id: r
        property string label
        property string prop
        property real from: 0
        property real to: 1
        property real neutral: 0
        property int digits: 2
        property string unit
        readonly property real current: Replay.cam && Replay.cam[prop] !== undefined ? Replay.cam[prop] : neutral
        width: insp.width; height: 32
        Text { id: l; width: 80; anchors.verticalCenter: parent.verticalCenter; text: r.label; color: Theme.ink; font.family: Theme.fontText; font.pixelSize: 13; elide: Text.ElideRight }
        GlassSlider {
            anchors { left: l.right; right: parent.right; leftMargin: 4; verticalCenter: parent.verticalCenter }
            from: r.from; to: r.to; value: r.current; decimals: r.digits; suffix: r.unit
            step: r.digits === 0 ? 1 : 0.01
            Accessible.name: r.label
            onMoved: (v) => { Replay.freeCamera = true; Replay.cam[r.prop] = v; insp.edited() }
        }
        TapHandler { acceptedButtons: Qt.RightButton; onTapped: { Replay.cam[r.prop] = r.neutral; insp.edited() } }
    }
    CamRow { label: "Zoom"; prop: "zoom"; from: 0.25; to: 4; neutral: 1; unit: "×" }
    CamRow { label: "Perspective"; prop: "perspective"; from: -1; to: 1 }
    CamRow { label: "Turn"; prop: "yaw"; from: -180; to: 180; digits: 0; unit: "°" }
    CamRow { label: "Tilt"; prop: "pitch"; from: -89; to: 89; digits: 0; unit: "°" }
    CamRow { label: "Roll"; prop: "roll"; from: -180; to: 180; digits: 0; unit: "°" }
    CamRow { label: "Pan across"; prop: "panX"; from: -2; to: 2 }
    CamRow { label: "Pan up"; prop: "panY"; from: -2; to: 2 }
    CamRow { label: "Dolly"; prop: "dolly"; from: -5; to: 5 }
}
