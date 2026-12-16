import QtQuick
import QtQuick.Effects

// Ecualizador "skyline": 32 barras reales (FFT) sobre el horizonte, con reflejo en el asfalto.
Item {
    id: root
    property var bands: Audio.spectrum
    property real maxHeight: 110
    readonly property int count: 32
    readonly property real baseY: maxHeight + 4        // línea base dentro de este Item
    implicitHeight: baseY + maxHeight * 0.45

    Item {
        id: bars
        anchors.fill: parent
        layer.enabled: Theme.glow
        layer.smooth: true

        Repeater {
            model: root.count
            Item {
                readonly property real v: root.bands && root.bands.length > index ? root.bands[index] : 0
                readonly property real slot: bars.width / root.count
                readonly property color tone: Theme.mix(Theme.cyan, Theme.magenta, index / (root.count - 1))
                x: index * slot
                width: slot
                height: bars.height

                Rectangle {   // barra
                    width: Math.max(2, parent.slot - 3)
                    height: 3 + parent.v * root.maxHeight
                    x: 1.5
                    y: root.baseY - height
                    radius: 1.5
                    color: parent.tone
                }
                Rectangle {   // reflejo
                    width: Math.max(2, parent.slot - 3)
                    height: (3 + parent.v * root.maxHeight) * 0.45
                    x: 1.5
                    y: root.baseY + 2
                    radius: 1.5
                    opacity: 0.22
                    color: parent.tone
                }
            }
        }
    }

    // Brillo: copia desenfocada detrás de las barras nítidas
    MultiEffect {
        visible: Theme.glow
        source: bars
        anchors.fill: bars
        blurEnabled: true
        blurMax: 28
        blur: 0.75
        brightness: 0.35
        z: -1
    }
}
