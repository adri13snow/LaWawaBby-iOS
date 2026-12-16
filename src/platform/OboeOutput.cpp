#include "OboeOutput.h"

#include <utility>

namespace nd {

std::shared_ptr<OboeOutput> OboeOutput::create(int sampleRate, Render render, RouteLost onRouteLost)
{
    return std::shared_ptr<OboeOutput>(new OboeOutput(sampleRate, std::move(render), std::move(onRouteLost)));
}

bool OboeOutput::openLocked()
{
    oboe::AudioStreamBuilder b;
    b.setDirection(oboe::Direction::Output)
        ->setUsage(oboe::Usage::Media)                 // volumen multimedia, ruta de música
        ->setContentType(oboe::ContentType::Music)
        ->setPerformanceMode(oboe::PerformanceMode::LowLatency)
        ->setSharingMode(oboe::SharingMode::Shared)
        ->setSampleRate(m_sampleRate)
        ->setSampleRateConversionQuality(oboe::SampleRateConversionQuality::Medium)
        ->setChannelCount(oboe::ChannelCount::Stereo)
        ->setChannelConversionAllowed(true)
        ->setFormat(oboe::AudioFormat::I16)
        ->setFormatConversionAllowed(true)
        ->setDataCallback(std::static_pointer_cast<oboe::AudioStreamDataCallback>(shared_from_this()))
        ->setErrorCallback(std::static_pointer_cast<oboe::AudioStreamErrorCallback>(shared_from_this()));

    const oboe::Result r = b.openStream(m_stream);
    if (r != oboe::Result::OK) {
        m_lastError = std::string("open: ") + oboe::convertToText(r);
        m_stream.reset();
        return false;
    }
    // Unas ráfagas de margen para evitar cortes en móviles modestos.
    m_stream->setBufferSizeInFrames(m_stream->getFramesPerBurst() * 4);
    return true;
}

bool OboeOutput::startLocked()
{
    if (!m_stream && !openLocked()) return false;
    oboe::Result r = m_stream->requestStart();
    if (r != oboe::Result::OK) {                       // stream caducado: reabrir una vez
        closeLocked();
        if (!openLocked()) return false;
        r = m_stream->requestStart();
    }
    if (r != oboe::Result::OK) {
        m_lastError = std::string("start: ") + oboe::convertToText(r);
        closeLocked();
        return false;
    }
    m_lastError.clear();
    return true;
}

void OboeOutput::closeLocked()
{
    if (!m_stream) return;
    m_stream->stop();
    m_stream->close();
    m_stream.reset();
}

bool OboeOutput::start()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_dead) return false;
    m_wantPlay = true;
    return startLocked();
}

void OboeOutput::pause()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_wantPlay = false;
    if (m_stream) m_stream->requestPause();
}

void OboeOutput::stop()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_wantPlay = false;
    closeLocked();
}

void OboeOutput::shutdown()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_dead = true;
    m_wantPlay = false;
    closeLocked();
}

std::string OboeOutput::describe()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_stream)
        return m_lastError.empty() ? "OBOE cerrado" : "OBOE ERROR " + m_lastError;
    return std::string("OBOE ") + oboe::convertToText(m_stream->getAudioApi())
         + " " + std::to_string(m_stream->getSampleRate()) + " Hz "
         + oboe::convertToText(m_stream->getState());
}

oboe::DataCallbackResult OboeOutput::onAudioReady(oboe::AudioStream *, void *data, int32_t frames)
{
    m_render(static_cast<int16_t *>(data), frames);    // siempre I16 estéreo (conversión permitida arriba)
    return oboe::DataCallbackResult::Continue;
}

// Oboe cierra el stream cuando Android cambia o pierde la ruta de salida.
//  - ErrorDisconnected (auriculares desenchufados, Bluetooth caído...): NO reabrir.
//    Reabrir hacía que la música saltara al altavoz del móvil. Se queda en pausa
//    (m_wantPlay = false) y se avisa a quien use la salida; el siguiente start()
//    abre el stream en la ruta que Android tenga entonces.
//  - Cualquier otro error: se reabre y se sigue sonando, como antes.
void OboeOutput::onErrorAfterClose(oboe::AudioStream *stream, oboe::Result error)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_dead || stream != m_stream.get()) return;
    m_lastError = std::string("stream: ") + oboe::convertToText(error);
    m_stream.reset();
    if (!m_wantPlay) return;

    if (error == oboe::Result::ErrorDisconnected) {
        m_wantPlay = false;
        if (m_onRouteLost) m_onRouteLost();
        return;
    }
    startLocked();
}

} // namespace nd
