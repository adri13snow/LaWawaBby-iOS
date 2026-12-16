#include "AudioEngine.h"

#include <QAudioBuffer>
#include <QAudioDecoder>
#include <QAudioDevice>
#include <QAudioFormat>
#include <QAudioSink>
#include <QDebug>
#include <QFileInfo>
#include <QIODevice>
#include <QMediaDevices>
#include <QTimer>
#include <QUrl>

#include <algorithm>
#include <utility>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>
#include <memory>

#include "Dsp.h"
#include "Spectrum.h"
#ifdef ND_USE_OBOE
#include "OboeOutput.h"
#endif
#ifdef Q_OS_IOS
#include "IosPlatform.h"
#endif

namespace {
constexpr int kBlock = 256;               // frames por bloque DSP
constexpr int kSinkBufferMs = 90;         // latencia de salida: efectos reaccionan en ~100 ms
constexpr int kMaxMinutes = 15;           // límite de pista (PCM completo en memoria, ~10 MB/min)
constexpr int kWavePoints = 240;
constexpr int kScopePoints = 256;
constexpr int kTickMs = 33;               // ~30 fps para visualizador y posición
}

// ---------------------------------------------------------------------------
// Estado compartido UI <-> hilo de audio. Todo lo que cruza hilos es atómico.
// ---------------------------------------------------------------------------
struct Track {
    QByteArray pcm;                       // Int16 estéreo intercalado
    qint64 frames() const { return pcm.size() / 4; }
};

struct AudioEngine::Core {
    std::shared_ptr<const Track> track;   // acceso con std::atomic_load/store
    std::atomic<double> pos{0.0};         // posición de lectura en frames (fraccionaria)
    std::atomic<float> rateTarget{1.f};   // 1 = normal, 0 = frenado
    std::atomic<float> volume{0.8f};
    std::atomic<bool> ended{false};
    std::atomic<qint64> rendered{0};      // diagnóstico: frames generados desde el último play
    std::atomic<float> peak{0.f};         // diagnóstico: pico de señal desde el último play
    nd::FxChain fx;
    nd::SpectrumAnalyzer spec;
};

// ---------------------------------------------------------------------------
// Generador de audio. Lo llama Oboe (Android) o QAudioSink (resto) desde el hilo de audio.
// Sin asignaciones, sin locks, sin llamadas a Qt.
// ---------------------------------------------------------------------------
class AudioEngine::Renderer
{
public:
    Renderer(Core *c, float sampleRate) : m_c(c)
    {
        // constantes de tiempo del "tape stop": frenado 0.35 s, arranque 0.12 s
        m_brakeCoef = 1.f - std::exp(-1.f / (0.35f * sampleRate));
        m_releaseCoef = 1.f - std::exp(-1.f / (0.12f * sampleRate));
        m_volCoef = 1.f - std::exp(-1.f / (0.02f * sampleRate));
    }

