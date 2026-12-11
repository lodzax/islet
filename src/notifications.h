#pragma once

#include <QDBusMessage>
#include <QObject>
#include <QVariantMap>

class BusMonitorThread;
class NotificationImages;
class Shell;

// Mirror of desktop notifications. Plasma keeps owning
// org.freedesktop.Notifications; the Notify() calls applications make are
// observed through the shared BusMonitorThread.
class Notifications : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY availableChanged)
    Q_PROPERTY(bool doNotDisturb READ doNotDisturb NOTIFY doNotDisturbChanged)

public:
    Notifications(BusMonitorThread *monitor, NotificationImages *images, Shell *shell, QObject *parent = nullptr);

    bool available() const { return m_available; }
    bool doNotDisturb() const { return m_dnd; }

Q_SIGNALS:
    // appName, summary, body, iconSource, urgency, desktopEntry, replacesId
    void received(const QVariantMap &notification);
    void availableChanged();
    void doNotDisturbChanged();

private Q_SLOTS:
    void onServerPropertiesChanged(const QDBusMessage &msg);

private:
    void handle(const QVariantMap &raw);

    NotificationImages *m_images = nullptr;
    Shell *m_shell = nullptr;
    bool m_available = true;
    bool m_dnd = false;
};
