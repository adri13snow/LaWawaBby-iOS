import QtQuick

// Reproductor compacto: visible en todas las pantallas excepto DRIVE.
NeonFrame {
    id: root
    accent: Theme.magenta
    intensity: Audio.state === Audio.Playing ? 0.45 : 0.1
    implicitHeight: 58
    radius: 14

    Rectangle {   // progreso
        x: 10; y: root.height - 4
        width: (root.width - 20) * (Audio.duration > 0 ? Audio.position / Audio.duration : 0)
        height: 2; radius: 1
        color: Theme.cyan
    }

    Column {
        anchors { left: parent.left; leftMargin: 16; right: playBtn.left; rightMargin: 10; verticalCenter: parent.verticalCenter }
        spacing: 2
        Text {
            width: parent.width
            text: Audio.title
            elide: Text.ElideRight
            color: Theme.text
            font.pixelSize: 13
            font.bold: true
        }
        Text {
            text: Audio.state === Audio.Loading ? "DECODING " + Math.round(Audio.loadProgress * 100) + "%"
                : Audio.state === Audio.Playing ? "NOW DRIVING" : "PAUSED"
            color: Theme.cyan
            font.pixelSize: 9
            font.letterSpacing: 2
        }
    }

    Item {
        id: playBtn
        anchors { right: parent.right; rightMargin: 8; verticalCenter: parent.verticalCenter }
        width: 44; height: 44
        Icon {
            anchors.centerIn: parent
            name: Audio.state === Audio.Playing ? "pause" : "play"
            color: Theme.text
            size: 22
        }
        TapHandler { onTapped: Audio.togglePlay() }
    }

    // Zona táctil de "abrir DRIVE": excluye el botón de play para que no se disparen ambos.
    Item {
        anchors { left: parent.left; top: parent.top; bottom: parent.bottom; right: playBtn.left }
        TapHandler { onTapped: Controller.go(Controller.pageDrive) }
    }
}
