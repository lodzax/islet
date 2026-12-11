#include "battery.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#include <cmath>

namespace {
const QString kService = QStringLiteral("org.freedesktop.UPower");
const QString kPath = QStringLiteral("/org/freedesktop/UPower");
const QString kDevPath = QStringLiteral("/org/freedesktop/UPower/devices/DisplayDevice");
const QString kDevIface = QStringLiteral("org.freedesktop.UPower.Device");
const QString kProps = QStringLiteral("org.freedesktop.DBus.Properties");

QDBusConnection bus() { return QDBusConnection::systemBus(); }

QVariantMap toMap(const QVariant &v)
{
    if (v.userType() == qMetaTypeId<QDBusArgument>()) {
        QVariantMap m;
        v.value<QDBusArgument>() >> m;
        return m;
    }
    return v.toMap();
}
}

Battery::Battery(QObject *parent)
    : QObject(parent)
{
    bus().connect(kService, kDevPath, kProps, QStringLiteral("PropertiesChanged"), this,
                  SLOT(onDeviceChanged(QDBusMessage)));
    bus().connect(kService, kPath, kProps, QStringLiteral("PropertiesChanged"), this,
                  SLOT(onUPowerChanged(QDBusMessage)));
    fetch();
}

int Battery::minutesLeft() const
{
    const qint64 secs = charging() ? m_timeToFull : m_timeToEmpty;
    return int(secs / 60);
}

void Battery::fetch()
{
    auto dev = QDBusMessage::createMethodCall(kService, kDevPath, kProps, QStringLiteral("GetAll"));
    dev << kDevIface;
    auto *w = new QDBusPendingCallWatcher(bus().asyncCall(dev), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w] {
        w->deleteLater();
        QDBusPendingReply<QVariantMap> r = *w;
        if (!r.isError())
            apply(r.value());
    });

    auto up = QDBusMessage::createMethodCall(kService, kPath, kProps, QStringLiteral("Get"));
    up << kService << QStringLiteral("OnBattery");
    auto *w2 = new QDBusPendingCallWatcher(bus().asyncCall(up), this);
    connect(w2, &QDBusPendingCallWatcher::finished, this, [this, w2] {
        w2->deleteLater();
        QDBusPendingReply<QDBusVariant> r = *w2;
        if (!r.isError())
            setPlugged(!r.value().variant().toBool(), false);
        m_ready = true;
    });
}

void Battery::onDeviceChanged(const QDBusMessage &msg)
{
    if (msg.arguments().size() >= 2)
        apply(toMap(msg.arguments().at(1)));
}

void Battery::onUPowerChanged(const QDBusMessage &msg)
{
    if (msg.arguments().size() < 2)
        return;
    const QVariantMap props = toMap(msg.arguments().at(1));
    if (props.contains(QStringLiteral("OnBattery")))
        setPlugged(!props.value(QStringLiteral("OnBattery")).toBool(), m_ready);
}

void Battery::apply(const QVariantMap &props)
{
    if (props.contains(QStringLiteral("IsPresent")))
        m_present = props.value(QStringLiteral("IsPresent")).toBool();
    if (props.contains(QStringLiteral("Percentage")))
        m_percent = int(std::lround(props.value(QStringLiteral("Percentage")).toDouble()));
    if (props.contains(QStringLiteral("State")))
        m_state = props.value(QStringLiteral("State")).toUInt();
    if (props.contains(QStringLiteral("TimeToEmpty")))
        m_timeToEmpty = props.value(QStringLiteral("TimeToEmpty")).toLongLong();
    if (props.contains(QStringLiteral("TimeToFull")))
        m_timeToFull = props.value(QStringLiteral("TimeToFull")).toLongLong();
    Q_EMIT changed();
}

void Battery::setPlugged(bool plugged, bool announce)
{
    if (plugged == m_pluggedIn)
        return;
    m_pluggedIn = plugged;
    Q_EMIT changed();
    if (announce)
        Q_EMIT pluggedInChanged(plugged);
}
