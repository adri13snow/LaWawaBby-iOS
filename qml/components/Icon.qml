import QtQuick
import QtQuick.Shapes

// Iconos vectoriales (viewBox 24x24). No dependen de fuentes ni de emojis, que fallan en Android.
Item {
    id: root
    property string name: "play"      // play pause next prev shuffle plus close
    property color color: Theme.text
    property real size: 24
    width: size
    height: size

    readonly property var defs: ({
        "play":    { d: "M7 4 L20 12 L7 20 Z", filled: true },
        "pause":   { d: "M6 4 H10 V20 H6 Z M14 4 H18 V20 H14 Z", filled: true },
        "next":    { d: "M5 4 L15 12 L5 20 Z M17 4 H20 V20 H17 Z", filled: true },
        "prev":    { d: "M19 4 L9 12 L19 20 Z M7 4 H4 V20 H7 Z", filled: true },
        "shuffle": { d: "M3 7 H8 L16 17 H20 M3 17 H8 L16 7 H20 M17 14 L20 17 L17 20 M17 4 L20 7 L17 10", filled: false },
        "plus":    { d: "M12 5 V19 M5 12 H19", filled: false },
        "close":   { d: "M6 6 L18 18 M18 6 L6 18", filled: false }
    })
    readonly property var def: defs[name] || defs["play"]

    Shape {
        width: 24; height: 24
        scale: root.size / 24
        transformOrigin: Item.TopLeft
        preferredRendererType: Shape.GeometryRenderer
        ShapePath {
            fillColor: root.def.filled ? root.color : "transparent"
            strokeColor: root.def.filled ? "transparent" : root.color
            strokeWidth: root.def.filled ? 0 : 2
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin
            PathSvg { path: root.def.d }
        }
    }
}
