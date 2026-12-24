import QtQuick

Item {
    id: root
    property string title: ""
    property string desc: ""
    property string key: ""
    property string reason: ""               // non-empty: control disabled, reason shown instead of desc (" " = disabled, explained elsewhere on the page)
    property bool divider: true
    default property alias control: slot.data
    readonly property bool overridden: { void rev; return key !== "" && typeof CfgStore !== "undefined" && CfgStore && CfgStore.isOverridden ? CfgStore.isOverridden(key) === true : false }
    property int rev: 0
    Connections { target: typeof CfgStore !== "undefined" ? CfgStore : null; ignoreUnknownSignals: true
        function onChanged() { root.rev++ } }
    function resetValue() { if (overridden) CfgStore.reset(key) }
    readonly property real cw: slot.childrenRect.width
    property real want: 0                    // natural control width when the control stretches in the stacked layout
    readonly property bool stacked: width < (want > 0 ? want : cw) + 190
    width: parent ? parent.width : 400
    implicitHeight: (stacked ? texts.height + slot.height + 30 : Math.max(texts.height, slot.height) + 22)
    height: implicitHeight
    Rectangle { visible: root.divider; width: parent.width; height: 1; color: Theme.line; opacity: root.y > 4 ? 1 : 0 }
    HoverHandler { id: hh }
    Column {
        id: texts; y: root.stacked ? 11 : (root.height - height) / 2; spacing: 2
        width: root.stacked ? root.width : root.width - root.cw - 24
        Row {
            spacing: 6; width: parent.width
            Txt { id: tt; text: root.title; role: "body"; font.weight: Font.Medium; opacity: root.reason ? 0.6 : 1; width: Math.min(implicitWidth, parent.width - 44) }
            Rectangle { visible: root.overridden; width: 7; height: 7; radius: 4; color: Theme.warm; border.width: 1; border.color: Qt.rgba(0, 0, 0, 0.18); anchors.verticalCenter: parent.verticalCenter }
            IconButton { visible: root.overridden && root.reason === ""; size: 20; navLow: true; icon: "reset"; tip: "Back to the default"; anchors.verticalCenter: parent.verticalCenter
                onClicked: CfgStore.reset(root.key) }
        }
        Txt { visible: text !== ""; text: root.reason.trim() || root.desc; role: "caption"; tone: "2"; width: parent.width; wrapMode: Text.WordWrap; lineHeight: 1.1 }
    }
    Item {
        id: slot; enabled: root.reason === ""
        width: root.stacked ? root.width : childrenRect.width; height: childrenRect.height
        x: root.stacked ? 0 : root.width - width
        y: root.stacked ? texts.y + texts.height + 8 : (root.height - height) / 2
    }
}
