// LaWawaBby - NIGHT DRIVE
// Puente C++ <-> Objective-C++ para iOS. Se implementa en AudioSession_ios.mm.
// Solo se incluye desde código protegido con Q_OS_IOS.
#pragma once

#include <functional>

namespace nd::ios {

enum class AudioEvent {
    InterruptionBegan,   // llamada, Siri, alarma...: el sistema nos quita el audio
    InterruptionEnded,   // ...y nos lo devuelve diciendo que se puede reanudar
    RouteLost            // auriculares o Bluetooth desconectados: pausar, como la app Música
};

struct Insets {
    double top = 0, left = 0, bottom = 0, right = 0;   // puntos
    bool valid = false;                                  // false si todavía no hay ventana nativa
};

// Categoría "Playback": suena con el interruptor de silencio y con la pantalla bloqueada.
// Se puede llamar varias veces (también sirve para reactivar la sesión tras una interrupción).
void configureAudioSession();

// Zona segura real de la ventana (notch, Dynamic Island, barra de gestos).
Insets safeAreaInsets();

// Se llama en el hilo principal. Pasar un std::function vacío para desregistrar.
void setAudioEventHandler(std::function<void(AudioEvent)> handler);

} // namespace nd::ios
