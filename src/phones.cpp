#include "phones.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QDBusVariant>
#include <QTimer>

namespace {
const QString kService = QStringLiteral("org.kde.kdeconnect");
const QString kDaemonPath = QStringLiteral("/modules/kdeconnect");
const QString kDaemonIface = QStringLiteral("org.kde.kdeconnect.daemon");
const QString kDeviceIface = QStringLiteral("org.kde.kdeconnect.device");
}

Phones::Phones(QObject *parent)
    : QObject(parent)
{
    auto bus = QDBusConnection::sessionBus();
    auto *watcher = new QDBusServiceWatcher(kService, bus, QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(watcher, &QDBusServiceWatcher::serviceOwnerChanged, this, &Phones::scheduleRefresh);
    for (const char *sig : {"deviceAdded", "deviceRemoved", "deviceVisibilityChanged", "deviceListChanged"})
        bus.connect(kService, kDaemonPath, kDaemonIface, QLatin1String(sig), this, SLOT(scheduleRefresh()));
    // A device's reachability changes on its own object.
    bus.connect(kService, QString(), kDeviceIface, QStringLiteral("reachableChanged"), this, SLOT(scheduleRefresh()));
    scheduleRefresh();
}

void Phones::scheduleRefresh()
{
    if (m_refreshQueued)
        return;
    m_refreshQueued = true;
    QTimer::singleShot(300, this, [this] {
        m_refreshQueued = false;
        refresh();
    });
}

void Phones::refresh()
{
    auto bus = QDBusConnection::sessionBus();
    const bool up = bus.interface() && bus.interface()->isServiceRegistered(kService);
    if (up != m_available) {
        m_available = up;
        Q_EMIT availableChanged();
    }
    if (!up) {
        if (!m_devices.isEmpty()) {
            m_devices.clear();
            Q_EMIT devicesChanged();
        }
        return;
    }
    const int gen = ++m_generation;
    QDBusMessage msg = QDBusMessage::createMethodCall(kService, kDaemonPath, kDaemonIface, QStringLiteral("devices"));
    msg << true << true; // only reachable, only paired
    auto *w = new QDBusPendingCallWatcher(bus.asyncCall(msg, 2000), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w, gen] {
        w->deleteLater();
        QDBusPendingReply<QStringList> reply = *w;
        if (gen != m_generation)
            return;
        const QStringList ids = reply.isValid() ? reply.value() : QStringList();
        auto *list = new QVariantList;
        auto *left = new int(int(ids.size()));
        auto finish = [this, list, left, gen] {
            if (gen == m_generation && *list != m_devices) {
                m_devices = *list;
                Q_EMIT devicesChanged();
            }
            delete list;
            delete left;
        };
        if (ids.isEmpty()) {
            finish();
            return;
        }
        for (const QString &id : ids) {
            QDBusMessage get = QDBusMessage::createMethodCall(kService, kDaemonPath + QStringLiteral("/devices/") + id,
                                                              QStringLiteral("org.freedesktop.DBus.Properties"),
                                                              QStringLiteral("GetAll"));
            get << kDeviceIface;
            auto *gw = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(get, 2000), this);
            connect(gw, &QDBusPendingCallWatcher::finished, this, [gw, id, list, left, finish] {
                gw->deleteLater();
                QDBusPendingReply<QVariantMap> r = *gw;
                if (r.isValid()) {
                    const QVariantMap p = r.value();
                    QVariantMap d;
                    d[QStringLiteral("id")] = id;
                    d[QStringLiteral("name")] = p.value(QStringLiteral("name")).toString();
                    d[QStringLiteral("type")] = p.value(QStringLiteral("type")).toString();
                    *list << d;
                }
                if (--*left == 0)
                    finish();
            });
        }
    });
}

void Phones::send(const QString &deviceId, const QStringList &urls)
{
    if (deviceId.isEmpty() || urls.isEmpty())
        return;
    QDBusMessage msg = QDBusMessage::createMethodCall(kService, kDaemonPath + QStringLiteral("/devices/") + deviceId + QStringLiteral("/share"),
                                                      QStringLiteral("org.kde.kdeconnect.device.share"),
                                                      QStringLiteral("shareUrls"));
    msg << urls;
    QDBusConnection::sessionBus().asyncCall(msg);
    QString name;
    for (const QVariant &v : m_devices) {
        if (v.toMap().value(QStringLiteral("id")) == deviceId)
            name = v.toMap().value(QStringLiteral("name")).toString();
    }
    Q_EMIT sent(name, int(urls.size()));
}

void Phones::sendText(const QString &deviceId, const QString &text)
{
    if (deviceId.isEmpty() || text.isEmpty())
        return;
    QDBusMessage msg = QDBusMessage::createMethodCall(kService, kDaemonPath + QStringLiteral("/devices/") + deviceId + QStringLiteral("/share"),
                                                      QStringLiteral("org.kde.kdeconnect.device.share"),
                                                      QStringLiteral("shareText"));
    msg << text;
    QDBusConnection::sessionBus().asyncCall(msg);
}
