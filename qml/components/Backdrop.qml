import QtQuick

// Owns the one shared blurred copy of whatever is behind the interface.
Item {
    id: root
    default property alias content: stage.data
    property alias stage: stage
    property alias deepTexture: deep
    property bool active: true            // false when no glass is visible: skips all blur work
    Item { id: stage; anchors.fill: parent }

    readonly property size q: Qt.size(Math.max(16, Math.ceil(width / 4)), Math.max(16, Math.ceil(height / 4)))
    readonly property size e: Qt.size(Math.max(16, Math.ceil(width / 10)), Math.max(16, Math.ceil(height / 10)))

    ShaderEffectSource { id: grab; sourceItem: stage; live: root.active; visible: false; smooth: true
        textureSize: Qt.size(root.q.width * 2, root.q.height * 2); width: 1; height: 1; mipmap: true }
    ShaderEffect { id: h1; visible: false; width: root.q.width; height: root.q.height
        property var source: grab; property vector2d dir: Qt.vector2d(0.55 / root.q.width, 0); fragmentShader: "qrc:/shaders/ui/blur.frag.qsb" }
    ShaderEffectSource { id: h1s; sourceItem: h1; visible: false; smooth: true; live: root.active; textureSize: root.q; width: 1; height: 1 }
    ShaderEffect { id: v1; visible: false; width: root.q.width; height: root.q.height
        property var source: h1s; property vector2d dir: Qt.vector2d(0, 0.55 / root.q.height); fragmentShader: "qrc:/shaders/ui/blur.frag.qsb" }
    ShaderEffectSource { id: soft; sourceItem: v1; visible: false; smooth: true; live: root.active; textureSize: root.q; width: 1; height: 1 }
    ShaderEffect { id: h2; visible: false; width: root.e.width; height: root.e.height
        property var source: soft; property vector2d dir: Qt.vector2d(1.0 / root.e.width, 0); fragmentShader: "qrc:/shaders/ui/blur.frag.qsb" }
    ShaderEffectSource { id: h2s; sourceItem: h2; visible: false; smooth: true; live: root.active; textureSize: root.e; width: 1; height: 1 }
    ShaderEffect { id: v2; visible: false; width: root.e.width; height: root.e.height
        property var source: h2s; property vector2d dir: Qt.vector2d(0, 1.0 / root.e.height); fragmentShader: "qrc:/shaders/ui/blur.frag.qsb" }
    ShaderEffectSource { id: deep; sourceItem: v2; visible: false; smooth: true; live: root.active; textureSize: root.e; width: 1; height: 1 }

    Binding { target: Theme; property: "blurSoft"; value: soft }
    Binding { target: Theme; property: "blurDeep"; value: deep }
    Binding { target: Theme; property: "blurNone"; value: grab }
    Binding { target: Theme; property: "winW"; value: Math.max(1, root.width) }
    Binding { target: Theme; property: "winH"; value: Math.max(1, root.height) }
}
