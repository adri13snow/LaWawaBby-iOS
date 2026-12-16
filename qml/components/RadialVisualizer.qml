import QtQuick

// Visualizador radial dibujado por la GPU (shaders/radial.frag).
Item {
    id: root
    // Si son null se leen de Audio solo cuando se va a dibujar (no en cada señal)
    property var bands: null             // 32 bandas 0..1
    property var wave: null              // 256 puntos -1..1
    property real pulse: Audio.pulse     // energía de graves 0..1
    property bool playing: true

    // Ajustes de rendimiento
    property int maxFps: 40              // 30 = menos consumo de batería
    property real quality: 1.0           // píxeles por punto; 1.0 = aún más rápido

    property var disp: new Array(32).fill(0)
    property var ring: new Array(32).fill(0)
    property var shocks: [1, 1, 1]
    property int nextShock: 0
    property real acc: 0
    property real avg: 0
    property real lastPulse: 0
    property real cool: 0
    property real energy: 0

    // Medidor: mantén pulsado el visualizador para mostrarlo u ocultarlo
    property bool stats: false
    property string statsText: ""
    property real sTime: 0
    property int sTicks: 0
    property int sDraws: 0
    property real sJs: 0
    property real sWorst: 0

    function resetStats() { sTime = 0; sTicks = 0; sDraws = 0; sJs = 0; sWorst = 0 }
    function measure(ft) {
        sTime += ft
        sTicks++
        sWorst = Math.max(sWorst, ft)
        if (sTime < 1) return
        statsText = "app " + Math.round(sTicks / sTime) + " fps · visual " + Math.round(sDraws / sTime) + " fps\n"
                  + "JS " + (sJs / Math.max(1, sDraws)).toFixed(1) + " ms · peor pausa " + Math.round(sWorst * 1000) + " ms"
        resetStats()
    }

    FrameAnimation {
        running: root.visible && (root.playing || root.energy > 0.01)
        onTriggered: {
            root.acc += frameTime
            if (root.stats) root.measure(frameTime)
            if (root.acc < 1 / root.maxFps - 0.006) return
            const t0 = root.stats ? Date.now() : 0
            // tope alto: si el teléfono se atrasa, la animación no va en cámara lenta
            root.step(Math.min(root.acc, 0.12))
            if (root.stats) { root.sJs += Date.now() - t0; root.sDraws++ }
            root.acc = 0
        }
    }

    function ease(dt, speed) { return 1 - Math.exp(-dt * speed) }

    function step(dt) {
        const d = disp, q = ring
        const b = playing ? (bands || Audio.spectrum) : null
        const w = playing ? (wave || Audio.scope) : null
        const okB = b && b.length >= 32
        const n = w ? w.length : 0
        const first = n > 32 ? w[0] : 0
        const slope = n > 32 ? (w[n - 1] - first) / (n - 1) : 0
        const up = ease(dt, 40), down = ease(dt, 14), soft = ease(dt, 30)
        let e = 0
        for (let i = 0; i < 32; ++i) {
            const tb = okB ? b[i] : 0
            d[i] += (tb - d[i]) * (tb > d[i] ? up : down)
            e += d[i]
            let tw = 0
            if (n > 32) {
                const idx = Math.floor(i * n / 32)
                tw = Math.max(-1, Math.min(1, (w[idx] - first - slope * idx) * 1.8))
            }
            q[i] += (tw - q[i]) * soft
        }

        const pt = playing ? pulse : 0
        fx.pulse += (pt - fx.pulse) * ease(dt, pt > fx.pulse ? 45 : 12)

        avg += (pt - avg) * ease(dt, 1.2)
        cool -= dt
        const s = shocks
        if (playing && cool <= 0 && pt > avg * 1.2 + 0.05 && pt - lastPulse > 0.012) {
            s[nextShock] = 0
            nextShock = (nextShock + 1) % 3
            cool = 0.3
        }
        lastPulse = pt
        for (let i = 0; i < 3; ++i) s[i] = Math.min(1, s[i] + dt * 0.85)
        fx.shock = Qt.vector3d(s[0], s[1], s[2])

        for (let k = 0; k < 8; ++k) {
            const j = k * 4
            fx["b" + k] = Qt.vector4d(d[j], d[j + 1], d[j + 2], d[j + 3])
            fx["w" + k] = Qt.vector4d(q[j], q[j + 1], q[j + 2], q[j + 3])
        }
        if (playing) fx.rot = (fx.rot + dt * (0.10 + fx.pulse * 0.35)) % (Math.PI * 4)
        energy = e / 32 + fx.pulse + (Math.min(s[0], s[1], s[2]) < 1 ? 1 : 0)
    }

    // El fondo va aparte: es casi gratis y el shader solo cubre el cuadrado central
    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: Theme.bg }
            GradientStop { position: 1.0; color: Theme.bgDeep }
        }
    }

    ShaderEffect {
        id: fx
        anchors.centerIn: parent
        width: Math.min(root.width, root.height)
        height: width
        fragmentShader: "radial.frag.qsb"

        // se dibuja a menor resolución y se escala
        readonly property int tex: Math.round(width * Math.min(Screen.devicePixelRatio, root.quality))
        layer.enabled: true
        layer.smooth: true
        layer.textureSize: Qt.size(tex, tex)

        property real pulse: 0
        property real rot: 0
        property real side: width
        property vector3d shock: Qt.vector3d(1, 1, 1)
        property color cyan: Theme.cyan
        property color violet: Theme.violet
        property color magenta: Theme.magenta
        property vector4d b0; property vector4d b1; property vector4d b2; property vector4d b3
        property vector4d b4; property vector4d b5; property vector4d b6; property vector4d b7
        property vector4d w0; property vector4d w1; property vector4d w2; property vector4d w3
        property vector4d w4; property vector4d w5; property vector4d w6; property vector4d w7
    }

    TapHandler {
        onLongPressed: {
            root.resetStats()
            root.statsText = "midiendo…"
            root.stats = !root.stats
        }
    }

    Text {
        visible: root.stats
        anchors { left: parent.left; bottom: parent.bottom; margins: 8 }
        text: root.statsText
        color: Theme.cyan
        font.pixelSize: 11
    }
}
