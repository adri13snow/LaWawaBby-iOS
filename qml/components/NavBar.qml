import QtQuick

Rectangle {
    id: root
    implicitHeight: Theme.navHeight + Theme.safeBottom
    color: Theme.alpha(Theme.bgDeep, 0.96)

    readonly property var tabs: [
        { label: "HOME", page: Controller.pageHome, accent: Theme.cyan },
        { label: "DRIVE", page: Controller.pageDrive, accent: Theme.magenta },
        { label: "FX LAB", page: Controller.pageFx, accent: Theme.violet },
        { label: "GARAGE", page: Controller.pageGarage, accent: Theme.mint }
    ]

    Rectangle { width: parent.width; height: 1; color: Theme.line }

    Row {
        anchors { top: parent.top; left: parent.left; right: parent.right }
        height: Theme.navHeight
        Repeater {
            model: root.tabs
            Item {
                readonly property bool on: Controller.page === modelData.page
                width: root.width / root.tabs.length
                height: Theme.navHeight

                Rectangle {   // barra superior neón
                    anchors { top: parent.top; horizontalCenter: parent.horizontalCenter }
                    width: parent.on ? parent.width * 0.5 : 0
                    height: 3
                    radius: 1.5
                    color: modelData.accent
                    Behavior on width { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
                }
                Text {
                    anchors.centerIn: parent
                    text: modelData.label
                    color: parent.on ? modelData.accent : Theme.textMute
                    font.family: Theme.display
                    font.pixelSize: 11
                    font.bold: true
                    font.letterSpacing: 2
                    Behavior on color { ColorAnimation { duration: 150 } }
                }
                TapHandler { onTapped: Controller.go(modelData.page) }
            }
        }
    }
}
