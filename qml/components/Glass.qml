import QtQuick

// Refractive panel. Samples the shared backdrop through the window position computed in the vertex
// shader, so it stays correct while moving or scaling. Do not put it inside an item with layer.enabled.
Item {
    id: root
    default property alias content: body.data
    property real radius: Theme.rWin
    property real depth: 0.8                 // 0 clear glass, 1 heavily frosted
    property real tintStrength: 0.55
    property color tint: Theme.glassTint
    property real lens: 34                   // rim displacement in px
    property real shadow: 1
    property real rim: 1
    property real pressed: 0
    property bool clear: false               // lets the desktop through; only for panels with nothing but the backdrop below
    readonly property real m: Math.max(30, Math.min(46, Math.min(width, height) * 0.8))   // room for the shadow: larger panels float higher
    ShaderEffect {
        x: -root.m; y: -root.m; width: root.width + 2 * root.m; height: root.height + 2 * root.m
        visible: Theme.blurSoft !== null && Theme.blurNone !== null && root.width > 0 && root.height > 0
        property var soft: Theme.blurSoft
        property var deep: Theme.blurDeep
        property var sharp: Theme.blurNone
        // behind the full menu the game is already out of focus, so its rim must not show a sharp picture
        property real crisp: Ui.inGame && App.menuOpen && !Ui.overlay ? 0 : 1
        property real radius: root.radius
        property real depth: root.depth
        property real lens: root.lens * Theme.glassAmount
        property size size: Qt.size(root.width, root.height)
        property size win: Qt.size(Theme.winW, Theme.winH)
        property color tint: Qt.rgba(root.tint.r, root.tint.g, root.tint.b, 1)
        property real tintA: Math.min(1, root.tintStrength + (1 - Math.min(1, Theme.glassAmount)) * 0.4)
        property point light: Theme.light
        property real margin: root.m
        property real dark: Theme.dark ? 1 : 0
        property real shadow: root.shadow * (Theme.dark || Ui.inGame ? 1 : 0.45)   // the light start screen has nothing dark behind it
        property real rim: root.rim
        property real pressed: root.pressed
        property real px: 1
        property real see: root.clear ? 1 : 0
        blending: true
        vertexShader: "qrc:/shaders/ui/glass.vert.qsb"
        fragmentShader: "qrc:/shaders/ui/glass.frag.qsb"
    }
    Item { id: body; anchors.fill: parent }
}
