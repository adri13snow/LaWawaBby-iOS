// LaWawaBby - NIGHT DRIVE
// Salida de audio en Android con Oboe (AAudio / OpenSL ES). C++ sin Qt.
// Android decide la ruta (altavoz, cable, Bluetooth A2DP): no se elige dispositivo a mano.
#pragma once

#include <oboe/Oboe.h>

#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>

namespace nd {

class OboeOutput : public oboe::AudioStreamDataCallback,
                   public oboe::AudioStreamErrorCallback,
                   public std::enable_shared_from_this<OboeOutput>
{
public:
    // Se llama en el hilo de audio: rellena `frames` frames Int16 estéreo.
    using Render = std::function<void(int16_t *out, int frames)>;

    // Se llama cuando Android desconecta la ruta (auriculares fuera, Bluetooth caído...)
    // y la salida NO se reabre sola: el usuario debe volver a pulsar play.
    // Corre en el hilo de error de Oboe, con m_mutex tomado: solo debe encolar trabajo
    // hacia el hilo de la UI, sin bloquear ni llamar a start/pause/stop.
    using RouteLost = std::function<void()>;

    static std::shared_ptr<OboeOutput> create(int sampleRate, Render render, RouteLost onRouteLost = {});

    bool start();       // abre el stream si hace falta y arranca o reanuda
    void pause();
    void stop();        // para y cierra el stream
    void shutdown();    // cierre definitivo: llamar antes de destruir lo que usa `render`

    std::string describe();   // diagnóstico: API, frecuencia y estado, o el último error

    oboe::DataCallbackResult onAudioReady(oboe::AudioStream *, void *data, int32_t frames) override;
    void onErrorAfterClose(oboe::AudioStream *stream, oboe::Result error) override;

private:
    OboeOutput(int sampleRate, Render render, RouteLost onRouteLost)
        : m_sampleRate(sampleRate), m_render(std::move(render)), m_onRouteLost(std::move(onRouteLost)) {}

    // requieren m_mutex tomado
    bool openLocked();
    bool startLocked();
    void closeLocked();

    const int m_sampleRate;
    const Render m_render;
    const RouteLost m_onRouteLost;
    std::mutex m_mutex;                              // nunca se toma en el hilo de audio
    std::shared_ptr<oboe::AudioStream> m_stream;
    std::string m_lastError;
    bool m_wantPlay = false;
    bool m_dead = false;
};

} // namespace nd