    void render(int16_t *o, int frames)     // frames Int16 estéreo intercalados
    {
        const auto trk = std::atomic_load(&m_c->track);
        const float rt = m_c->rateTarget.load(std::memory_order_relaxed);
        const float vt = m_c->volume.load(std::memory_order_relaxed);

        float L[kBlock], R[kBlock];
        int done = 0;
        float peak = m_c->peak.load(std::memory_order_relaxed);
        while (done < frames) {
            const int n = std::min(kBlock, frames - done);

            if (!trk || trk->frames() < 2) {
                std::fill(L, L + n, 0.f);
                std::fill(R, R + n, 0.f);
            } else {
                const auto *s = reinterpret_cast<const int16_t *>(trk->pcm.constData());
                const double last = double(trk->frames() - 1);
                double pos = m_c->pos.load(std::memory_order_relaxed);
                for (int i = 0; i < n; ++i) {
                    m_rate += (rt - m_rate) * (rt < m_rate ? m_brakeCoef : m_releaseCoef);
                    if (pos >= last) {
                        L[i] = R[i] = 0.f;
                        m_c->ended.store(true, std::memory_order_relaxed);
                        continue;
                    }
                    const int i0 = int(pos);
                    const float fr = float(pos - i0);
                    const int16_t *p = s + 2 * i0;
                    L[i] = (p[0] + (p[2] - p[0]) * fr) * (1.f / 32768.f);
                    R[i] = (p[1] + (p[3] - p[1]) * fr) * (1.f / 32768.f);
                    pos += m_rate;
                }
                m_c->pos.store(pos, std::memory_order_relaxed);
            }

            m_c->fx.process(L, R, n);

            for (int i = 0; i < n; ++i) {
                m_vol += (vt - m_vol) * m_volCoef;
                const float l = L[i] * m_vol, r = R[i] * m_vol;
                m_c->spec.push((l + r) * 0.5f);
                peak = std::max(peak, std::max(std::abs(l), std::abs(r)));
                o[2 * (done + i)] = int16_t(std::clamp(l, -1.f, 1.f) * 32767.f);
                o[2 * (done + i) + 1] = int16_t(std::clamp(r, -1.f, 1.f) * 32767.f);
            }
            done += n;
        }
        m_c->peak.store(peak, std::memory_order_relaxed);
        m_c->rendered.fetch_add(frames, std::memory_order_relaxed);
    }

private:
    Core *m_c;
    float m_rate = 1.f, m_vol = 0.f;
    float m_brakeCoef, m_releaseCoef, m_volCoef;
};

#ifndef ND_USE_OBOE
// QAudioSink lee este dispositivo en modo "pull".
class AudioEngine::PcmSource : public QIODevice
{
public:
    explicit PcmSource(Renderer *r) : m_r(r) {}

    bool isSequential() const override { return true; }
    qint64 bytesAvailable() const override { return (1 << 20) + QIODevice::bytesAvailable(); }
    qint64 writeData(const char *, qint64) override { return -1; }

    qint64 readData(char *out, qint64 maxlen) override
    {
        const int frames = int(maxlen / 4);
        m_r->render(reinterpret_cast<int16_t *>(out), frames);
        return qint64(frames) * 4;
    }

private:
    Renderer *m_r;
};
#endif

// ---------------------------------------------------------------------------
AudioEngine::AudioEngine(QObject *parent)
    : QObject(parent), m_core(std::make_unique<Core>())
{
    m_spectrum.reserve(nd::SpectrumAnalyzer::kBands);
    for (int i = 0; i < nd::SpectrumAnalyzer::kBands; ++i)
        m_spectrum << 0.0;
    for (int i = 0; i < kScopePoints; ++i)
        m_scope << 0.0;
    m_core->volume = float(m_volume);

    m_tick.setInterval(kTickMs);
    connect(&m_tick, &QTimer::timeout, this, &AudioEngine::onTick);
    QTimer::singleShot(0, this, [this]() { ensureOutput(); });

#ifdef Q_OS_IOS
    // Llamadas, Siri, alarmas y auriculares desconectados: comportarse como la app Música.
    nd::ios::setAudioEventHandler([this](nd::ios::AudioEvent e) {
        QMetaObject::invokeMethod(this, [this, e]() {
            using E = nd::ios::AudioEvent;
            switch (e) {
            case E::InterruptionBegan:
                m_resumeAfterInterruption = (m_state == Playing);
                if (m_state == Playing) { pause(); note(QStringLiteral("INTERRUPCIÓN: pausa")); }
                break;
            case E::InterruptionEnded:
                if (m_resumeAfterInterruption && m_state == Paused) {
                    nd::ios::configureAudioSession();      // reactiva la sesión antes de volver a sonar
                    play();
                    note(QStringLiteral("INTERRUPCIÓN TERMINADA: se reanuda"));
                }
                m_resumeAfterInterruption = false;
                break;
            case E::RouteLost:
                m_resumeAfterInterruption = false;
                if (m_state == Playing) { pause(); note(QStringLiteral("RUTA PERDIDA: pausa")); }
                break;
            }
        }, Qt::QueuedConnection);
    });
#endif
}

