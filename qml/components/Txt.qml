import QtQuick

Text {
    property string role: "body"
    property string tone: "ink"
    readonly property var sizes: ({ display: 32, title: 22, heading: 16, body: 14, label: 13, caption: 12, mono: 12 })
    font.family: role === "mono" ? Theme.fontMono : (role === "display" || role === "title" ? Theme.fontDisplay : Theme.fontText)
    font.pixelSize: sizes[role] || 14
    font.weight: role === "display" || role === "title" || role === "heading" ? Font.DemiBold : (role === "label" ? Font.Medium : Font.Normal)
    font.letterSpacing: role === "display" ? -0.6 : (role === "title" ? -0.3 : 0)
    color: tone === "2" ? Theme.ink2 : tone === "3" ? Theme.ink3 : tone === "accent" ? Theme.accent : tone === "danger" ? Theme.danger : Theme.ink
    elide: wrapMode === Text.NoWrap ? Text.ElideRight : Text.ElideNone
    textFormat: Text.PlainText
    renderType: Text.QtRendering
}
