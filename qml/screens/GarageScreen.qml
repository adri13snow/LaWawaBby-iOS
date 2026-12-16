import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// GARAGE: tu colección. Las canciones se copian a la carpeta privada de la app al importarlas.
Item {
    id: root

    ColumnLayout {
        anchors {
            fill: parent
            topMargin: Theme.safeTop
            leftMargin: Theme.gutter; rightMargin: Theme.gutter
        }
        spacing: 14

        RowLayout {
            Layout.fillWidth: true
            ColumnLayout {
                spacing: 0
                Text { text: "GARAGE"; color: Theme.text; font.family: Theme.display; font.pixelSize: 26; font.bold: true; font.letterSpacing: 3 }
                Text {
                    text: Library.count === 1 ? "1 TRACK" : Library.count + " TRACKS"
                    color: Theme.mint; font.pixelSize: 10; font.letterSpacing: 4
                }
            }
            Item { Layout.fillWidth: true }
            Item {
                width: 44; height: 44
                Icon { anchors.centerIn: parent; name: "shuffle"; size: 22; color: Library.shuffle ? Theme.mint : Theme.textMute }
                TapHandler { onTapped: Library.shuffle = !Library.shuffle }
            }
        }

        NeonButton {
            Layout.fillWidth: true
            text: Library.importing ? "IMPORTING..." : "+  ADD MY MUSIC"
            accent: Theme.mint
            enabled: !Library.importing
            onClicked: Controller.pickMusic()
        }

        // Estado vacío
        ColumnLayout {
            visible: Library.count === 0
            Layout.fillWidth: true
            Layout.fillHeight: true
            Item { Layout.fillHeight: true }
            Text {
                Layout.alignment: Qt.AlignHCenter
                text: "EMPTY GARAGE"
                color: Theme.textMute
                font.family: Theme.display
                font.pixelSize: 16
                font.letterSpacing: 4
            }
            Text {
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredWidth: 260
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                text: "Import your songs (MP3, WAV, M4A, AAC, FLAC, OGG) and they will live here."
                color: Theme.textMute
                font.pixelSize: 11
            }
            Item { Layout.fillHeight: true }
        }

        ListView {
            id: list
            visible: Library.count > 0
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 8
            model: Library
            boundsBehavior: Flickable.StopAtBounds
            bottomMargin: 80      // deja espacio al mini-reproductor
            ScrollIndicator.vertical: ScrollIndicator {}

            delegate: NeonFrame {
                id: row
                required property int index
                required property string title
                readonly property bool current: index === Library.currentIndex
                width: ListView.view.width
                height: 62
                radius: 14
                accent: current ? Theme.cyan : Theme.violet
                intensity: current ? 0.5 : 0.04

                Text {
                    id: num
                    anchors { left: parent.left; leftMargin: 16; verticalCenter: parent.verticalCenter }
                    width: 26
                    text: (row.index + 1 < 10 ? "0" : "") + (row.index + 1)
                    color: row.current ? Theme.cyan : Theme.textMute
                    font.family: Theme.display
                    font.pixelSize: 12
                }
                Text {
                    anchors { left: num.right; leftMargin: 8; right: del.left; rightMargin: 8; verticalCenter: parent.verticalCenter }
                    text: row.title
                    elide: Text.ElideRight
                    color: row.current ? Theme.text : Theme.textDim
                    font.pixelSize: 14
                    font.bold: row.current
                }
                Item {
                    id: del
                    anchors { right: parent.right; rightMargin: 6; verticalCenter: parent.verticalCenter }
                    width: 46; height: 46
                    Icon { anchors.centerIn: parent; name: "close"; size: 16; color: Theme.textMute }
                    TapHandler { onTapped: confirm.askFor(row.index, row.title) }
                }
                // toda la fila menos el botón de borrar
                Item {
                    anchors { left: parent.left; top: parent.top; bottom: parent.bottom; right: del.left }
                    TapHandler { onTapped: { Controller.playIndex(row.index); Controller.go(Controller.pageDrive) } }
                }
            }
        }
    }

    // Confirmación de borrado (el archivo original del usuario no se toca: solo se borra la copia)
    Dialog {
        id: confirm
        property int row: -1
        property string name: ""
        function askFor(r, n) { row = r; name = n; open() }

        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(320, root.width - 40)
        modal: true
        title: "Remove from garage?"
        standardButtons: Dialog.Cancel | Dialog.Ok
        onAccepted: Library.remove(row)

        background: NeonFrame { accent: Theme.danger; intensity: 0.4; fill: Theme.panel }
        header: Text {
            padding: 16
            text: confirm.title
            color: Theme.text
            font.family: Theme.display
            font.pixelSize: 14
            font.bold: true
        }
        contentItem: Text {
            padding: 4
            text: confirm.name + "\nOnly the copy inside the app is deleted."
            color: Theme.textDim
            font.pixelSize: 12
            wrapMode: Text.Wrap
        }
    }
}
