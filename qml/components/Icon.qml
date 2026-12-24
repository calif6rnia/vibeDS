import QtQuick
import QtQuick.Shapes

Item {
    id: root
    property string name: ""
    property real size: 20
    property color color: Theme.ink
    property bool filled: false
    property real stroke: 1.75
    implicitWidth: size; implicitHeight: size
    Shape {
        width: 24; height: 24
        scale: root.size / 24
        transformOrigin: Item.TopLeft
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeColor: root.color
            strokeWidth: root.stroke * (24 / Math.max(root.size, 20)) * (Math.max(root.size, 20) / 24)
            fillColor: root.filled ? root.color : "transparent"
            capStyle: ShapePath.RoundCap; joinStyle: ShapePath.RoundJoin
            PathSvg { path: IconData.paths[root.name] || "" }
        }
    }
}
