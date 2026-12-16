// LaWawaBby - NIGHT DRIVE
// Márgenes de zona segura (notch, Dynamic Island, barra de gestos) para el QML.
// iOS: se miden en la ventana real. Android y escritorio: valores fijos.
#pragma once

#include <QObject>
#include <QQmlEngine>

class DeviceInsets : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Insets)
    QML_SINGLETON

    Q_PROPERTY(qreal top READ top NOTIFY changed)
    Q_PROPERTY(qreal bottom READ bottom NOTIFY changed)

public:
    explicit DeviceInsets(QObject *parent = nullptr);

    qreal top() const { return m_top; }
    qreal bottom() const { return m_bottom; }

signals:
    void changed();

private:
    void refresh();

    qreal m_top = 12;
    qreal m_bottom = 0;
};
