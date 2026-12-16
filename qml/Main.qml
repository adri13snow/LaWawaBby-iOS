import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs

ApplicationWindow {
    id: win
    visible: true
    // En el móvil, pantalla completa; en el ordenador, ventana normal.
    visibility: Qt.platform.os === "android" || Qt.platform.os === "ios"
        ? Window.FullScreen : Window.AutomaticVisibility
    width: 430
    height: 880
    minimumWidth: 340
    minimumHeight: 620
    title: "LaWawaBby"
    color: Theme.bg
    background: Rectangle { color: Theme.bg }

    // Fuente opcional: copia Orbitron-Bold.ttf en assets/fonts/ y se usará sola.
    FontLoader { id: displayFont; source: "qrc:/qt/qml/LaWawaBby/assets/fonts/Orbitron-Bold.ttf" }
    Binding {
        target: Theme
        property: "displayFamily"
        value: displayFont.status === FontLoader.Ready ? displayFont.name : ""
    }

    // Selector de música: el del sistema (Android SAF / iOS Files / escritorio).
    FileDialog {
        id: picker
        title: "Select your music"
        fileMode: FileDialog.OpenFiles
        // Android filtra por tipo MIME, no por extensión, y puede dejar los WAV en gris:
        // allí se muestran todos los archivos.
        // iOS (AVFoundation) no decodifica OGG, así que no se ofrece.
        nameFilters: Qt.platform.os === "android"
            ? ["All files (*)"]
            : Qt.platform.os === "ios"
              ? ["Audio (*.mp3 *.wav *.wave *.m4a *.aac *.flac)", "All files (*)"]
              : ["Audio (*.mp3 *.wav *.wave *.m4a *.aac *.flac *.ogg)", "All files (*)"]
        onAccepted: Controller.importPicked(selectedFiles)
    }
    Connections {
        target: Controller
        function onPickRequested() { picker.open() }
        function onImportDone(picked, added) {
            const why = Library.importReport()
            toast.show("Added " + added + " of " + picked + (why ? "\n" + why : ""), why ? 20000 : 4500)
        }
    }
    Connections {
        target: Library
        function onImportFailed(name) { toast.show("Could not import " + name) }
    }
    Connections {
        target: Audio
        function onErrorTextChanged() { if (Audio.errorText.length > 0) toast.show(Audio.errorText) }
    }

    StackLayout {
        anchors { fill: parent; bottomMargin: nav.height }
        currentIndex: Controller.page
        HomeScreen {}
        DriveScreen {}
        FxLabScreen {}
        GarageScreen {}
    }

    MiniPlayer {
        id: mini
        visible: Audio.title.length > 0 && Controller.page !== Controller.pageDrive
        anchors {
            left: parent.left; right: parent.right; bottom: nav.top
            leftMargin: 12; rightMargin: 12; bottomMargin: 10
        }
    }

    NavBar {
        id: nav
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
    }

    // Burbujas de entrada
    SplashIntro { anchors.fill: parent; z: 200 }

    // Aviso de importación, visible en cualquier pantalla
    Rectangle {
        anchors.fill: parent
        z: 90
        visible: Controller.importBusy
        color: Theme.alpha(Theme.bg, 0.88)
        MouseArea { anchors.fill: parent }
        Text {
            anchors.centerIn: parent
            text: "IMPORTING..."
            color: Theme.text
            font.family: Theme.display
            font.pixelSize: 20
            font.letterSpacing: 4
        }
    }

    // Aviso temporal
    Rectangle {
        id: toast
        property alias message: msg.text
        function show(t, ms) { msg.text = t; opacity = 1; hide.interval = ms || 4500; hide.restart() }
        anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: Theme.safeTop + 8 }
        width: Math.min(parent.width - 40, msg.implicitWidth + 32)
        height: msg.implicitHeight + 20
        radius: 12
        color: Theme.panelHi
        border.color: Theme.danger
        border.width: 1
        opacity: 0
        visible: opacity > 0
        z: 100
        Behavior on opacity { NumberAnimation { duration: 200 } }
        Text {
            id: msg
            anchors.centerIn: parent
            width: parent.width - 32
            color: Theme.text
            font.pixelSize: 12
            wrapMode: Text.Wrap
            horizontalAlignment: Text.AlignHCenter
        }
        Timer { id: hide; interval: 4500; onTriggered: toast.opacity = 0 }
    }
}
