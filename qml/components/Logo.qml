import QtQuick
import QtQuick.Shapes

// The Duolume mark: two open panes sharing one light at the hinge.
Item {
    id: root
    property real size: 40
    property real spread: 1                 // 0 closed, 1 open (used by the splash)
    property color paneA: Theme.accent
    property color paneB: Theme.dark ? "#2d8e83" : "#39a89c"
    property color light: Theme.warm
    implicitWidth: size; implicitHeight: size
    Item {
        width: 64; height: 64; scale: root.size / 64; transformOrigin: Item.TopLeft
        Shape {
            width: 64; height: 64; preferredRendererType: Shape.CurveRenderer
            ShapePath { strokeWidth: -1; fillColor: root.paneA
                PathSvg { path: "M16 8h11a3 3 0 0 1 3 3v42a3 3 0 0 1-3 3h-11a11 11 0 0 1-11-11v-26a11 11 0 0 1 11-11z" } }
            ShapePath { strokeWidth: -1; fillColor: root.paneB
                PathSvg { path: "M37 8h11a11 11 0 0 1 11 11v26a11 11 0 0 1-11 11h-11a3 3 0 0 1-3-3v-42a3 3 0 0 1 3-3z" } }
        }
        Rectangle { width: 26 * root.spread; height: width; radius: width / 2; anchors.centerIn: parent; color: root.light }
    }
}