AudioEngine::~AudioEngine()
{
    m_tick.stop();
#ifdef Q_OS_IOS
    nd::ios::setAudioEventHandler({});     // el handler captura `this`
#endif
#ifdef ND_USE_OBOE
    if (m_oboe) m_oboe->shutdown();     // antes de destruir Core y Renderer
#else
    if (m_sink) m_sink->stop();
#endif
    if (m_decoder) m_decoder->stop();
}

#ifndef ND_USE_OBOE
int AudioEngine::pickOutput() const
{
    for (int i = 0; i < m_devices.size(); ++i)
        if (m_devices[i].isDefault())
            return i;
    return 0;
}

void AudioEngine::refreshOutputs()
{
    m_devices = QMediaDevices::audioOutputs();
    m_outputNames.clear();
    for (const QAudioDevice &d : std::as_const(m_devices))
        m_outputNames << d.description();
    note(QStringLiteral("DEVICES: ") + m_outputNames.join(QStringLiteral(" | ")));
}

void AudioEngine::createSink(const QAudioDevice &dev)
{
    const bool wasPlaying = (m_state == Playing);
    if (m_sink) {
        m_sink->stop();
        delete m_sink;
        m_sink = nullptr;
    }

    QAudioFormat fmt;
    fmt.setSampleRate(m_sampleRate);
    fmt.setChannelCount(2);
    fmt.setSampleFormat(QAudioFormat::Int16);
    if (!dev.isFormatSupported(fmt))
        note(QStringLiteral("AVISO: la salida no declara soportar %1 Hz Int16 estéreo").arg(m_sampleRate));

    m_sink = new QAudioSink(dev, fmt, this);
    m_sink->setBufferSize(int(fmt.bytesForDuration(qint64(kSinkBufferMs) * 1000)));
    connect(m_sink, &QAudioSink::stateChanged, this, [this](QAudio::State s) {
        static const char *names[] = {"Active", "Suspended", "Stopped", "Idle", "Interrupted"};
        QString t = QStringLiteral("SINK ") + QString::fromLatin1(names[qBound(0, int(s), 4)]);
        if (m_sink->error() != QAudio::NoError)
            t += QStringLiteral(" ERROR=%1").arg(int(m_sink->error()));
        note(t);
    });
    if (wasPlaying)
        m_sink->start(m_source);
}

void AudioEngine::setOutputIndex(int i)
{
    if (i < 0 || i >= m_devices.size() || i == m_outIndex || !m_source) return;
    m_outIndex = i;
    m_outId = m_devices[i].id();
    createSink(m_devices[i]);
    note(QStringLiteral("OUTPUT -> ") + m_outputNames[i]);
    emit outputIndexChanged();
}

void AudioEngine::onOutputsChanged()      // se conecta o desconecta un auricular
{
    refreshOutputs();
    if (m_devices.isEmpty()) { emit outputsChanged(); return; }
    int idx = -1;
    for (int i = 0; i < m_devices.size(); ++i)
        if (m_devices[i].id() == m_outId) idx = i;
    if (idx < 0) {                          // la salida actual desapareció: elegir otra
        idx = pickOutput();
        m_outIndex = idx;
        m_outId = m_devices[idx].id();
        createSink(m_devices[idx]);
        note(QStringLiteral("OUTPUT -> ") + m_outputNames[idx]);
    } else {
        m_outIndex = idx;
    }
    emit outputsChanged();
    emit outputIndexChanged();
}
#else
void AudioEngine::setOutputIndex(int) {}     // en Android la ruta la decide el sistema
#endif

