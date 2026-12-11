#pragma once

#include <QHash>
#include <QImage>
#include <QMutex>
#include <QQuickImageProvider>
#include <QStringList>

// image://icon/<name or absolute path> -> themed icon
class IconProvider : public QQuickImageProvider
{
public:
    IconProvider();
    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;
};

// image://notif/<key> -> raw image-data pushed by a notification
class NotificationImages : public QQuickImageProvider
{
public:
    NotificationImages();
    QString store(const QImage &image); // returns the full image:// url
    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;

private:
    QMutex m_lock;
    QHash<QString, QImage> m_images;
    QStringList m_order;
    quint64 m_counter = 0;
};
