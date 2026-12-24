import QtQuick
SettingRow {
    id: r
    property var options: []
    Segmented {
        objectName: "ctl_" + r.key
        options: r.options; value: Cfg[r.key]
        stretch: implicitWidth > r.width
        width: Math.min(implicitWidth, r.width)
        onPicked: function (v) { Cfg[r.key] = v }
    }
}