// Prepara la salida y el formato, y crea el decoder una sola vez.
bool AudioEngine::ensureOutput()
{
    if (m_decoder) return true;

    QAudioFormat fmt;
    fmt.setChannelCount(2);
    fmt.setSampleFormat(QAudioFormat::Int16);

#ifdef ND_USE_OBOE
    fmt.setSampleRate(48000);       // Oboe remuestrea si el dispositivo usa otra
    m_outputNames = QStringList{QStringLiteral("AUTO (Android)")};
    m_outIndex = 0;
#else
    refreshOutputs();
    if (m_devices.isEmpty()) {
        fail(tr("No hay ningún dispositivo de audio de salida."));
        return false;
    }
    m_outIndex = pickOutput();
    const QAudioDevice dev = m_devices[m_outIndex];
    m_outId = dev.id();
    fmt.setSampleRate(dev.preferredFormat().sampleRate() > 0 ? dev.preferredFormat().sampleRate() : 44100);
    if (!dev.isFormatSupported(fmt)) {
        qWarning() << "Formato Int16 estéreo no soportado; probando 44100 Hz";
        fmt.setSampleRate(44100);
    }
    note(QStringLiteral("OUT %1 Hz Int16 2ch | %2").arg(fmt.sampleRate()).arg(dev.description()));
#endif

    m_sampleRate = fmt.sampleRate();
    m_core->fx.prepare(float(m_sampleRate));
    m_core->spec.setSampleRate(float(m_sampleRate));
    m_renderer = std::make_unique<Renderer>(m_core.get(), float(m_sampleRate));

#ifdef ND_USE_OBOE
    m_oboe = nd::OboeOutput::create(
        m_sampleRate,
        [r = m_renderer.get()](int16_t *out, int frames) {
            r->render(out, frames);
        },
        // Android desconectó la ruta (auriculares fuera...): pasar a Paused en el hilo de la UI.
        // Se llama con el mutex de OboeOutput tomado, así que aquí solo se encola.
        [this]() {
            QMetaObject::invokeMethod(this, [this]() {
                if (m_state != Playing) return;
                pause();
                note(QStringLiteral("RUTA PERDIDA: pausa"));
            }, Qt::QueuedConnection);
        });
#else
    m_source = new PcmSource(m_renderer.get());
    m_source->open(QIODevice::ReadOnly);
    m_source->setParent(this);
    createSink(dev);
    m_mediaDevices = new QMediaDevices(this);
    connect(m_mediaDevices, &QMediaDevices::audioOutputsChanged, this, &AudioEngine::onOutputsChanged);
#endif

    m_decoder = new QAudioDecoder(this);
    m_decoder->setAudioFormat(fmt);
    connect(m_decoder, &QAudioDecoder::bufferReady, this, &AudioEngine::onBufferReady);
    connect(m_decoder, &QAudioDecoder::finished, this, &AudioEngine::onDecodeFinished);
    // En Qt 6 la señal se llama error(Error) y el texto se pide con errorString().
    connect(m_decoder, QOverload<QAudioDecoder::Error>::of(&QAudioDecoder::error), this,
            [this](QAudioDecoder::Error) { fail(m_decoder->errorString()); });

    emit outputsChanged();
    emit outputIndexChanged();
    return true;
}

// ------------------------------------------------------------------ salida --
bool AudioEngine::startOutput()
{
#ifdef ND_USE_OBOE
    const bool ok = m_oboe->start();
    note(QString::fromStdString(m_oboe->describe()));
    return ok;
#else
    if (!m_sink) return false;
    if (m_sink->state() == QAudio::SuspendedState)
        m_sink->resume();
    else if (m_sink->state() != QAudio::ActiveState && m_sink->state() != QAudio::IdleState)
        m_sink->start(m_source);
    return true;
#endif
}

void AudioEngine::pauseOutput()
{
#ifdef ND_USE_OBOE
    if (m_oboe) m_oboe->pause();
#else
    if (m_sink) m_sink->suspend();
#endif
}

void AudioEngine::stopOutput()
{
#ifdef ND_USE_OBOE
    if (m_oboe) m_oboe->stop();
#else
    if (m_sink && m_sink->state() != QAudio::StoppedState)
        m_sink->stop();
#endif
}

