#include "notifications.h"

#include "busmonitor.h"
#include "imageproviders.h"
#include "shell.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#include <QFileInfo>
#include <QImage>
#include <QTextDocumentFragment>
#include <QUrl>

// ---- main-thread side ---------------------------------------------------

Notifications::Notifications(BusMonitorThread *monitor, NotificationImages *images, Shell *shell, QObject *parent)
    : QObject(parent)
    , m_images(images)
    , m_shell(shell)
{
    connect(monitor, &BusMonitorThread::notify, this, &Notifications::handle, Qt::QueuedConnection);
    connect(
        monitor, &BusMonitorThread::failed, this,
        [this](const QString &why) {
            qWarning("islet: notification mirroring unavailable: %s", qPrintable(why));
            m_available = false;
            Q_EMIT availableChanged();
        },
        Qt::QueuedConnection);

    // Follow Plasma's Do Not Disturb.
    auto bus = QDBusConnection::sessionBus();
    const QString svc = QStringLiteral("org.freedesktop.Notifications");
    const QString path = QStringLiteral("/org/freedesktop/Notifications");
    bus.connect(svc, path, QStringLiteral("org.freedesktop.DBus.Properties"), QStringLiteral("PropertiesChanged"),
                this, SLOT(onServerPropertiesChanged(QDBusMessage)));
    auto get = QDBusMessage::createMethodCall(svc, path, QStringLiteral("org.freedesktop.DBus.Properties"),
                                              QStringLiteral("Get"));
    get << svc << QStringLiteral("Inhibited");
    auto *w = new QDBusPendingCallWatcher(bus.asyncCall(get), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w] {
        w->deleteLater();
        QDBusPendingReply<QDBusVariant> r = *w;
        if (!r.isError() && r.value().variant().toBool() != m_dnd) {
            m_dnd = r.value().variant().toBool();
            Q_EMIT doNotDisturbChanged();
        }
    });
}

void Notifications::onServerPropertiesChanged(const QDBusMessage &msg)
{
    if (msg.arguments().size() < 2)
        return;
    QVariantMap props;
    const QVariant v = msg.arguments().at(1);
    if (v.userType() == qMetaTypeId<QDBusArgument>())
        v.value<QDBusArgument>() >> props;
    if (props.contains(QStringLiteral("Inhibited"))) {
        const bool dnd = props.value(QStringLiteral("Inhibited")).toBool();
        if (dnd != m_dnd) {
            m_dnd = dnd;
            Q_EMIT doNotDisturbChanged();
        }
    }
}

static QString toUrl(const QString &pathOrUrl)
{
    if (pathOrUrl.startsWith(QLatin1String("file://")))
        return pathOrUrl;
    if (pathOrUrl.startsWith(QLatin1Char('/')))
        return QUrl::fromLocalFile(pathOrUrl).toString();
    return {};
}

static QString plainText(QString s)
{
    s = s.trimmed();
    if (s.contains(QLatin1Char('<')) || s.contains(QLatin1Char('&'))) {
        s.replace(QLatin1Char('\n'), QLatin1String("<br>"));
        s = QTextDocumentFragment::fromHtml(s).toPlainText();
    }
    return s.trimmed();
}

void Notifications::handle(const QVariantMap &raw)
{
    QVariantMap n;
    const QString appName = raw.value(QStringLiteral("appName")).toString();
    const QString entry = raw.value(QStringLiteral("desktopEntry")).toString();
    n[QStringLiteral("appName")] = appName;
    n[QStringLiteral("desktopEntry")] = entry;
    n[QStringLiteral("summary")] = plainText(raw.value(QStringLiteral("summary")).toString());
    n[QStringLiteral("body")] = plainText(raw.value(QStringLiteral("body")).toString());
    n[QStringLiteral("urgency")] = raw.value(QStringLiteral("urgency"), 1);
    n[QStringLiteral("replacesId")] = raw.value(QStringLiteral("replacesId"));
    n[QStringLiteral("timeout")] = raw.value(QStringLiteral("timeout"));

    // Large picture (avatar, album art...) per the spec's precedence, plus the
    // app's own icon for the little badge.
    QString picture;
    const QImage img = raw.value(QStringLiteral("image")).value<QImage>();
    if (!img.isNull())
        picture = m_images->store(img);
    // image-path may be a file/URI or a themed icon name (libnotify's
    // notify-send puts its -i argument there).
    const QString imagePath = raw.value(QStringLiteral("imagePath")).toString();
    const QString imageIconName = toUrl(imagePath).isEmpty() ? imagePath : QString();
    if (picture.isEmpty())
        picture = toUrl(imagePath);

    const QString appIcon = raw.value(QStringLiteral("appIcon")).toString();
    QString icon;
    if (!toUrl(appIcon).isEmpty()) {
        if (picture.isEmpty())
            picture = toUrl(appIcon);
    } else if (!appIcon.isEmpty()) {
        icon = appIcon;
    }
    if (!imageIconName.isEmpty()) {
        if (icon.isEmpty())
            icon = imageIconName;
        else if (picture.isEmpty() && imageIconName != icon)
            picture = QStringLiteral("image://icon/") + QString::fromUtf8(QUrl::toPercentEncoding(imageIconName));
    }
    if (icon.isEmpty() && m_shell)
        icon = m_shell->iconForDesktopEntry(entry);
    if (icon.isEmpty() && !entry.isEmpty())
        icon = entry;
    if (icon.isEmpty())
        icon = QStringLiteral("preferences-desktop-notification-bell");

    n[QStringLiteral("picture")] = picture;
    n[QStringLiteral("icon")] = icon.startsWith(QLatin1String("file://"))
        ? icon
        : QStringLiteral("image://icon/") + QString::fromUtf8(QUrl::toPercentEncoding(icon));
    Q_EMIT received(n);
}
