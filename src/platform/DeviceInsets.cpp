#include "DeviceInsets.h"

#include <QGuiApplication>
#include <QScreen>
#include <QTimer>

#include <algorithm>

#ifdef Q_OS_IOS
#include "IosPlatform.h"
#endif

DeviceInsets::DeviceInsets(QObject *parent) : QObject(parent)
{
#if defined(Q_OS_IOS)
    m_top = 47;       // valores típicos de un iPhone con notch hasta que se pueda medir
    m_bottom = 34;
#elif defined(Q_OS_ANDROID)
    m_top = 30;
    m_bottom = 10;
#else
    m_top = 12;
    m_bottom = 0;
#endif

#ifdef Q_OS_IOS
    // La ventana nativa puede no existir aún cuando se crea el singleton: se mide varias veces.
    for (const int ms : {0, 300, 1200})
        QTimer::singleShot(ms, this, [this]() { refresh(); });

    connect(qGuiApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState s) {
        if (s == Qt::ApplicationActive) refresh();
    });
    if (QScreen *screen = QGuiApplication::primaryScreen()) {
        auto later = [this]() { QTimer::singleShot(150, this, [this]() { refresh(); }); };
        connect(screen, &QScreen::orientationChanged, this, later);
        connect(screen, &QScreen::geometryChanged, this, later);
    }
#endif
}

void DeviceInsets::refresh()
{
#ifdef Q_OS_IOS
    const nd::ios::Insets i = nd::ios::safeAreaInsets();
    if (!i.valid) return;
    const qreal top = std::max<qreal>(i.top, 20);   // iPhone sin notch: margen mínimo bajo el borde
    const qreal bottom = i.bottom;
    if (qFuzzyCompare(top, m_top) && qFuzzyCompare(bottom, m_bottom)) return;
    m_top = top;
    m_bottom = bottom;
    emit changed();
#endif
}
