#include "shelf.h"

#include <QCryptographicHash>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QIcon>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QMimeDatabase>
#include <QProcess>
#include <QStandardPaths>

namespace {

QString storePath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/islet/shelf.json");
}

constexpr int kMaxItems = 30;
constexpr int kMaxText = 64 * 1024;

}

// ---------------------------------------------------------------- helpers

namespace Desktop {

QString iconUrl(const QString &iconName)
{
    return QStringLiteral("image://icon/") + QString::fromUtf8(QUrl::toPercentEncoding(iconName));
}

QString iconForFile(const QString &path)
{
    static QMimeDatabase db;
    const QFileInfo fi(path);
    const QMimeType mt = fi.isDir() ? db.mimeTypeForName(QStringLiteral("inode/directory")) : db.mimeTypeForFile(fi);
    QString icon = mt.iconName();
    if (!QIcon::hasThemeIcon(icon))
        icon = mt.genericIconName();
    if (!QIcon::hasThemeIcon(icon))
        icon = QStringLiteral("text-x-generic");
    return icon;
}

QString thumbnailFor(const QString &path)
{
    const QFileInfo fi(path);
    if (!fi.isFile())
        return {};
    // Thumbnails Dolphin & co. already generated (freedesktop thumbnail spec).
    const QByteArray uri = QUrl::fromLocalFile(fi.absoluteFilePath()).toEncoded();
    const QString hash = QString::fromLatin1(QCryptographicHash::hash(uri, QCryptographicHash::Md5).toHex());
    const QString cache = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + QStringLiteral("/thumbnails/");
    for (const char *size : {"large", "normal", "x-large"}) {
        const QString t = cache + QLatin1String(size) + QLatin1Char('/') + hash + QStringLiteral(".png");
        if (QFileInfo::exists(t))
            return QUrl::fromLocalFile(t).toString();
    }
    static QMimeDatabase db;
    const QString mime = db.mimeTypeForFile(fi).name();
    if (mime.startsWith(QLatin1String("image/")) && fi.size() < 40 * 1024 * 1024 && !mime.contains(QLatin1String("svg")))
        return QUrl::fromLocalFile(fi.absoluteFilePath()).toString();
    return {};
}

QString sizeText(qint64 bytes)
{
    return QLocale().formattedDataSize(bytes, bytes < 1000 * 1000 ? 0 : 1, QLocale::DataSizeSIFormat);
}

void reveal(const QString &path)
{
    QDBusMessage msg = QDBusMessage::createMethodCall(QStringLiteral("org.freedesktop.FileManager1"),
                                                      QStringLiteral("/org/freedesktop/FileManager1"),
                                                      QStringLiteral("org.freedesktop.FileManager1"),
                                                      QStringLiteral("ShowItems"));
    msg << QStringList{QUrl::fromLocalFile(path).toString()} << QString();
    QDBusConnection::sessionBus().asyncCall(msg);
}

void open(const QString &pathOrUrl)
{
    const QUrl url = pathOrUrl.startsWith(QLatin1Char('/')) ? QUrl::fromLocalFile(pathOrUrl) : QUrl(pathOrUrl);
    QDesktopServices::openUrl(url);
}

void copyText(const QString &text)
{
    // A layer-shell surface without keyboard focus cannot own the Wayland
    // clipboard itself, so hand the text to Klipper (or wl-copy).
    auto *iface = QDBusConnection::sessionBus().interface();
    if (iface && iface->isServiceRegistered(QStringLiteral("org.kde.klipper"))) {
        QDBusMessage msg = QDBusMessage::createMethodCall(QStringLiteral("org.kde.klipper"), QStringLiteral("/klipper"),
                                                          QStringLiteral("org.kde.klipper.klipper"),
                                                          QStringLiteral("setClipboardContents"));
        msg << text;
        QDBusConnection::sessionBus().asyncCall(msg);
        return;
    }
    QProcess::startDetached(QStringLiteral("wl-copy"), {QStringLiteral("--"), text});
}

}

// ---------------------------------------------------------------- Shelf

Shelf::Shelf(QObject *parent)
    : QObject(parent)
{
    load();
}

QVariantMap Shelf::describeUrl(const QUrl &url) const
{
    QVariantMap m;
    if (url.isLocalFile()) {
        const QFileInfo fi(url.toLocalFile());
        if (!fi.exists())
            return {};
        const QString path = fi.absoluteFilePath();
        m[QStringLiteral("key")] = QUrl::fromLocalFile(path).toString();
        m[QStringLiteral("kind")] = fi.isDir() ? QStringLiteral("folder") : QStringLiteral("file");
        m[QStringLiteral("url")] = QUrl::fromLocalFile(path).toString();
        m[QStringLiteral("path")] = path;
        m[QStringLiteral("name")] = fi.fileName().isEmpty() ? path : fi.fileName();
        m[QStringLiteral("icon")] = Desktop::iconUrl(Desktop::iconForFile(path));
        m[QStringLiteral("thumb")] = Desktop::thumbnailFor(path);
        m[QStringLiteral("detail")] = fi.isDir() ? tr("Folder") : Desktop::sizeText(fi.size());
        return m;
    }
    if (url.scheme().startsWith(QLatin1String("http"))) {
        m[QStringLiteral("key")] = url.toString();
        m[QStringLiteral("kind")] = QStringLiteral("link");
        m[QStringLiteral("url")] = url.toString();
        m[QStringLiteral("name")] = url.host() + (url.path().size() > 1 ? url.path() : QString());
        m[QStringLiteral("icon")] = Desktop::iconUrl(QStringLiteral("internet-web-browser"));
        m[QStringLiteral("thumb")] = QString();
        m[QStringLiteral("detail")] = url.host();
        return m;
    }
    return {};
}