void AudioEngine::load(const QString &path, const QString &title)
{
    if (!ensureOutput()) return;

    // Parada silenciosa: NO usamos stop() porque emitiría State::Ready y el Controller
    // (autoPlay) volvería a reproducir la pista anterior antes de cargar la nueva.
    stopOutput();
    m_decoder->stop();
    m_core->pos.store(0.0);
    m_core->ended.store(false);
    m_core->fx.requestReset();
    std::atomic_store(&m_core->track, std::shared_ptr<const Track>());

    m_decoded.clear();
    m_gotFirstBuffer = false;
    m_rsPos = 0;
    m_prevL = m_prevR = 0;
    m_error.clear();
    emit errorTextChanged();
    m_title = title;
    emit titleChanged();
    m_durationMs = 0;
    emit durationChanged();
    m_loadProgress = 0;
    emit loadProgressChanged();
    m_waveform.clear();
    emit waveformChanged();

    setState(Loading);
    const QUrl url = path.contains(QStringLiteral("://")) ? QUrl(path) : QUrl::fromLocalFile(path);
    m_decoder->setSource(url);
    m_decoder->start();
}

void AudioEngine::onBufferReady()
{
    const QAudioBuffer b = m_decoder->read();
    if (!b.isValid()) return;
    appendBuffer(b);

    const qint64 ms = qint64(m_decoded.size() / 4) * 1000 / m_sampleRate;
    if (ms > qint64(kMaxMinutes) * 60 * 1000) {
        m_decoder->stop();
        fail(tr("Pista demasiado larga (máx. %1 min). El streaming llega en la fase 2.").arg(kMaxMinutes));
        return;
    }
    const qint64 total = m_decoder->duration();
    m_loadProgress = total > 0 ? qBound<qreal>(0, qreal(ms) / total, 1) : 0;
    emit loadProgressChanged();
}

void AudioEngine::note(const QString &line)
{
    qInfo().noquote() << "[LaWawaBby]" << line;
    m_infoLines << line;
    while (m_infoLines.size() > 8)
        m_infoLines.removeFirst();
    emit infoChanged();
}

// Qt puede entregar el audio en otro formato del pedido (mono, 24 bits, 44.1 kHz...).
// Aquí se convierte SIEMPRE a Int16 estéreo a la frecuencia de salida (interpolación lineal).
void AudioEngine::appendBuffer(const QAudioBuffer &b)
{
    const QAudioFormat f = b.format();
    if (!m_gotFirstBuffer) {
        m_gotFirstBuffer = true;
        note(QStringLiteral("IN %1 Hz %2ch fmt=%3").arg(f.sampleRate()).arg(f.channelCount()).arg(int(f.sampleFormat())));
    }
    if (f.sampleFormat() == QAudioFormat::Int16 && f.channelCount() == 2 && f.sampleRate() == m_sampleRate) {
        m_decoded.append(b.constData<char>(), b.byteCount());      // ruta rápida: ya viene como lo necesitamos
        return;
    }

    const int ch = f.channelCount();
    const int n = b.frameCount();
    if (ch < 1 || n <= 0 || f.sampleRate() <= 0) return;
    const char *raw = b.constData<char>();
    const QAudioFormat::SampleFormat sf = f.sampleFormat();

    auto sample = [&](int frame, int c) -> float {
        const int idx = frame * ch + c;
        switch (sf) {
        case QAudioFormat::UInt8: return (int(reinterpret_cast<const quint8 *>(raw)[idx]) - 128) / 128.f;
        case QAudioFormat::Int16: return reinterpret_cast<const qint16 *>(raw)[idx] / 32768.f;
        case QAudioFormat::Int32: return reinterpret_cast<const qint32 *>(raw)[idx] / 2147483648.f;
        case QAudioFormat::Float: return reinterpret_cast<const float *>(raw)[idx];
        default: return 0.f;
        }
    };
    auto frameAt = [&](int i, float &l, float &r) {
        if (i < 0) { l = m_prevL; r = m_prevR; return; }   // el último frame del buffer anterior
        l = sample(i, 0);
        r = ch > 1 ? sample(i, 1) : l;
    };

    const double step = double(f.sampleRate()) / m_sampleRate;
    QByteArray out;
    out.reserve(int(n / step) * 4 + 16);
    double p = m_rsPos;
    while (p < n - 1) {
        const int i0 = int(std::floor(p));
        const float fr = float(p - i0);
        float l0, r0, l1, r1;
        frameAt(i0, l0, r0);
        frameAt(i0 + 1, l1, r1);
        const float l = l0 + (l1 - l0) * fr, r = r0 + (r1 - r0) * fr;
        const qint16 s[2] = {qint16(std::clamp(l, -1.f, 1.f) * 32767.f), qint16(std::clamp(r, -1.f, 1.f) * 32767.f)};
        out.append(reinterpret_cast<const char *>(s), 4);
        p += step;
    }
    m_rsPos = p - n;
    frameAt(n - 1, m_prevL, m_prevR);
    m_decoded.append(out);
}

