import QtQuick

NeonFrame {
    id: root
    property string text: ""
    property bool primary: true
    signal clicked()

    implicitHeight: 54
    implicitWidth: 160
    fill: primary ? Theme.alpha(accent, 0.20) : Theme.panel
    intensity: press.pressed ? 1.0 : (primary ? 0.55 : 0.2)
    scale: press.pressed ? 0.97 : 1.0
    Behavior on scale { NumberAnimation { duration: 80 } }
    Behavior on intensity { NumberAnimation { duration: 120 } }

    Text {
        anchors.centerIn: parent
        text: root.text
        color: root.primary ? Theme.text : Theme.textDim
        font.family: Theme.display
        font.pixelSize: 13
        font.bold: true
        font.letterSpacing: 2
    }
    TapHandler { id: press; onTapped: root.clicked() }
}
