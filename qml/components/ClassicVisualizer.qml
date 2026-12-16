import QtQuick

// Visualizer clásico (estilo Winamp): 32 bandas reales (FFT) en barras segmentadas
// verde -> amarillo -> rojo, con "picos" que se quedan un instante y caen por gravedad.
Item {
    id: root
    property var bands: Audio.spectrum
    readonly property int count: 32
    property int segments: 18          // filas de LED por barra
    property real gap: 2               // separación entre segmentos y entre barras
    property real padding: 14
    property bool playing: true

    clip: true

    // Picos: valor 0..1 y tiempo de retención por banda
    property var peaks: new Array(count).fill(0)
    property var holds: new Array(count).fill(0)

    FrameAnimation {
        running: root.visible && root.width > 0
        onTriggered: {
            const dt = frameTime
            const p = root.peaks.slice()
            const h = root.holds.slice()
            const b = root.bands
            for (let i = 0; i < root.count; ++i) {
                const v = b && b.length > i ? Math.ceil(b[i] * root.segments - 0.0001) / root.segments : 0
                if (v >= p[i]) {
                    p[i] = v
                    h[i] = 0.45                       // segundos que aguanta arriba
                } else if (h[i] > 0) {
                    h[i] -= dt
                } else {
                    p[i] = Math.max(0, p[i] - dt * 0.9)   // caída
                }
            }
            root.peaks = p
            root.holds = h
        }
    }

    // Fondo
    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: Theme.bg }
            GradientStop { position: 1.0; color: Theme.bgDeep }
        }
    }

    // Zona de barras
    Item {
        id: area
        anchors {
            fill: parent
            leftMargin: root.padding; rightMargin: root.padding
            topMargin: 14; bottomMargin: 12
        }
        readonly property real slot: width / root.count
        readonly property real rowH: height / root.segments

        Repeater {
            model: root.count
            Item {
                id: col
                readonly property real v: root.bands && root.bands.length > index
                    ? Math.ceil(root.bands[index] * root.segments - 0.0001) / root.segments : 0
                x: index * area.slot
                width: area.slot
                height: area.height

                // Barra: el degradado ocupa TODA la altura y se recorta según el nivel
                Item {
                    x: root.gap / 2
                    width: parent.width - root.gap
                    height: col.v * area.height
                    anchors.bottom: parent.bottom
                    clip: true
                    Rectangle {
                        width: parent.width
                        height: area.height
                        anchors.bottom: parent.bottom
                        gradient: Gradient {
                            GradientStop { position: 0.0;  color: Theme.danger }
                            GradientStop { position: 0.28; color: Theme.amber }
                            GradientStop { position: 0.55; color: "#C8F53A" }
                            GradientStop { position: 1.0;  color: Theme.mint }
                        }
                    }
                }

                // Pico
                Rectangle {
                    visible: root.peaks[index] > 0.001
                    x: root.gap / 2
                    width: parent.width - root.gap
                    height: Math.max(2, area.rowH - root.gap)
                    y: area.height - root.peaks[index] * area.height
                    color: Theme.text
                    opacity: 0.9
                }
            }
        }

        // Rejilla de huecos: líneas del color del fondo que "cortan" las barras en segmentos
        Repeater {
            model: root.segments + 1
            Rectangle {
                x: 0; width: area.width
                y: index * area.rowH - root.gap / 2
                height: root.gap
                color: Theme.bgDeep
                z: 2
            }
        }
    }

    // Línea base
    Rectangle {
        x: 0; width: parent.width
        y: parent.height - 2; height: 2
        color: Theme.alpha(Theme.cyan, 0.9)
    }
}
