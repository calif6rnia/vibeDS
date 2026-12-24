import QtQuick
SettingRow {
    id: r
    property real from: 0
    property real to: 1
    property real step: 0.01
    property int decimals: 2
    property string suffix: ""
    property var format: null
    property real controlWidth: 260
    want: controlWidth
    GlassSlider {
        objectName: "ctl_" + r.key
        onAccepted: r.resetValue()           // Enter or A puts a changed value back
        width: r.stacked ? r.width : r.controlWidth; from: r.from; to: r.to; step: r.step; decimals: r.decimals; suffix: r.suffix; format: r.format
        value: Cfg[r.key] !== undefined ? Number(Cfg[r.key]) : r.from
        onMoved: function (v) { Cfg[r.key] = v }
    }
}
