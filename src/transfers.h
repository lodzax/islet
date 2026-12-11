#pragma once

#include <QDateTime>
#include <QHash>
#include <QObject>
#include <QSet>
#include <QVariantList>

class BusMonitorThread;
class QDBusServiceWatcher;
class QFileSystemWatcher;
class QTimer;

// Live progress of file transfers, gathered from three places:
//  * KDE's job tracker (Dolphin copies/moves, KDE Connect transfers, KIO
//    downloads, browser downloads with Plasma Browser Integration) — observed
//    passively on the bus, Plasma keeps showing its own job pop-ups;
//  * partial browser downloads (.crdownload / .part) in the Downloads folder;
//  * Persepolis Download Manager's download table.
class Transfers : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList jobs READ jobs NOTIFY jobsChanged)
    Q_PROPERTY(int count READ count NOTIFY jobsChanged)
    Q_PROPERTY(qreal progress READ progress NOTIFY jobsChanged) // 0..1, or -1 when unknown
    Q_PROPERTY(QString kind READ kind NOTIFY jobsChanged)       // kind of the most recent job

public:
    Transfers(BusMonitorThread *monitor, const QVariantMap &cfg, QObject *parent = nullptr);

    QVariantList jobs() const { return m_list; }
    int count() const { return int(m_list.size()); }
    qreal progress() const { return m_progress; }
    QString kind() const { return m_kind; }

    Q_INVOKABLE void reveal(const QString &path) const;
    Q_INVOKABLE void open(const QString &path) const;
    Q_INVOKABLE void demo();

Q_SIGNALS:
    void jobsChanged();
    // kind, title ("Downloaded"...), name, path
    void finished(const QVariantMap &job);

private:
    struct Job {
        QString id;
        QString source; // kde | download | persepolis | demo
        QString kind;   // download | copy | move | delete | transfer
        QString title;
        QString name;
        QString icon;
        QString path;
        QString app;
        qint64 processed = -1;
        qint64 total = -1;
        qint64 files = 0;
        qint64 totalFiles = 0;
        int percent = -1;
        double speed = -1;
        QString detail; // preformatted (Persepolis)
        bool suspended = false;
        QDateTime started;
        QDateTime updated;
        // KDE job bits
        QString sender;
        QString info;
        QString label1, value1, label2, value2;
        QString destUrl;
        // partial download bits
        QString partial;
        qint64 lastBytes = -1;
        qint64 lastStamp = 0;
    };

    void onJobCall(const QString &sender, const QString &path, const QString &iface, const QString &member,
                   const QVariantList &args);
    void applyKdeProps(Job &j, const QVariantMap &p);
    void deriveKde(Job &j) const;
    void finishJob(const QString &id, bool ok);
    void scanDownloads();
    void pollPersepolis();
    void schedulePublish();
    void publish();
    QVariantMap toMap(const Job &j) const;

    QHash<QString, Job> m_jobs;
    QHash<QString, QList<QVariantMap>> m_pendingViews; // sender -> requestView infos
    QDBusServiceWatcher *m_senderWatcher = nullptr;

    QStringList m_downloadDirs;
    QFileSystemWatcher *m_dirWatcher = nullptr;
    QTimer *m_poll = nullptr;

    QString m_persepolisDb;
    QSet<QString> m_persepolisActive;
    bool m_persepolisReady = false;

    QTimer *m_publishTimer = nullptr;
    QVariantList m_list;
    qreal m_progress = -1;
    QString m_kind;
};
