import QtQuick

// Barra de progreso con la forma de onda real de la canción. Tocar o arrastrar = buscar.
Item {
    id: root
    implicitHeight: 56
    readonly property real progress: Audio.duration > 0 ? Theme.clamp(Audio.position / Audio.duration, 0, 1) : 0
    property bool scrubbing: touch.active

    function paintWave(ctx, w, h, color) {
        ctx.clearRect(0, 0, w, h)
        const wf = Audio.waveform
        ctx.fillStyle = color
        if (!wf || wf.length === 0) {
            // sin datos todavía: línea de puntos
            for (let x = 0; x < w; x += 6) ctx.fillRect(x, h / 2 - 1, 3, 2)
            return
        }
        const n = wf.length, slot = w / n, bw = Math.max(1.5, slot * 0.62)
        for (let i = 0; i < n; ++i) {
            const bh = Math.max(3, wf[i] * h)
            ctx.fillRect(i * slot, (h - bh) / 2, bw, bh)
        }
    }

    Canvas {
        id: dim
        anchors.fill: parent
        onPaint: root.paintWave(getContext("2d"), width, height, "#2A3150")
    }
    Item {
        anchors { left: parent.left; top: parent.top; bottom: parent.bottom }
        width: parent.width * root.progress
        clip: true
        Canvas {
            id: lit
            width: root.width
            height: root.height
            onPaint: root.paintWave(getContext("2d"), width, height, Theme.cyan)
        }
    }
    // Cursor
    Rectangle {
        x: root.width * root.progress - 1
        width: 2; height: parent.height
        color: Theme.text
        opacity: Audio.duration > 0 ? 1 : 0
    }

    Connections {
        target: Audio
        function onWaveformChanged() { dim.requestPaint(); lit.requestPaint() }
    }
    onWidthChanged: { dim.requestPaint(); lit.requestPaint() }

    DragHandler {
        id: touch
        target: null
        yAxis.enabled: false
        onCentroidChanged: if (active) root.seekTo(centroid.position.x)
    }
    TapHandler { onTapped: (p) => root.seekTo(p.position.x) }

    function seekTo(x) {
        if (Audio.duration > 0) Audio.seek(Theme.clamp(x / width, 0, 1) * Audio.duration)
    }
}
