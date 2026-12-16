import QtQuick
import QtQuick.Layouts

// HOME: portada. Carretera animada, marca y acceso directo a conducir.
Item {
    id: root

    GridRoad {
        id: road
        anchors { top: parent.top; left: parent.left; right: parent.right }
        height: parent.height * 0.52
        speed: Audio.state === Audio.Playing ? 0.8 : 0.25
        level: Audio.pulse
    }
    // fundido hacia el fondo
    Rectangle {
        anchors { left: parent.left; right: parent.right; top: road.bottom; topMargin: -60 }
        height: 60
        gradient: Gradient {
            GradientStop { position: 0; color: "transparent" }
            GradientStop { position: 1; color: Theme.bg }
        }
    }

    // Marca
    Column {
        anchors { top: parent.top; topMargin: Theme.safeTop + 6; left: parent.left; leftMargin: Theme.gutter }
        spacing: 0
        Text {
            text: "LaWawaBby"
            color: Theme.text
            font.family: Theme.display
            font.pixelSize: 30
            font.bold: true
        }
    }
    NeonFrame {
        anchors { top: parent.top; topMargin: Theme.safeTop + 10; right: parent.right; rightMargin: Theme.gutter }
        width: 116; height: 30; radius: 9
        accent: Theme.violet
        intensity: 0.2
        Text {
            anchors.centerIn: parent
            text: "SASARECORDS"
            color: "#B58AFF"
            font.pixelSize: 9
            font.bold: true
            font.letterSpacing: 1.2
        }
    }

    ColumnLayout {
        anchors {
            top: road.bottom; topMargin: 6
            left: parent.left; right: parent.right; bottom: parent.bottom
            leftMargin: Theme.gutter; rightMargin: Theme.gutter; bottomMargin: 8
        }
        spacing: 14

        Text {
            Layout.alignment: Qt.AlignHCenter
            text: "NIGHT DRIVE"
            color: Theme.text
            font.family: Theme.display
            font.pixelSize: 32
            font.bold: true
            font.letterSpacing: 4
        }
        Text {
            Layout.alignment: Qt.AlignHCenter
            text: "YOUR MUSIC. YOUR WORLD."
            color: Theme.textDim
            font.pixelSize: 10
            font.letterSpacing: 4
        }

        NeonButton {
            Layout.fillWidth: true
            text: Library.count === 0 ? "ADD YOUR MUSIC" : "START DRIVE"
            accent: Theme.magenta
            onClicked: Controller.startDrive()
        }

        Text {
            visible: Library.count > 0
            text: "RECENT IN THE GARAGE"
            color: Theme.textMute
            font.pixelSize: 9
            font.letterSpacing: 3
        }
        Repeater {
            model: Math.min(3, Library.count)
            NeonFrame {
                Layout.fillWidth: true
                implicitHeight: 46
                radius: 12
                accent: index === Library.currentIndex ? Theme.cyan : Theme.violet
                intensity: index === Library.currentIndex ? 0.4 : 0.05
                Text {
                    anchors { left: parent.left; leftMargin: 16; right: parent.right; rightMargin: 16; verticalCenter: parent.verticalCenter }
                    text: Library.titleAt(index)
                    elide: Text.ElideRight
                    color: Theme.text
                    font.pixelSize: 13
                }
                TapHandler { onTapped: { Controller.playIndex(index); Controller.go(Controller.pageDrive) } }
            }
        }
        Item { Layout.fillHeight: true }
    }
}
