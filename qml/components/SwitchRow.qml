import QtQuick
SettingRow {
    id: r
    GlassSwitch { objectName: "ctl_" + r.key; checked: Cfg[r.key] === true; onToggled: function (v) { Cfg[r.key] = v } }
}
