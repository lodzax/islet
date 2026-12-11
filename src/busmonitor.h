#pragma once

#include <QThread>
#include <QVariantList>
#include <QVariantMap>
#include <atomic>

// Passive D-Bus monitor (see busmonitor.cpp). Signals are emitted from the
// monitor thread; connect with Qt::QueuedConnection.
class BusMonitorThread : public QThread
{
    Q_OBJECT
public:
    using QThread::QThread;
    void stop() { m_stop = true; }

Q_SIGNALS:
    // Notify() call: appName, replacesId, appIcon, summary, body, actions,
    // desktopEntry, imagePath, urgency, image, transient, timeout
    void notify(const QVariantMap &raw);
    // Any org.kde.JobViewServer*/JobView* method call.
    void jobCall(const QString &sender, const QString &path, const QString &interface, const QString &member,
                 const QVariantList &args);
    void failed(const QString &reason);

protected:
    void run() override;

private:
    std::atomic_bool m_stop{false};
};
