#include "LibraryModel.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRandomGenerator>
#include <QStandardPaths>

#include <algorithm>

LibraryModel::LibraryModel(QObject *parent) : QAbstractListModel(parent)
{
    load();
    addBundled();
}

int LibraryModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_items.size();
}

QVariant LibraryModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_items.size()) return {};
    const Item &it = m_items.at(index.row());
    switch (role) {
    case TitleRole: return it.title;
    case PathRole: return it.path;
    case SizeRole: return it.size;
    default: return {};
    }
}

QHash<int, QByteArray> LibraryModel::roleNames() const
{
    return {{TitleRole, "title"}, {PathRole, "path"}, {SizeRole, "size"}};
}

QString LibraryModel::libraryDir() const
{
    const QString d = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/library");
    QDir().mkpath(d);
    return d;
}

QString LibraryModel::indexFile() const
{
    QDir().mkpath(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/library.json");
}

QString LibraryModel::cleanTitle(const QString &fileName)
{
    QString t = QFileInfo(fileName).completeBaseName();
    t.replace(QLatin1Char('_'), QLatin1Char(' '));
    return t.simplified();
}

void LibraryModel::load()
{
    QFile f(indexFile());
    if (!f.open(QIODevice::ReadOnly)) return;
    const auto arr = QJsonDocument::fromJson(f.readAll()).array();
    for (const auto &v : arr) {
        const auto o = v.toObject();
        Item it{o.value("title").toString(), o.value("path").toString(), o.value("origin").toString(),
                qint64(o.value("size").toDouble())};
        if (QFile::exists(it.path)) m_items << it;        // descarta archivos que ya no existen
    }
}

// Música que viene con la app (assets/music): si falta en la biblioteca, se copia al arrancar.
void LibraryModel::addBundled()
{
#ifdef Q_OS_ANDROID
    const QDir bundled(QStringLiteral("assets:/music"));   // android/assets/music, va directo en el APK
#else
    const QDir bundled(QStringLiteral(":/music"));
#endif
    const QStringList names = bundled.entryList(QDir::Files, QDir::Name);
    bool added = false;
    for (const QString &name : names) {
        const QString origin = QStringLiteral("qrc:/music/") + name;
        if (std::any_of(m_items.cbegin(), m_items.cend(), [&](const Item &i) { return i.origin == origin; })) continue;
        const QString prefix = QCryptographicHash::hash(origin.toUtf8(), QCryptographicHash::Sha1).toHex().left(8);
        const QString dest = libraryDir() + QLatin1Char('/') + prefix + QLatin1Char('.') + QFileInfo(name).suffix().toLower();
        QFile::remove(dest);    // por si quedó una copia a medias
        if (!QFile::copy(bundled.filePath(name), dest)) { qWarning() << "[LaWawaBby] no se pudo copiar" << name; continue; }
        QFile::setPermissions(dest, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
        m_items << Item{cleanTitle(name), dest, origin, QFileInfo(dest).size()};
        added = true;
    }
    if (added) save();
}

void LibraryModel::save() const
{
    QJsonArray arr;
    for (const Item &it : m_items)
        arr.append(QJsonObject{{"title", it.title}, {"path", it.path}, {"origin", it.origin}, {"size", double(it.size)}});
    QFile f(indexFile());
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        f.write(QJsonDocument(arr).toJson(QJsonDocument::Compact));
}

int LibraryModel::importFiles(const QList<QUrl> &urls)
{
    m_importing = true;
    emit importingChanged();
    int added = 0;
    m_report.clear();

    for (const QUrl &url : urls) {
        const QString origin = url.toString();
        const auto dup = std::find_if(m_items.cbegin(), m_items.cend(),
                                      [&](const Item &i) { return i.origin == origin; });
        if (dup != m_items.cend()) { m_report << QStringLiteral("Already in your library: ") + dup->title; continue; }

        // En Android la URL es content://...; QFile sabe abrirla. En escritorio/iOS es file://.
        // Primero la URI codificada, tal como la entrega Android: toString() decodifica los espacios.
        QFile in(url.isLocalFile() ? url.toLocalFile() : url.toString(QUrl::FullyEncoded));
        if (!in.open(QIODevice::ReadOnly) && !url.isLocalFile()) {
            in.setFileName(origin);
            in.open(QIODevice::ReadOnly);
        }
        if (!in.isOpen()) { m_report << QStringLiteral("Cannot open: ") + url.fileName() + QStringLiteral(" - ") + in.errorString(); continue; }

        QString name = QFileInfo(url.fileName()).fileName();
        if (name.isEmpty()) name = QStringLiteral("track");
        for (const QChar bad : QStringLiteral("\\/:*?\"<>|")) name.replace(bad, QLatin1Char('_'));
        const QString prefix = QCryptographicHash::hash(origin.toUtf8(), QCryptographicHash::Sha1).toHex().left(8);
        // En disco solo hash + extensión; el nombre original queda como título.
        const QString ext = QFileInfo(name).suffix().toLower();
        QString dest = libraryDir() + QLatin1Char('/') + prefix;
        if (!ext.isEmpty()) dest += QLatin1Char('.') + ext;

        QFile out(dest);
        if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            m_report << QStringLiteral("Cannot save: ") + out.errorString();
            continue;
        }
        bool ok = true;
        // Se lee hasta que no quede nada: algunos proveedores no informan bien del tamaño.
        for (;;) {
            const QByteArray chunk = in.read(1 << 20);
            if (chunk.isEmpty()) break;
            if (out.write(chunk) != chunk.size()) { ok = false; break; }
            QCoreApplication::processEvents();               // mantiene la UI viva con archivos grandes
        }
        ok = ok && out.flush();
        const qint64 copied = out.size();
        // close() borra el error: hay que guardarlo antes.
        const QString writeError = out.errorString();
        const qint64 reported = in.size();
        out.close();
        if (!ok || copied == 0 || in.error() != QFileDevice::NoError) {
            QFile::remove(dest);
            const QString why = !ok ? QStringLiteral("write: ") + writeError
                        : copied == 0 ? QStringLiteral("the file arrived empty")
                        : QStringLiteral("read: ") + in.errorString();
            m_report << QStringLiteral("Copy failed: %1 - %2 (%3 of %4 MB)")
                            .arg(name, why).arg(copied / 1048576.0, 0, 'f', 1).arg(reported / 1048576.0, 0, 'f', 1);
            continue;
        }

        beginInsertRows({}, m_items.size(), m_items.size());
        m_items << Item{cleanTitle(name), dest, origin, QFileInfo(dest).size()};
        endInsertRows();
        ++added;
    }

    if (!m_report.isEmpty()) qWarning().noquote() << "[LaWawaBby] IMPORT" << importReport();
    if (added) { save(); emit countChanged(); }
    m_importing = false;
    emit importingChanged();
    return added;
}

void LibraryModel::remove(int row)
{
    if (row < 0 || row >= m_items.size()) return;
    beginRemoveRows({}, row, row);
    QFile::remove(m_items.at(row).path);
    m_items.removeAt(row);
    endRemoveRows();
    if (m_current == row) { m_current = -1; emit currentIndexChanged(); }
    else if (m_current > row) { --m_current; emit currentIndexChanged(); }
    save();
    emit countChanged();
}

QString LibraryModel::pathAt(int row) const { return row >= 0 && row < m_items.size() ? m_items.at(row).path : QString(); }
QString LibraryModel::titleAt(int row) const { return row >= 0 && row < m_items.size() ? m_items.at(row).title : QString(); }

void LibraryModel::setCurrentIndex(int i)
{
    if (i < -1 || i >= m_items.size() || i == m_current) return;
    m_current = i;
    emit currentIndexChanged();
}

void LibraryModel::setShuffle(bool s)
{
    if (m_shuffle == s) return;
    m_shuffle = s;
    emit shuffleChanged();
}

int LibraryModel::nextIndex() const
{
    if (m_items.isEmpty()) return -1;
    if (m_shuffle && m_items.size() > 1) {
        int r;
        do { r = int(QRandomGenerator::global()->bounded(m_items.size())); } while (r == m_current);
        return r;
    }
    return (m_current + 1) % m_items.size();              // al final vuelve al principio
}

int LibraryModel::previousIndex() const
{
    if (m_items.isEmpty()) return -1;
    return m_current <= 0 ? m_items.size() - 1 : m_current - 1;
}
