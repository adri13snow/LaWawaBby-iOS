pragma Singleton
import QtQuick

// Sistema de diseño NIGHT DRIVE: todos los colores, medidas y tiempos viven aquí.
QtObject {
    // --- Superficies (casi negro azulado, nunca negro puro: da profundidad al neón)
    readonly property color bg: "#04050A"
    readonly property color bgDeep: "#070614"
    readonly property color panel: "#0B0E1A"
    readonly property color panelHi: "#121729"
    readonly property color line: "#232944"

    // --- Neón
    readonly property color cyan: "#00E5FF"
    readonly property color magenta: "#FF2BD6"
    readonly property color violet: "#8A3DFF"
    readonly property color mint: "#31F5B0"
    readonly property color amber: "#FFB020"
    readonly property color danger: "#FF4D6D"

    // --- Texto
    readonly property color text: "#F4F6FF"
    readonly property color textDim: "#9AA3BD"
    readonly property color textMute: "#5B6482"

    // --- Medidas
    readonly property real radius: 16
    readonly property real gutter: 20
    readonly property real navHeight: 64

    // Márgenes de zona segura (notch / Dynamic Island / barra de gestos).
    // iOS: se miden en la ventana real (src/platform/DeviceInsets.cpp). Android y escritorio: valores fijos.
    readonly property real safeTop: Insets.top
    readonly property real safeBottom: Insets.bottom

    // --- Tipografía: si assets/fonts/Orbitron-Bold.ttf existe se usa; si no, la del sistema.
    property string displayFamily: ""
    readonly property string display: displayFamily.length > 0 ? displayFamily : "sans-serif"

    // --- Calidad: desactiva el desenfoque de brillo en dispositivos lentos.
    property bool glow: true

    function alpha(c, a) { return Qt.rgba(c.r, c.g, c.b, a) }
    function mix(a, b, t) { return Qt.rgba(a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, 1) }
    function clamp(v, lo, hi) { return Math.max(lo, Math.min(hi, v)) }
    function fmtTime(ms) {
        const t = Math.max(0, Math.floor(ms / 1000))
        const m = Math.floor(t / 60), s = t % 60
        return m + ":" + (s < 10 ? "0" : "") + s
    }
}
