import QtQuick
import QtQuick.Shapes

// La carretera: cielo, sol retro, horizonte y rejilla en perspectiva que avanza.
// `speed` controla la velocidad de avance; `level` (0..1) hace latir el sol con los graves.
Item {
    id: root
    property real speed: 0.3
    property real level: 0
    readonly property real horizon: height * 0.62
    property real phase: 0
    clip: true

    FrameAnimation {
        running: root.visible && root.width > 0
        onTriggered: root.phase = (root.phase + frameTime * root.speed * 0.5) % 1.0
    }

    // Cielo
    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: Theme.bg }
            GradientStop { position: 0.55; color: "#14083A" }
            GradientStop { position: 0.62; color: "#3A0F5C" }
            GradientStop { position: 1.0; color: "#3A0F5C" }
        }
    }

    // Sol (la mitad inferior queda tapada por el suelo)
    Item {
        id: sun
        readonly property real r: Math.min(root.width * 0.30, root.horizon * 0.62)
        width: r * 2
        height: r * 2
        x: (root.width - width) / 2
        y: root.horizon - height * 0.58
        scale: 1.0 + root.level * 0.07
        transformOrigin: Item.Center

        Rectangle {
            anchors.fill: parent
            radius: width / 2
            gradient: Gradient {
                GradientStop { position: 0.0; color: Theme.amber }
                GradientStop { position: 0.55; color: Theme.magenta }
                GradientStop { position: 1.0; color: Theme.violet }
            }
        }
        // Franjas horizontales que "cortan" el sol (más gruesas hacia abajo)
        Repeater {
            model: 6
            Rectangle {
                width: sun.width
                height: 2 + index * 2.2
                y: sun.height * (0.46 + index * 0.085)
                color: "#220A44"
            }
        }
    }

    // Halo del horizonte
    Rectangle {
        x: 0; width: root.width
        y: root.horizon - 26; height: 26
        gradient: Gradient {
            GradientStop { position: 0.0; color: "transparent" }
            GradientStop { position: 1.0; color: Theme.alpha(Theme.magenta, 0.35) }
        }
    }

    // Suelo
    Rectangle {
        x: 0; width: root.width
        y: root.horizon; height: root.height - root.horizon
        color: Theme.bgDeep
    }

    // Líneas horizontales: se acercan con perspectiva (y ~ t^2.2)
    Repeater {
        model: 11
        Rectangle {
            readonly property real t: ((index + root.phase) / 11)
            readonly property real tp: Math.pow(t, 2.2)
            x: 0; width: root.width
            y: root.horizon + (root.height - root.horizon) * tp
            height: 1 + 2.5 * tp
            color: Theme.alpha(Theme.magenta, 0.15 + 0.75 * tp)
        }
    }

    // Líneas que convergen en el punto de fuga
    Shape {
        anchors.fill: parent
        preferredRendererType: Shape.GeometryRenderer
        ShapePath {
            strokeColor: Theme.alpha(Theme.cyan, 0.55)
            strokeWidth: 1.2
            fillColor: "transparent"
            PathMultiline {
                paths: {
                    const out = []
                    const cx = root.width / 2, step = root.width * 0.2
                    for (let k = -7; k <= 7; ++k)
                        out.push([Qt.point(cx, root.horizon), Qt.point(cx + k * step, root.height)])
                    return out
                }
            }
        }
    }

    // Línea de horizonte
    Rectangle {
        x: 0; width: root.width
        y: root.horizon - 1; height: 2
        color: Theme.alpha(Theme.cyan, 0.9)
    }
}