QVariantMap Shelf::describeText(const QString &text) const
{
    QVariantMap m;
    const QString t = text.left(kMaxText);
    QString first = t.trimmed().section(QLatin1Char('\n'), 0, 0).simplified();
    if (first.size() > 80)
        first = first.left(80) + QChar(0x2026);
    m[QStringLiteral("key")] = QStringLiteral("text:") + t;
    m[QStringLiteral("kind")] = QStringLiteral("text");
    m[QStringLiteral("text")] = t;
    m[QStringLiteral("name")] = first;
    m[QStringLiteral("icon")] = Desktop::iconUrl(QStringLiteral("text-plain"));
    m[QStringLiteral("thumb")] = QString();
    m[QStringLiteral("detail")] = tr("Text");
    return m;
}

bool Shelf::contains(const QString &key) const
{
    for (const QVariant &v : m_items) {
        if (v.toMap().value(QStringLiteral("key")).toString() == key)
            return true;
    }
    return false;
}

int Shelf::addUrls(const QList<QUrl> &urls)
{
    int added = 0;
    for (const QUrl &u : urls) {
        QVariantMap m = describeUrl(u);
        if (m.isEmpty() || contains(m.value(QStringLiteral("key")).toString()))
            continue;
        m_items.prepend(m);
        ++added;
    }
    if (added) {
        while (m_items.size() > kMaxItems)
            m_items.removeLast();
        save();
        Q_EMIT itemsChanged();
    }
    return added;
}

void Shelf::addText(const QString &text)
{
    if (text.trimmed().isEmpty())
        return;
    // A dropped link arrives as text too.
    const QUrl asUrl(text.trimmed(), QUrl::StrictMode);
    if (asUrl.isValid() && (asUrl.scheme().startsWith(QLatin1String("http")) || asUrl.isLocalFile())
        && !text.trimmed().contains(QLatin1Char(' '))) {
        addUrls({asUrl});
        return;
    }
    QVariantMap m = describeText(text);
    if (contains(m.value(QStringLiteral("key")).toString()))
        return;
    m_items.prepend(m);
    while (m_items.size() > kMaxItems)
        m_items.removeLast();
    save();
    Q_EMIT itemsChanged();
}

void Shelf::remove(int index)
{
    if (index < 0 || index >= m_items.size())
        return;
    m_items.removeAt(index);
    save();
    Q_EMIT itemsChanged();
}

void Shelf::clear()
{
    if (m_items.isEmpty())
        return;
    m_items.clear();
    save();
    Q_EMIT itemsChanged();
}

void Shelf::activate(int index)
{
    if (index < 0 || index >= m_items.size())
        return;
    const QVariantMap m = m_items.at(index).toMap();
    if (m.value(QStringLiteral("kind")) == QLatin1String("text"))
        Desktop::copyText(m.value(QStringLiteral("text")).toString());
    else
        Desktop::open(m.value(QStringLiteral("url")).toString());
}

void Shelf::reveal(int index)
{
    if (index < 0 || index >= m_items.size())
        return;
    const QString path = m_items.at(index).toMap().value(QStringLiteral("path")).toString();
    if (!path.isEmpty())
        Desktop::reveal(path);
}

QStringList Shelf::fileUrls() const
{
    QStringList out;
    for (const QVariant &v : m_items) {
        const QVariantMap m = v.toMap();
        if (!m.value(QStringLiteral("path")).toString().isEmpty())
            out << m.value(QStringLiteral("url")).toString();
    }
    return out;
}

void Shelf::prune()
{
    bool changed = false;
    for (int i = int(m_items.size()) - 1; i >= 0; --i) {
        const QString path = m_items.at(i).toMap().value(QStringLiteral("path")).toString();
        if (!path.isEmpty() && !QFileInfo::exists(path)) {
            m_items.removeAt(i);
            changed = true;
        }
    }
    if (changed) {
        save();
        Q_EMIT itemsChanged();
    }
}

void Shelf::load()
{
    QFile f(storePath());
    if (!f.open(QIODevice::ReadOnly))
        return;
    const QJsonArray arr = QJsonDocument::fromJson(f.readAll()).array();
    for (const QJsonValue &v : arr) {
        const QJsonObject o = v.toObject();
        QVariantMap m = o.contains(QStringLiteral("text")) ? describeText(o.value(QStringLiteral("text")).toString())
                                                          : describeUrl(QUrl(o.value(QStringLiteral("url")).toString()));
        if (!m.isEmpty())
            m_items << m;
    }
}

void Shelf::save() const
{
    QJsonArray arr;
    for (const QVariant &v : m_items) {
        const QVariantMap m = v.toMap();
        QJsonObject o;
        if (m.value(QStringLiteral("kind")) == QLatin1String("text"))
            o[QStringLiteral("text")] = m.value(QStringLiteral("text")).toString();
        else
            o[QStringLiteral("url")] = m.value(QStringLiteral("url")).toString();
        arr << o;
    }
    QDir().mkpath(QFileInfo(storePath()).absolutePath());
    QFile f(storePath());
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        f.write(QJsonDocument(arr).toJson(QJsonDocument::Compact));
}
