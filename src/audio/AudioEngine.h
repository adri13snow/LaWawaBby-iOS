// LaWawaBby - NIGHT DRIVE
// Motor de audio propio: QAudioDecoder -> PCM en memoria -> cadena DSP -> salida.
// Salida: Oboe en Android (ND_USE_OBOE), QAudioSink en iOS y escritorio.
// QMediaPlayer no permite procesar la señal, por eso no se usa para reproducir.
#pragma once

#include <QAudioDevice>
#include <QList>
#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <memory>

class QAudioBuffer;
class QAudioDecoder;
class QAudioSink;
class QMediaDevices;
namespace nd { class OboeOutput; }

class AudioEngine : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Audio)
    QML_SINGLETON

    Q_PROPERTY(State state READ state NOTIFY stateChanged)
    Q_PROPERTY(QString title READ title NOTIFY titleChanged)
    Q_PROPERTY(QString errorText READ errorText NOTIFY errorTextChanged)
    Q_PROPERTY(QStringList outputs READ outputs NOTIFY outputsChanged)        // salidas de audio disponibles
    Q_PROPERTY(int outputIndex READ outputIndex WRITE setOutputIndex NOTIFY outputIndexChanged)
    Q_PROPERTY(QString info READ info NOTIFY infoChanged)               // diagnóstico (últimas líneas)
    Q_PROPERTY(qint64 position READ position NOTIFY positionChanged)   // ms
    Q_PROPERTY(qint64 duration READ duration NOTIFY durationChanged)   // ms
    Q_PROPERTY(qreal loadProgress READ loadProgress NOTIFY loadProgressChanged)
    Q_PROPERTY(qreal volume READ volume WRITE setVolume NOTIFY volumeChanged)

    // Visualización (30 Hz mientras suena)
    Q_PROPERTY(QVariantList spectrum READ spectrum NOTIFY spectrumChanged) // 32 bandas 0..1
    Q_PROPERTY(qreal pulse READ pulse NOTIFY spectrumChanged)              // energía de graves 0..1
    Q_PROPERTY(QVariantList waveform READ waveform NOTIFY waveformChanged) // ~240 picos 0..1
    Q_PROPERTY(QVariantList scope READ scope NOTIFY spectrumChanged)       // osciloscopio: 256 puntos -1..1

    // Efectos interactivos
    Q_PROPERTY(qreal filter READ filter WRITE setFilter NOTIFY fxChanged)         // -1 LP .. 0 .. +1 HP
    Q_PROPERTY(qreal echo READ echo WRITE setEcho NOTIFY fxChanged)               // 0..1
    Q_PROPERTY(qreal echoTime READ echoTime WRITE setEchoTime NOTIFY fxChanged)   // s
    Q_PROPERTY(qreal reverb READ reverb WRITE setReverb NOTIFY fxChanged)         // 0..1
    Q_PROPERTY(qreal reverbSize READ reverbSize WRITE setReverbSize NOTIFY fxChanged)
    Q_PROPERTY(qreal bass READ bass WRITE setBass NOTIFY fxChanged)               // dB -6..12
    Q_PROPERTY(qreal width READ width WRITE setWidth NOTIFY fxChanged)            // 0..2
    Q_PROPERTY(bool brake READ brake WRITE setBrake NOTIFY fxChanged)             // tape-stop

public:
    enum State { Idle, Loading, Ready, Playing, Paused };
    Q_ENUM(State)

    explicit AudioEngine(QObject *parent = nullptr);
    ~AudioEngine() override;

    Q_INVOKABLE void load(const QString &path, const QString &title);
    Q_INVOKABLE void play();
    Q_INVOKABLE void pause();
    Q_INVOKABLE void togglePlay();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void seek(qint64 ms);
    Q_INVOKABLE void resetFx();

    State state() const { return m_state; }
    QString title() const { return m_title; }
    QString errorText() const { return m_error; }
    QStringList outputs() const { return m_outputNames; }
    int outputIndex() const { return m_outIndex; }
    void setOutputIndex(int i);
    QString info() const { return m_infoLines.join(QLatin1Char('\n')); }
    qint64 position() const;
    qint64 duration() const { return m_durationMs; }
    qreal loadProgress() const { return m_loadProgress; }
    qreal volume() const { return m_volume; }
    QVariantList spectrum() const { return m_spectrum; }
    qreal pulse() const { return m_pulse; }
    QVariantList waveform() const { return m_waveform; }
    QVariantList scope() const { return m_scope; }

    qreal filter() const;
    qreal echo() const;
    qreal echoTime() const;
    qreal reverb() const;
    qreal reverbSize() const;
    qreal bass() const;
    qreal width() const;
    bool brake() const;

    void setVolume(qreal v);
    void setFilter(qreal v);
    void setEcho(qreal v);
    void setEchoTime(qreal v);
    void setReverb(qreal v);
    void setReverbSize(qreal v);
    void setBass(qreal v);
    void setWidth(qreal v);
    void setBrake(bool b);

signals:
    void stateChanged();
    void titleChanged();
    void errorTextChanged();
    void infoChanged();
    void outputsChanged();
    void outputIndexChanged();
    void positionChanged();
    void durationChanged();
    void loadProgressChanged();
    void volumeChanged();
    void spectrumChanged();
    void waveformChanged();
    void fxChanged();
    void finished();          // la pista llegó al final

private:
    struct Core;              // estado compartido con el hilo de audio (ver .cpp)
    class Renderer;           // genera el audio (hilo de audio), común a las dos salidas
#ifndef ND_USE_OBOE
    class PcmSource;          // QIODevice que alimenta a QAudioSink
#endif

    void setState(State s);
    void fail(const QString &msg);
    bool ensureOutput();
    bool startOutput();
    void pauseOutput();
    void stopOutput();
#ifndef ND_USE_OBOE
    void createSink(const QAudioDevice &dev);
    void refreshOutputs();
    int pickOutput() const;
    void onOutputsChanged();
#endif
    void onBufferReady();
    void appendBuffer(const QAudioBuffer &b);   // convierte a Int16 estéreo a la frecuencia de salida
    void note(const QString &line);
    void onDecodeFinished();
    void onTick();

    std::unique_ptr<Core> m_core;
    std::unique_ptr<Renderer> m_renderer;
#ifdef ND_USE_OBOE
    std::shared_ptr<nd::OboeOutput> m_oboe;
#else
    PcmSource *m_source = nullptr;
    QAudioSink *m_sink = nullptr;
    QMediaDevices *m_mediaDevices = nullptr;
    QList<QAudioDevice> m_devices;
    QByteArray m_outId;
#endif
    QAudioDecoder *m_decoder = nullptr;
    int m_diagTicks = 0;
    QTimer m_tick;

    State m_state = Idle;
    QString m_title, m_error;
    QByteArray m_decoded;
    qint64 m_durationMs = 0;
    qreal m_loadProgress = 0;
    qreal m_volume = 0.8;
    qreal m_pulse = 0;
    QVariantList m_spectrum, m_waveform, m_scope;
    bool m_spectrumIdle = true;
    int m_sampleRate = 44100;
    QStringList m_infoLines;
    QStringList m_outputNames;
    int m_outIndex = -1;
    bool m_gotFirstBuffer = false;
    bool m_resumeAfterInterruption = false;   // iOS: sonaba cuando entró una llamada/Siri
    double m_rsPos = 0;            // estado del remuestreo entre buffers
    float m_prevL = 0, m_prevR = 0;
};