void AudioEngine::onDecodeFinished()
{
    if (m_state != Loading) return;
    if (m_decoded.size() < 8) {
        fail(tr("No se pudo decodificar el archivo."));
        return;
    }

    note(QStringLiteral("DECODED %1 s").arg(double(m_decoded.size() / 4) / m_sampleRate, 0, 'f', 1));

    // forma de onda para la barra de progreso
    const auto *s = reinterpret_cast<const int16_t *>(m_decoded.constData());
    const qint64 frames = m_decoded.size() / 4;
    const qint64 step = std::max<qint64>(1, frames / kWavePoints);
    QVariantList wave;
    wave.reserve(kWavePoints);
    float globalMax = 1e-6f;
    std::vector<float> peaks;
    for (int p = 0; p < kWavePoints; ++p) {
        float m = 0;
        const qint64 a = p * step, b = std::min(frames, a + step);
        for (qint64 i = a; i < b; i += 8)           // submuestreo para velocidad
            m = std::max(m, std::abs(float(s[2 * i])) / 32768.f);
        peaks.push_back(m);
        globalMax = std::max(globalMax, m);
    }
    for (float m : peaks) wave << double(m / globalMax);
    m_waveform = wave;
    emit waveformChanged();

    auto trk = std::make_shared<Track>();
    trk->pcm = std::move(m_decoded);
    m_decoded.clear();
    m_durationMs = trk->frames() * 1000 / m_sampleRate;
    m_core->pos.store(0.0);
    m_core->ended.store(false);
    std::atomic_store(&m_core->track, std::shared_ptr<const Track>(trk));
    emit durationChanged();
    m_loadProgress = 1;
    emit loadProgressChanged();
    setState(Ready);
    emit positionChanged();
}

void AudioEngine::fail(const QString &msg)
{
    note(QStringLiteral("ERROR: ") + msg);
    m_error = msg;
    emit errorTextChanged();
    setState(Idle);
}

void AudioEngine::play()
{
    if (!m_renderer || !std::atomic_load(&m_core->track)) return;
    if (m_state == Playing) return;

    if (m_core->ended.load() || position() >= m_durationMs - 50) {
        m_core->pos.store(0.0);
        m_core->ended.store(false);
    }
    m_core->rendered.store(0);
    m_core->peak.store(0.f);
    m_diagTicks = 0;
    if (!startOutput()) {
        m_error = tr("No se pudo abrir la salida de audio.");
        emit errorTextChanged();
        return;
    }
    setState(Playing);
}

void AudioEngine::pause()
{
    if (m_state != Playing) return;
    pauseOutput();
    setState(Paused);
}

void AudioEngine::togglePlay()
{
    if (m_state == Playing) pause();
    else play();
}

void AudioEngine::stop()
{
    stopOutput();
    if (m_core) {
        m_core->pos.store(0.0);
        m_core->ended.store(false);
        m_core->fx.requestReset();
    }
    if (m_state == Playing || m_state == Paused)
        setState(Ready);
    emit positionChanged();
}

void AudioEngine::seek(qint64 ms)
{
    if (!std::atomic_load(&m_core->track)) return;
    ms = qBound<qint64>(0, ms, m_durationMs);
    m_core->pos.store(double(ms) * m_sampleRate / 1000.0);
    m_core->ended.store(false);
    emit positionChanged();
}

qint64 AudioEngine::position() const
{
    return qint64(m_core->pos.load() * 1000.0 / m_sampleRate);
}

