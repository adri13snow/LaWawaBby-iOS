import QtQuick

// Pad momentáneo: el efecto vive mientras mantienes el dedo (multitáctil: se pueden pulsar varios a la vez).
NeonFrame {
    id: root
    property string label: ""
    property string hint: ""
    readonly property bool active: touch.pressed

    implicitHeight: 84
    fill: active ? Theme.alpha(accent, 0.30) : Theme.panel
    intensity: active ? 1.0 : 0.18
    scale: active ? 1.04 : 1.0
    Behavior on scale { NumberAnimation { duration: 90 } }
    Behavior on intensity { NumberAnimation { duration: 140 } }
    Behavior on fill { ColorAnimation { duration: 100 } }

    Column {
        anchors.centerIn: parent
        spacing: 4
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: root.label
            color: root.active ? Theme.text : Theme.alpha(root.accent, 0.95)
            font.family: Theme.display
            font.pixelSize: 13
            font.bold: true
            font.letterSpacing: 2
        }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: root.hint
            color: Theme.textMute
            font.pixelSize: 9
            font.letterSpacing: 1
        }
    }
    TapHandler { id: touch; gesturePolicy: TapHandler.ReleaseWithinBounds }
}
