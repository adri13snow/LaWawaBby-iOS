#include <QCoreApplication>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>

#ifdef Q_OS_IOS
#include "IosPlatform.h"   // implementado en src/platform/AudioSession_ios.mm
#endif

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);

    QCoreApplication::setApplicationName(QStringLiteral("LaWawaBby"));
    QCoreApplication::setOrganizationName(QStringLiteral("SasaRecords"));
    QCoreApplication::setApplicationVersion(QStringLiteral("1.1.0"));

    // Estilo "Basic": permite personalizar fondo y contenido de los controles (look neón).
    QQuickStyle::setStyle(QStringLiteral("Basic"));

#ifdef Q_OS_IOS
    nd::ios::configureAudioSession();    // categoría "Playback": suena con el interruptor de silencio y en segundo plano
#endif

    QQmlApplicationEngine engine;
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
        []() { QCoreApplication::exit(-1); }, Qt::QueuedConnection);

    engine.loadFromModule("LaWawaBby", "Main");
    return app.exec();
}
