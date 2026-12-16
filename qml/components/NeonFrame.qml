import QtQuick

// Marco con brillo neón barato: 3 anillos translúcidos en lugar de un shader de desenfoque.
Item {
    id: root
    property color accent: Theme.cyan
    property real radius: Theme.radius
    property real intensity: 0.4          // 0..1
    property color fill: Theme.panel
    property real borderWidth: 1.5
    default property alias content: inner.data

    Repeater {
        model: 3
        Rectangle {
            anchors.fill: parent
            anchors.margins: -(index + 1) * 3
            radius: root.radius + (index + 1) * 3
            color: "transparent"
            border.width: 3
            border.color: Theme.alpha(root.accent, root.intensity * 0.18 / (index + 1))
        }
    }
    Rectangle {
        anchors.fill: parent
        radius: root.radius
        color: root.fill
        border.width: root.borderWidth
        border.color: Theme.alpha(root.accent, 0.35 + 0.65 * root.intensity)
    }
    Item { id: inner; anchors.fill: parent }
}
