#include "imageproviders.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QIcon>
#include <QThread>
#include <QMutexLocker>
#include <QUrl>

IconProvider::IconProvider()
    : QQuickImageProvider(QQuickImageProvider::Image)
{
}

QImage IconProvider::requestImage(const QString &rawId, QSize *size, const QSize &requestedSize)
{
    const QString id = QUrl::fromPercentEncoding(rawId.toUtf8());
    const QSize want = requestedSize.isValid() && !requestedSize.isEmpty() ? requestedSize : QSize(64, 64);

    // Icon themes (and KDE's icon engine) must only be touched from the GUI
    // thread; QML may ask from its loader thread.
    QImage result;
    auto load = [&] {
        QIcon icon;
        if (id.startsWith(QLatin1Char('/')) && QFileInfo::exists(id))
            icon = QIcon(id);
        else if (!id.isEmpty())
            icon = QIcon::fromTheme(id);
        if (icon.isNull())
            icon = QIcon::fromTheme(QStringLiteral("application-x-executable"));
        result = icon.pixmap(want).toImage();
    };
    if (QThread::currentThread() == qApp->thread())
        load();
    else
        QMetaObject::invokeMethod(qApp, load, Qt::BlockingQueuedConnection);

    if (size)
        *size = result.size();
    return result;
}

NotificationImages::NotificationImages()
    : QQuickImageProvider(QQuickImageProvider::Image)
{
}

QString NotificationImages::store(const QImage &image)
{
    QMutexLocker lock(&m_lock);
    const QString key = QStringLiteral("n%1").arg(++m_counter);
    m_images.insert(key, image);
    m_order.append(key);
    while (m_order.size() > 24)
        m_images.remove(m_order.takeFirst());
    return QStringLiteral("image://notif/") + key;
}

QImage NotificationImages::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    QImage img;
    {
        QMutexLocker lock(&m_lock);
        img = m_images.value(id);
    }
    if (!img.isNull() && requestedSize.isValid() && !requestedSize.isEmpty())
        img = img.scaled(requestedSize, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    if (size)
        *size = img.size();
    return img;
}
