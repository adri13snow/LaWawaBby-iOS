import QtQuick

// Pad XY: X = filtro DJ (izquierda paso-bajo, derecha paso-alto), Y = reverb.
// Mientras el dedo está encima manda; al soltar vuelve al centro con efecto muelle (ver Controller).
NeonFrame {
    id: root
    accent: Theme.magenta
    intensity: Controller.xyActive ? 0.9 : 0.25
    Behavior on intensity { NumberAnimation { duration: 150 } }

    // posición del punto derivada SIEMPRE del Controller (así también se ve el muelle)
    readonly property real dotX: (Controller.xyX + 1) / 2 * width
    readonly property real dotY: (1 - Controller.xyY) * height

    // rejilla
    Repeater {
        model: 7
        Rectangle { x: (index + 1) * root.width / 8; width: 1; height: root.height; color: Theme.alpha(Theme.violet, 0.18) }
    }
    Repeater {
        model: 5
        Rectangle { y: (index + 1) * root.height / 6; height: 1; width: root.width; color: Theme.alpha(Theme.violet, 0.18) }
    }
    Rectangle { x: root.width / 2; width: 1; height: root.height; color: Theme.alpha(Theme.cyan, 0.35) }

    // retícula
    Rectangle { x: root.dotX - 0.5; width: 1; height: root.height; color: Theme.alpha(Theme.magenta, 0.5); visible: Controller.xyActive }
    Rectangle { y: root.dotY - 0.5; height: 1; width: root.width; color: Theme.alpha(Theme.magenta, 0.5); visible: Controller.xyActive }

    // punto
    Rectangle {
        x: Theme.clamp(root.dotX - width / 2, 0, root.width - width)
        y: Theme.clamp(root.dotY - height / 2, 0, root.height - height)
        width: 30; height: 30; radius: 15
        color: Theme.alpha(Theme.magenta, Controller.xyActive ? 0.9 : 0.35)
        border.width: 2
        border.color: Theme.text
        Rectangle {
            anchors.centerIn: parent
            width: parent.width + 18; height: width; radius: width / 2
            color: "transparent"
            border.width: 6
            border.color: Theme.alpha(Theme.magenta, Controller.xyActive ? 0.25 : 0.08)
        }
    }

    // etiquetas
    Text { x: 10; y: root.height - 22; text: "< LOW-PASS"; color: Theme.textMute; font.pixelSize: 9; font.letterSpacing: 1.5 }
    Text { x: root.width - width - 10; y: root.height - 22; text: "HIGH-PASS >"; color: Theme.textMute; font.pixelSize: 9; font.letterSpacing: 1.5 }
    Text { x: 10; y: 8; text: "^ REVERB"; color: Theme.textMute; font.pixelSize: 9; font.letterSpacing: 1.5 }
    Text {
        anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: 8 }
        text: Controller.xyActive ? "" : "TOUCH & HOLD"
        color: Theme.alpha(Theme.magenta, 0.55)
        font.pixelSize: 9
        font.letterSpacing: 3
    }

    PointHandler {
        id: touch
        onActiveChanged: {
            if (active) Controller.xyActive = true
            else Controller.releaseXY()
        }
        onPointChanged: {
            if (!active) return
            const p = point.position
            Controller.xyX = Theme.clamp(p.x / root.width * 2 - 1, -1, 1)
            Controller.xyY = Theme.clamp(1 - p.y / root.height, 0, 1)
        }
    }
}
