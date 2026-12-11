#include "shell.h"

#include <QFile>
#include <QHash>
#include <QProcess>
#include <QRegion>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>
#include <QtMath>

Shell::Shell(QObject *parent)
    : QObject(parent)
{
}

void Shell::setWindow(QWindow *window)
{
    m_window = window;
    // The platform surface may not exist yet when QML first reports its
    // geometry; re-apply once it is exposed.
    connect(window, &QWindow::visibleChanged, this, [this] {
        m_applied = QRect();
        applyRegion();
    });
}

void Shell::setInputRegion(qreal x, qreal y, qreal w, qreal h)
{
    QRect r(qFloor(x), qFloor(y), qCeil(w), qCeil(h));
    if (r.width() < 1 || r.height() < 1)
        r = QRect(0, 0, 1, 1); // an empty mask would mean "whole surface"
    m_region = r;
    // Coalesce the many updates a spring animation produces into one per
    // event-loop pass.
    if (!m_pending) {
        m_pending = true;
        QTimer::singleShot(0, this, [this] {
            m_pending = false;
            applyRegion();
        });
    }
}

void Shell::applyRegion()
{
    if (!m_window || !m_window->isVisible() || m_region.isNull() || m_region == m_applied)
        return;
    m_window->setMask(QRegion(m_region));
    m_applied = m_region;
}

static QString findDesktopFile(const QString &entry)
{
    QString id = entry;
    if (!id.endsWith(QLatin1String(".desktop")))
        id += QLatin1String(".desktop");
    QString path = QStandardPaths::locate(QStandardPaths::ApplicationsLocation, id);
    if (path.isEmpty())
        path = QStandardPaths::locate(QStandardPaths::ApplicationsLocation, id.toLower());
    return path;
}

QString Shell::iconForDesktopEntry(const QString &entry) const
{
    static QHash<QString, QString> cache;
    if (entry.isEmpty())
        return {};
    auto it = cache.constFind(entry);
    if (it != cache.constEnd())
        return *it;

    QString icon;
    const QString path = findDesktopFile(entry);
    if (!path.isEmpty()) {
        QSettings desktop(path, QSettings::IniFormat);
        desktop.beginGroup(QStringLiteral("Desktop Entry"));
        icon = desktop.value(QStringLiteral("Icon")).toString();
    }
    cache.insert(entry, icon);
    return icon;
}

void Shell::launch(const QString &entry) const
{
    if (entry.isEmpty())
        return;
    QString id = entry;
    if (id.endsWith(QLatin1String(".desktop")))
        id.chop(8);
    QProcess::startDetached(QStringLiteral("gtk-launch"), {id});
}
