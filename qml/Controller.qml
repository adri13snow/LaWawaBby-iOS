pragma Singleton
import QtQuick

// Controlador de la app: navegación, cola de reproducción y mezcla de efectos.
//
// Los efectos tienen tres capas que se SUMAN en un único sitio (los Binding de abajo):
//   1. base*     -> faders y presets (estado "permanente")
//   2. xy*       -> pad XY (solo mientras el dedo está encima, vuelve con muelle)
//   3. pads      -> TUNNEL / ECHO THROW / BRAKE (momentáneos, mientras se mantienen)
// Así ninguna pantalla pelea con otra por escribir en Audio.*.
Item {
    id: c

    // ------------------------------------------------------------ navegación
    readonly property int pageHome: 0
    readonly property int pageDrive: 1
    readonly property int pageFx: 2
    readonly property int pageGarage: 3
    property int page: pageHome
    signal pickRequested()

    function go(p) { page = p }
    function pickMusic() { pickRequested() }

    // ------------------------------------------------------------ reproducción
    property bool autoPlay: false

    function playIndex(i) {
        if (i < 0 || i >= Library.count) return
        Library.currentIndex = i
        autoPlay = true
        Audio.load(Library.pathAt(i), Library.titleAt(i))
    }
    function next() { playIndex(Library.nextIndex()) }
    function previous() {
        if (Audio.position > 3000) Audio.seek(0)
        else playIndex(Library.previousIndex())
    }
    function startDrive() {
        if (Library.count === 0) { pickMusic(); return }
        if (Audio.title.length === 0) playIndex(Library.currentIndex >= 0 ? Library.currentIndex : 0)
        go(pageDrive)
    }
    property bool importBusy: false
    property var pendingUrls: []
    signal importDone(int picked, int added)

    // La copia bloquea la interfaz: se espera un momento para que el aviso llegue a pintarse
    // (al volver del selector de Android la app aún no se está dibujando).
    function importPicked(urls) {
        pendingUrls = Array.from(urls)
        importBusy = true
        importTimer.restart()
    }
    Timer { id: importTimer; interval: 300; onTriggered: c.runImport() }

    function runImport() {
        const urls = pendingUrls
        const before = Library.count
        const added = Library.importFiles(urls)
        importBusy = false
        importDone(urls.length, added)
        if (added > 0 && Audio.state !== Audio.Playing) playIndex(before)
        if (added > 0) go(pageDrive)
    }

    property Connections _audio: Connections {
        target: Audio
        function onStateChanged() {
            if (Audio.state === Audio.Ready && c.autoPlay) {
                c.autoPlay = false
                Audio.play()
            } else if (Audio.state === Audio.Idle) {
                c.autoPlay = false
            }
        }
        function onFinished() { c.next() }
    }

    // ------------------------------------------------------------ efectos: capa 1 (faders/presets)
    property real baseFilter: 0      // -1..1
    property real baseEcho: 0        // 0..1
    property real baseReverb: 0      // 0..1
    property real baseBass: 0        // dB -6..12
    property real baseWidth: 1       // 0..2
    property bool smoothBases: false // animar al aplicar presets (no al arrastrar faders)

    Behavior on baseFilter { enabled: c.smoothBases; NumberAnimation { duration: 450; easing.type: Easing.OutCubic } }
    Behavior on baseEcho { enabled: c.smoothBases; NumberAnimation { duration: 450; easing.type: Easing.OutCubic } }
    Behavior on baseReverb { enabled: c.smoothBases; NumberAnimation { duration: 450; easing.type: Easing.OutCubic } }
    Behavior on baseBass { enabled: c.smoothBases; NumberAnimation { duration: 450; easing.type: Easing.OutCubic } }
    Behavior on baseWidth { enabled: c.smoothBases; NumberAnimation { duration: 450; easing.type: Easing.OutCubic } }

    Timer { id: smoothOff; interval: 520; onTriggered: c.smoothBases = false }

    readonly property var presets: [
        { name: "CLEAN",     filter: 0,     echo: 0,    reverb: 0,    bass: 0, width: 1.0 },
        { name: "HIGHWAY",   filter: 0,     echo: 0,    reverb: 0.08, bass: 6, width: 1.2 },
        { name: "TUNNEL",    filter: -0.35, echo: 0.10, reverb: 0.65, bass: 3, width: 1.3 },
        { name: "NEON",      filter: 0.10,  echo: 0.38, reverb: 0.28, bass: 4, width: 1.7 },
        { name: "AFTERGLOW", filter: -0.60, echo: 0.22, reverb: 0.85, bass: 2, width: 1.5 }
    ]
    property int presetIndex: 0

    function applyPreset(i) {
        const p = presets[i]
        presetIndex = i
        smoothBases = true
        smoothOff.restart()
        baseFilter = p.filter; baseEcho = p.echo; baseReverb = p.reverb
        baseBass = p.bass; baseWidth = p.width
    }

    // ------------------------------------------------------------ capa 2: pad XY
    property bool xyActive: false
    property real xyX: 0             // -1..1  -> filtro
    property real xyY: 0             //  0..1  -> reverb
    Behavior on xyX { enabled: !c.xyActive; NumberAnimation { duration: 650; easing.type: Easing.OutElastic; easing.amplitude: 0.6; easing.period: 0.5 } }
    Behavior on xyY { enabled: !c.xyActive; NumberAnimation { duration: 700; easing.type: Easing.OutCubic } }

    // Al soltar: primero se desactiva (así se activan los Behavior) y luego se vuelve a neutro.
    function releaseXY() {
        xyActive = false
        xyX = 0
        xyY = 0
    }

    // Mover un fader a mano deja de ser un preset.
    function setBase(prop, v) {
        smoothBases = false
        presetIndex = -1
        c[prop] = v
    }

    // ------------------------------------------------------------ capa 3: pads momentáneos
    property bool tunnelHeld: false
    property bool throwHeld: false
    property bool brakeHeld: false
    property real tunnel: tunnelHeld ? 1 : 0
    property real throwAmt: throwHeld ? 1 : 0
    Behavior on tunnel { NumberAnimation { duration: c.tunnelHeld ? 140 : 1200; easing.type: Easing.OutCubic } }
    Behavior on throwAmt { NumberAnimation { duration: c.throwHeld ? 40 : 900; easing.type: Easing.OutQuad } }

    // ------------------------------------------------------------ mezcla final -> motor de audio
    Binding { target: Audio; property: "filter"; value: Theme.clamp(c.baseFilter + c.xyX - 0.55 * c.tunnel, -1, 1) }
    Binding { target: Audio; property: "reverb"; value: Math.max(c.baseReverb, c.xyY, 0.9 * c.tunnel) }
    Binding { target: Audio; property: "echo"; value: Math.max(c.baseEcho, c.throwAmt) }
    Binding { target: Audio; property: "bass"; value: c.baseBass + 3 * c.tunnel }
    Binding { target: Audio; property: "width"; value: Theme.clamp(c.baseWidth + 0.4 * c.tunnel, 0, 2) }
    Binding { target: Audio; property: "brake"; value: c.brakeHeld }

    function resetFx() {
        applyPreset(0)
        releaseXY()
    }

    // 0..1: cuánto "efecto" hay ahora mismo (para encender el halo de la interfaz)
    readonly property real fxAmount: Theme.clamp(
        Math.max(Math.abs(Audio.filter), Audio.echo, Audio.reverb, Audio.brake ? 1 : 0), 0, 1)
}
