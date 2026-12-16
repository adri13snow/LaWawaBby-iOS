import QtQuick
import QtQuick.Controls

// Fader vertical neón. `bipolar` rellena desde el centro (para filtro, graves...).
Item {
    id: root
    property real from: 0
    property real to: 1
    property real value: 0
    property bool bipolar: false
    property color accent: Theme.cyan
    property string label: ""
    property string valueText: ""
    signal moved(real v)

    implicitWidth: 56
    implicitHeight: 190

    Slider {
        id: s
        orientation: Qt.Vertical
        anchors { top: parent.top; bottom: caption.top; bottomMargin: 6; horizontalCenter: parent.horizontalCenter }
        width: 48
        from: root.from
        to: root.to
        value: root.value
        onMoved: root.moved(value)

        background: Rectangle {
            id: rail
            x: s.leftPadding + s.availableWidth / 2 - width / 2
            y: s.topPadding
            width: 6
            height: s.availableHeight
            radius: 3
            color: Theme.line

            Rectangle {
                readonly property real zeroPos: (0 - root.from) / (root.to - root.from)
                readonly property real hy: s.visualPosition * rail.height
                readonly property real zy: (1 - zeroPos) * rail.height
                width: rail.width
                radius: 3
                color: root.accent
                y: root.bipolar ? Math.min(hy, zy) : hy
                height: root.bipolar ? Math.abs(hy - zy) : rail.height - hy
            }
        }
        handle: Rectangle {
            x: s.leftPadding + s.availableWidth / 2 - width / 2
            y: s.topPadding + s.visualPosition * (s.availableHeight - height)
            width: 28; height: 28; radius: 14
            color: s.pressed ? root.accent : Theme.panelHi
            border.width: 2
            border.color: root.accent
            Rectangle {   // halo
                anchors.centerIn: parent
                width: parent.width + 10; height: width; radius: width / 2
                color: "transparent"
                border.width: 4
                border.color: Theme.alpha(root.accent, s.pressed ? 0.30 : 0.12)
            }
        }
    }

    Column {
        id: caption
        anchors { bottom: parent.bottom; horizontalCenter: parent.horizontalCenter }
        spacing: 2
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: root.label
            color: root.accent
            font.family: Theme.display
            font.pixelSize: 10
            font.bold: true
            font.letterSpacing: 1.5
        }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: root.valueText
            color: Theme.textDim
            font.pixelSize: 10
        }
    }
}
