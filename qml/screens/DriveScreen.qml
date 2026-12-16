import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// DRIVE: pantalla principal de escucha. El horizonte baila con el espectro real del audio.
Item {
    id: root
    readonly property bool hasTrack: Audio.title.length > 0
    readonly property bool playing: Audio.state === Audio.Playing

    // Zona del visualizador: radial por defecto. Toca para alternar con el osciloscopio.
    Item {
        id: road
        property bool radial: true
        anchors { top: parent.top; left: parent.left; right: parent.right }
        height: parent.height * 0.38

        RadialVisualizer {
            anchors.fill: parent
            visible: road.radial
            playing: root.playing
            opacity: root.hasTrack ? 1 : 0.3
            Behavior on opacity { NumberAnimation { duration: 250 } }
        }
        // Solo existe mientras se ve: oculto seguía pidiendo repintar su Canvas con cada señal de audio
        Loader {
            anchors.fill: parent
            active: !road.radial
            sourceComponent: Oscilloscope { playing: root.playing }
        }
        TapHandler { onTapped: road.radial = !road.radial }
    }

    // Halo global cuando hay efectos activos
    Rectangle {
        anchors.fill: road
        color: "transparent"
        border.width: 3
        border.color: Theme.alpha(Theme.violet, Controller.fxAmount * 0.55)
        Behavior on border.color { ColorAnimation { duration: 120 } }
    }

    // Estado sin pista
    Column {
        visible: !root.hasTrack
        anchors { horizontalCenter: parent.horizontalCenter; verticalCenter: road.verticalCenter }
        spacing: 6
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: "NO SIGNAL"
            color: Theme.text
            font.family: Theme.display
            font.pixelSize: 22
            font.bold: true
            font.letterSpacing: 5
        }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: "Add music to start the drive"
            color: Theme.textDim
            font.pixelSize: 11
            font.letterSpacing: 1
        }
    }

    ColumnLayout {
        anchors {
            top: road.bottom; topMargin: 14
            left: parent.left; right: parent.right; bottom: parent.bottom
            leftMargin: Theme.gutter; rightMargin: Theme.gutter; bottomMargin: 8
        }
        spacing: 10

        Text {
            text: Audio.state === Audio.Loading ? "DECODING  " + Math.round(Audio.loadProgress * 100) + "%"
                : root.playing ? "NOW DRIVING" : "READY"
            color: Theme.cyan
            font.pixelSize: 10
            font.letterSpacing: 3
        }
        Text {
            Layout.fillWidth: true
            text: root.hasTrack ? Audio.title : "—"
            color: Theme.text
            font.family: Theme.display
            font.pixelSize: 20
            font.bold: true
            elide: Text.ElideRight
        }
        Text {
            Layout.fillWidth: true
            visible: Audio.errorText.length > 0
            text: Audio.errorText
            color: Theme.danger
            font.pixelSize: 11
            wrapMode: Text.Wrap
        }

        WaveSeek {
            Layout.fillWidth: true
            Layout.preferredHeight: 56
            opacity: root.hasTrack && Audio.state !== Audio.Loading ? 1 : 0.35
        }
        RowLayout {
            Layout.fillWidth: true
            Text { text: Theme.fmtTime(Audio.position); color: Theme.textDim; font.pixelSize: 10 }
            Item { Layout.fillWidth: true }
            Text { text: Audio.duration > 0 ? Theme.fmtTime(Audio.duration) : "0:00"; color: Theme.textDim; font.pixelSize: 10 }
        }

        // Transporte
        RowLayout {
            Layout.alignment: Qt.AlignHCenter
            spacing: 22

            Item {
                width: 44; height: 44
                Icon { anchors.centerIn: parent; name: "shuffle"; size: 22; color: Library.shuffle ? Theme.mint : Theme.textMute }
                TapHandler { onTapped: Library.shuffle = !Library.shuffle }
            }
            Item {
                width: 48; height: 48
                Icon { anchors.centerIn: parent; name: "prev"; size: 26; color: Theme.text }
                TapHandler { onTapped: Controller.previous() }
            }
            NeonFrame {
                width: 72; height: 72; radius: 36
                accent: Theme.magenta
                fill: Theme.alpha(Theme.magenta, 0.22)
                intensity: root.playing ? 0.8 : 0.35
                scale: playTap.pressed ? 0.94 : 1
                Behavior on scale { NumberAnimation { duration: 80 } }
                Icon {
                    anchors.centerIn: parent
                    name: root.playing ? "pause" : "play"
                    size: 30
                    color: Theme.text
                }
                TapHandler {
                    id: playTap
                    onTapped: root.hasTrack ? Audio.togglePlay() : Controller.pickMusic()
                }
            }
            Item {
                width: 48; height: 48
                Icon { anchors.centerIn: parent; name: "next"; size: 26; color: Theme.text }
                TapHandler { onTapped: Controller.next() }
            }
            Item {
                width: 44; height: 44
                Icon { anchors.centerIn: parent; name: "plus"; size: 22; color: Theme.cyan }
                TapHandler { onTapped: Controller.pickMusic() }
            }
        }

        // Volumen + atajo de frenado
        RowLayout {
            Layout.fillWidth: true
            spacing: 12
            Text { text: "VOL"; color: Theme.textMute; font.pixelSize: 9; font.letterSpacing: 2 }
            Slider {
                id: vol
                Layout.fillWidth: true
                from: 0; to: 1
                value: Audio.volume
                onMoved: Audio.volume = value
                background: Rectangle {
                    x: vol.leftPadding; y: vol.topPadding + vol.availableHeight / 2 - 2
                    width: vol.availableWidth; height: 4; radius: 2
                    color: Theme.line
                    Rectangle { width: vol.visualPosition * parent.width; height: parent.height; radius: 2; color: Theme.cyan }
                }
                handle: Rectangle {
                    x: vol.leftPadding + vol.visualPosition * (vol.availableWidth - width)
                    y: vol.topPadding + vol.availableHeight / 2 - height / 2
                    width: 20; height: 20; radius: 10
                    color: Theme.panelHi; border.width: 2; border.color: Theme.cyan
                }
            }
            Text { text: Math.round(Audio.volume * 100) + "%"; color: Theme.textDim; font.pixelSize: 10; Layout.preferredWidth: 32 }
        }
        HoldPad {
            Layout.fillWidth: true
            Layout.preferredHeight: 56
            label: "HOLD TO BRAKE"
            hint: "tape stop — release to speed up"
            accent: Theme.amber
            onActiveChanged: Controller.brakeHeld = active
        }
        // Salida de audio: toca para cambiar (útil con auriculares Bluetooth)
        NeonFrame {
            Layout.fillWidth: true
            implicitHeight: 38
            radius: 10
            accent: Theme.cyan
            intensity: 0.15
            Text {
                anchors { left: parent.left; leftMargin: 12; right: arrow.left; rightMargin: 8; verticalCenter: parent.verticalCenter }
                text: "OUTPUT  " + (Audio.outputs.length > 0 && Audio.outputIndex >= 0 ? Audio.outputs[Audio.outputIndex] : "-")
                elide: Text.ElideRight
                color: Theme.cyan
                font.pixelSize: 11
                font.letterSpacing: 1
            }
            Text {
                id: arrow
                anchors { right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter }
                text: Audio.outputs.length > 1 ? "TAP TO CHANGE" : ""
                color: Theme.textMute
                font.pixelSize: 8
                font.letterSpacing: 1
            }
            TapHandler {
                onTapped: if (Audio.outputs.length > 1)
                    Audio.outputIndex = (Audio.outputIndex + 1) % Audio.outputs.length
            }
        }

        // Diagnóstico de audio (útil mientras se prueba; se puede ocultar con visible: false)
        Text {
            Layout.fillWidth: true
            text: Audio.info
            color: Theme.textMute
            font.pixelSize: 9
            wrapMode: Text.Wrap
        }
        Item { Layout.fillHeight: true }
    }
}
