import QtQuick

// Osciloscopio clásico: forma de onda real (dominio del tiempo) con trigger estable,
// retícula tipo pantalla CRT y estela de fósforo (el cuadro anterior se apaga poco a poco).
Item {
    id: root
    property var samples: Audio.scope
    property color trace: Theme.mint
    property real gain: 1.6
    property bool playing: true
    clip: true

    property var prev: []

    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: Theme.bg }
            GradientStop { position: 1.0; color: Theme.bgDeep }
        }
    }

    Connections {
        target: Audio
        function onSpectrumChanged() { canvas.requestPaint() }
    }

    Canvas {
        id: canvas
        anchors.fill: parent
        renderTarget: Canvas.FramebufferObject

        onPaint: {
            const ctx = getContext("2d")
            const w = width, h = height
            ctx.clearRect(0, 0, w, h)

            // Retícula: 10 x 6 divisiones, ejes centrales más marcados, marquitas en los ejes
            const padX = 14, padY = 14
            const gx = padX, gy = padY, gw = w - padX * 2, gh = h - padY * 2
            const divX = 10, divY = 6
            ctx.lineWidth = 1
            ctx.strokeStyle = Theme.alpha(Theme.cyan, 0.10)
            ctx.beginPath()
            for (let i = 0; i <= divX; ++i) { const x = Math.round(gx + gw * i / divX) + 0.5; ctx.moveTo(x, gy); ctx.lineTo(x, gy + gh) }
            for (let j = 0; j <= divY; ++j) { const y = Math.round(gy + gh * j / divY) + 0.5; ctx.moveTo(gx, y); ctx.lineTo(gx + gw, y) }
            ctx.stroke()
            ctx.strokeStyle = Theme.alpha(Theme.cyan, 0.28)
            ctx.beginPath()
            const cx = Math.round(gx + gw / 2) + 0.5, cy = Math.round(gy + gh / 2) + 0.5
            ctx.moveTo(cx, gy); ctx.lineTo(cx, gy + gh)
            ctx.moveTo(gx, cy); ctx.lineTo(gx + gw, cy)
            for (let i = 0; i <= divX * 5; ++i) { const x = gx + gw * i / (divX * 5); ctx.moveTo(x, cy - 3); ctx.lineTo(x, cy + 3) }
            for (let j = 0; j <= divY * 5; ++j) { const y = gy + gh * j / (divY * 5); ctx.moveTo(cx - 3, y); ctx.lineTo(cx + 3, y) }
            ctx.stroke()
            ctx.strokeStyle = Theme.alpha(Theme.cyan, 0.35)
            ctx.strokeRect(gx + 0.5, gy + 0.5, gw, gh)

            const s = root.samples
            const n = s ? s.length : 0
            if (n < 2) return

            function trace(arr, lw, color) {
                ctx.lineWidth = lw
                ctx.strokeStyle = color
                ctx.lineJoin = "round"
                ctx.beginPath()
                for (let i = 0; i < n; ++i) {
                    const x = gx + gw * i / (n - 1)
                    const v = Math.max(-1, Math.min(1, arr[i] * root.gain))
                    const y = gy + gh / 2 - v * gh / 2
                    if (i === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y)
                }
                ctx.stroke()
            }

            // Estela de fósforo: cuadro anterior más tenue
            if (root.prev.length === n)
                trace(root.prev, 1.6, Theme.alpha(root.trace, 0.22))
            // Brillo y trazo nítido
            trace(s, 6, Theme.alpha(root.trace, 0.10))
            trace(s, 3, Theme.alpha(root.trace, 0.25))
            trace(s, 1.6, root.trace)

            root.prev = s.slice ? s.slice(0) : []
        }
    }
}
