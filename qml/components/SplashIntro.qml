import QtQuick

// Intro al abrir la app: burbujas con el logo que suben. Toca para saltarla.
Rectangle {
    id: root
    color: Theme.bg
    readonly property url bubble: "qrc:/qt/qml/LaWawaBby/assets/images/burbuja.png"

    function finish() { if (!leave.running) leave.start() }

    MouseArea { anchors.fill: parent; onClicked: root.finish() }   // tampoco deja tocar lo de debajo

    Repeater {
        model: 18
        Image {
            id: b
            property real t: 0                                   // 0 = abajo, 1 = arriba
            readonly property real spot: (index * 0.618) % 1     // reparte sin amontonar
            source: root.bubble
            width: 44 + ((index * 37) % 70); height: width
            x: spot * (root.width - width) + Math.sin(t * 7 + index) * 14
            y: root.height - t * (root.height + height)

            SequentialAnimation on t {
                PauseAnimation { duration: (b.index * 113) % 800 }
                NumberAnimation { to: 1; duration: 1300 + (b.index * 191) % 700; easing.type: Easing.InOutSine }
            }
            required property int index
        }
    }

    // burbuja grande central
    Image {
        anchors.centerIn: parent
        source: root.bubble
        width: Math.min(root.width * 0.72, 300); height: width
        scale: 0
        SequentialAnimation on scale {
            NumberAnimation { to: 1; duration: 700; easing.type: Easing.OutBack }
            NumberAnimation { to: 1.06; duration: 450; easing.type: Easing.InOutSine }
            NumberAnimation { to: 1; duration: 450; easing.type: Easing.InOutSine }
        }
    }

    Timer { interval: 2700; running: true; onTriggered: root.finish() }
    NumberAnimation {
        id: leave
        target: root; property: "opacity"; to: 0; duration: 350
        onFinished: root.visible = false
    }
}