void AudioEngine::setState(State s)
{
    if (m_state == s) return;
    m_state = s;
    if (s == Playing) {
        m_tick.start();
    } else {
        m_tick.stop();
        onTick();               // deja el visualizador a cero
    }
    // La señal va al final: el Controller llama a play() desde aquí (autoPlay) y,
    // si el temporizador se tocara después, quedaría parado mientras suena.
    emit stateChanged();
}

void AudioEngine::onTick()
{
    if (m_state == Playing) {
        if (m_core->ended.load()) {
            // fin de pista (TODO fase 2: dejar sonar la cola de eco/reverb antes de parar)
            m_core->ended.store(false);
            stopOutput();
            m_core->pos.store(double(m_durationMs) * m_sampleRate / 1000.0);
            setState(Ready);
            emit positionChanged();
            emit finished();
            return;
        }
        if (++m_diagTicks == 30) {      // ~1 s sonando: ¿se genera señal?
            note(QStringLiteral("SEÑAL 1s: %1 frames, pico %2")
                     .arg(m_core->rendered.load())
                     .arg(double(m_core->peak.load()), 0, 'f', 2));
        }
        float bands[nd::SpectrumAnalyzer::kBands];
        m_pulse = m_core->spec.analyze(bands);
        for (int i = 0; i < nd::SpectrumAnalyzer::kBands; ++i)
            m_spectrum[i] = double(bands[i]);
        float sc[kScopePoints];
        m_core->spec.scope(sc, kScopePoints);
        for (int i = 0; i < kScopePoints; ++i)
            m_scope[i] = double(sc[i]);
        m_spectrumIdle = false;
        emit spectrumChanged();
        emit positionChanged();
    } else if (!m_spectrumIdle) {
        m_core->spec.clear();
        for (auto &v : m_spectrum) v = 0.0;
        for (auto &v : m_scope) v = 0.0;
        m_pulse = 0;
        m_spectrumIdle = true;
        emit spectrumChanged();
    }
}

// ----------------------------------------------------------------- efectos --
qreal AudioEngine::filter() const { return m_core->fx.p.filter.load(); }
qreal AudioEngine::echo() const { return m_core->fx.p.echo.load(); }
qreal AudioEngine::echoTime() const { return m_core->fx.p.echoTime.load(); }
qreal AudioEngine::reverb() const { return m_core->fx.p.reverb.load(); }
qreal AudioEngine::reverbSize() const { return m_core->fx.p.reverbSize.load(); }
qreal AudioEngine::bass() const { return m_core->fx.p.bassDb.load(); }
qreal AudioEngine::width() const { return m_core->fx.p.width.load(); }
bool AudioEngine::brake() const { return m_core->rateTarget.load() < 0.5f; }

#define ND_SET(NAME, ATOM, LO, HI)                                              \
    void AudioEngine::NAME(qreal v) {                                           \
        const float f = float(qBound<qreal>(LO, v, HI));                        \
        if (m_core->fx.p.ATOM.exchange(f) != f) emit fxChanged();               \
    }
ND_SET(setFilter, filter, -1.0, 1.0)
ND_SET(setEcho, echo, 0.0, 1.0)
ND_SET(setEchoTime, echoTime, 0.05, 1.0)
ND_SET(setReverb, reverb, 0.0, 1.0)
ND_SET(setReverbSize, reverbSize, 0.0, 1.0)
ND_SET(setBass, bassDb, -6.0, 12.0)
ND_SET(setWidth, width, 0.0, 2.0)
#undef ND_SET

void AudioEngine::setBrake(bool b)
{
    const float t = b ? 0.f : 1.f;
    if (m_core->rateTarget.exchange(t) != t) emit fxChanged();
}

void AudioEngine::resetFx()
{
    setFilter(0); setEcho(0); setReverb(0); setBass(0); setWidth(1); setBrake(false);
}

void AudioEngine::setVolume(qreal v)
{
    v = qBound<qreal>(0, v, 1);
    if (qFuzzyCompare(m_volume, v)) return;
    m_volume = v;
    m_core->volume.store(float(v));
    emit volumeChanged();
}
