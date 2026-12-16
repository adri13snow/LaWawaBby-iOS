// LaWawaBby - NIGHT DRIVE
// Biblioteca del usuario ("GARAGE"). Importa copiando los archivos a la carpeta privada de la app:
// así no hacen falta permisos de almacenamiento en Android/iOS y las URIs content:// dejan de ser un problema.
#pragma once

#include <QAbstractListModel>
#include <QList>
#include <QQmlEngine>
#include <QStringList>
#include <QUrl>

class LibraryModel : public QAbstractListModel
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Library)
    QML_SINGLETON

    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(int currentIndex READ currentIndex WRITE setCurrentIndex NOTIFY currentIndexChanged)
    Q_PROPERTY(bool shuffle READ shuffle WRITE setShuffle NOTIFY shuffleChanged)
    Q_PROPERTY(bool importing READ importing NOTIFY importingChanged)

public:
    enum Roles { TitleRole = Qt::UserRole + 1, PathRole, SizeRole };

    explicit LibraryModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return m_items.size(); }
    int currentIndex() const { return m_current; }
    void setCurrentIndex(int i);
    bool shuffle() const { return m_shuffle; }
    void setShuffle(bool s);
    bool importing() const { return m_importing; }

    Q_INVOKABLE QString importReport() const { return m_report.join(QLatin1Char('\n')); }
    Q_INVOKABLE int importFiles(const QList<QUrl> &urls);   // devuelve cuántas se añadieron
    Q_INVOKABLE void remove(int row);
    Q_INVOKABLE QString pathAt(int row) const;
    Q_INVOKABLE QString titleAt(int row) const;
    Q_INVOKABLE int nextIndex() const;       // -1 si no hay siguiente
    Q_INVOKABLE int previousIndex() const;

signals:
    void countChanged();
    void currentIndexChanged();
    void shuffleChanged();
    void importingChanged();
    void importFailed(const QString &fileName);

private:
    struct Item {
        QString title;
        QString path;     // ruta local dentro de la carpeta de la app
        QString origin;   // URL original (para no duplicar)
        qint64 size = 0;
    };

    QString libraryDir() const;
    QString indexFile() const;
    void load();
    void addBundled();
    void save() const;
    static QString cleanTitle(const QString &fileName);

    QList<Item> m_items;
    int m_current = -1;
    bool m_shuffle = false;
    bool m_importing = false;
    QStringList m_report;          // por qué no entró cada archivo en la última importación
};
