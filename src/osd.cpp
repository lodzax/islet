#include "osd.h"

#include <QDBusConnection>

Osd::Osd(QObject *parent)
    : QObject(parent)
{
    auto bus = QDBusConnection::sessionBus();
    const QString service = QStringLiteral("org.kde.plasmashell");
    const QString path = QStringLiteral("/org/kde/osdService");
    const QString iface = QStringLiteral("org.kde.osdService");
    const bool a = bus.connect(service, path, iface, QStringLiteral("osdProgress"), this,
                               SLOT(onProgress(QString, int, int, QString)));
    const bool b = bus.connect(service, path, iface, QStringLiteral("osdText"), this, SLOT(onText(QString, QString)));
    if (!a || !b)
        qWarning("islet: could not subscribe to Plasma's OSD signals");
}

void Osd::onProgress(const QString &icon, int percent, int maximum, const QString &text)
{
    Q_EMIT progress(icon, percent, maximum, text);
}

void Osd::onText(const QString &icon, const QString &text)
{
    Q_EMIT message(icon, text);
}
