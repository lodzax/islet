#include "transfers.h"

#include "busmonitor.h"
#include "shelf.h" // Desktop helpers

#include <QDBusConnection>
#include <QDBusServiceWatcher>
#include <QDBusVariant>
#include <QDir>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QLoggingCategory>
#include <QRegularExpression>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>
#include <cmath>

Q_LOGGING_CATEGORY(lcTransfers, "islet.transfers", QtWarningMsg)

namespace {

constexpr int kShowAfterMs = 600;          // don't flash for instant copies
constexpr qint64 kStalePartialMs = 120000; // a partial that stopped growing = paused/abandoned
const QStringList kPartialSuffixes = {QStringLiteral(".crdownload"), QStringLiteral(".part"), QStringLiteral(".download"),
                                      QStringLiteral(".opdownload"), QStringLiteral(".partial")};
const QString kPersepolisConn = QStringLiteral("islet-persepolis");

QString partialSuffix(const QString &name)
{
    for (const QString &s : kPartialSuffixes)
        if (name.endsWith(s, Qt::CaseInsensitive) && name.size() > s.size())
            return s;
    return {};
}

QString localPath(const QString &urlOrPath)
{
    if (urlOrPath.startsWith(QLatin1Char('/')))
        return urlOrPath;
    const QUrl u(urlOrPath);
    return u.isLocalFile() ? u.toLocalFile() : QString();
}

QString nameOf(const QString &urlOrPath)
{
    const QString local = localPath(urlOrPath);
    if (!local.isEmpty())
        return QFileInfo(local).fileName();
    const QUrl u(urlOrPath);
    if (u.isValid() && !u.fileName().isEmpty())
        return u.fileName();
    return urlOrPath;
}

QString durationText(qint64 secs)
{
    if (secs < 60)
        return QObject::tr("%1 s left").arg(qMax<qint64>(1, secs));
    if (secs < 3600)
        return QObject::tr("%1 min left").arg((secs + 30) / 60);
    return QObject::tr("%1 h %2 min left").arg(secs / 3600).arg((secs % 3600) / 60);
}

}

Transfers::Transfers(BusMonitorThread *monitor, const QVariantMap &cfg, QObject *parent)
    : QObject(parent)
{
    m_publishTimer = new QTimer(this);
    m_publishTimer->setSingleShot(true);
    m_publishTimer->setInterval(200);
    connect(m_publishTimer, &QTimer::timeout, this, &Transfers::publish);

    if (!cfg.value(QStringLiteral("transfers"), true).toBool())
        return;

    // KDE jobs
    connect(monitor, &BusMonitorThread::jobCall, this, &Transfers::onJobCall, Qt::QueuedConnection);
    m_senderWatcher = new QDBusServiceWatcher(this);
    m_senderWatcher->setConnection(QDBusConnection::sessionBus());
    m_senderWatcher->setWatchMode(QDBusServiceWatcher::WatchForUnregistration);
    connect(m_senderWatcher, &QDBusServiceWatcher::serviceUnregistered, this, [this](const QString &sender) {
        m_senderWatcher->removeWatchedService(sender);
        m_pendingViews.remove(sender);
        const QStringList ids = m_jobs.keys();
        for (const QString &id : ids)
            if (m_jobs.value(id).sender == sender)
                finishJob(id, m_jobs.value(id).percent >= 100);
    });

    // Partial browser downloads
    const QVariantList dirs = cfg.value(QStringLiteral("downloadDirs")).toList();
    for (const QVariant &d : dirs) {
        QString p = d.toString();
        if (p.startsWith(QLatin1String("~/")))
            p = QDir::homePath() + p.mid(1);
        if (QFileInfo(p).isDir())
            m_downloadDirs << p;
    }
    if (m_downloadDirs.isEmpty())
        m_downloadDirs << QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    m_dirWatcher = new QFileSystemWatcher(m_downloadDirs, this);
    connect(m_dirWatcher, &QFileSystemWatcher::directoryChanged, this, [this] { scanDownloads(); });

    m_poll = new QTimer(this);
    m_poll->setInterval(1000);
    connect(m_poll, &QTimer::timeout, this, [this] {
        scanDownloads();
        if (!m_persepolisActive.isEmpty())
            pollPersepolis();
        // forget KDE jobs whose app went quiet for good
        const QDateTime now = QDateTime::currentDateTime();
        const QStringList ids = m_jobs.keys();
        for (const QString &id : ids) {
            const Job &j = m_jobs[id];
            if (j.source == QLatin1String("kde") && j.updated.secsTo(now) > 600)
                finishJob(id, false);
        }
        bool needed = !m_persepolisActive.isEmpty();
        for (const Job &j : std::as_const(m_jobs))
            needed = needed || j.source != QLatin1String("demo");
        if (!needed)
            m_poll->stop();
    });

    // Persepolis
    m_persepolisDb = cfg.value(QStringLiteral("persepolisDb")).toString();
    if (m_persepolisDb.isEmpty())
        m_persepolisDb = QDir::homePath() + QStringLiteral("/.config/persepolis_download_manager/persepolis.db");
    if (QFileInfo::exists(m_persepolisDb)) {
        m_dirWatcher->addPath(m_persepolisDb);
        connect(m_dirWatcher, &QFileSystemWatcher::fileChanged, this, [this](const QString &f) {
            if (f == m_persepolisDb) {
                pollPersepolis();
                if (!m_dirWatcher->files().contains(f) && QFileInfo::exists(f))
                    m_dirWatcher->addPath(f);
            }
        });
        pollPersepolis();
    }

    scanDownloads();
}

// ---------------------------------------------------------------- KDE jobs

void Transfers::onJobCall(const QString &sender, const QString &path, const QString &iface, const QString &member,
                          const QVariantList &args)
{
    if (member == QLatin1String("requestView")) {
        QVariantMap info;
        if (iface == QLatin1String("org.kde.JobViewServer")) {
            info[QStringLiteral("app")] = args.value(0).toString();
            info[QStringLiteral("icon")] = args.value(1).toString();
        } else {
            info[QStringLiteral("desktop")] = args.value(0).toString();
            info[QStringLiteral("hints")] = args.value(2).toMap();
        }
        qCDebug(lcTransfers) << "requestView from" << sender << info;
        m_pendingViews[sender] << info;
        m_senderWatcher->addWatchedService(sender);
        return;
    }

    qCDebug(lcTransfers) << "job call" << sender << path << member;
    const QString id = sender + path;
    auto it = m_jobs.find(id);
    if (it == m_jobs.end()) {
        if (member == QLatin1String("terminate"))
            return;
        Job j;
        j.id = id;
        j.source = QStringLiteral("kde");
        j.sender = sender;
        j.started = QDateTime::currentDateTime();
        QList<QVariantMap> &pending = m_pendingViews[sender];
        if (!pending.isEmpty()) {
            const QVariantMap info = pending.takeFirst();
            j.app = info.value(QStringLiteral("desktop"), info.value(QStringLiteral("app"))).toString();
            j.icon = info.value(QStringLiteral("icon")).toString();
            applyKdeProps(j, info.value(QStringLiteral("hints")).toMap());
        }
        m_senderWatcher->addWatchedService(sender);
        it = m_jobs.insert(id, j);
    }
    Job &j = it.value();
    j.updated = QDateTime::currentDateTime();

    if (member == QLatin1String("update")) {
        applyKdeProps(j, args.value(0).toMap());
    } else if (member == QLatin1String("terminate")) {
        const bool v3 = iface.endsWith(QLatin1String("V3"));
        const bool ok = v3 ? args.value(0).toUInt() == 0 : args.value(0).toString().isEmpty();
        finishJob(id, ok);
        return;
    } else if (member == QLatin1String("setPercent")) {
        j.percent = int(args.value(0).toUInt());
    } else if (member == QLatin1String("setInfoMessage")) {
        j.info = args.value(0).toString();
    } else if (member == QLatin1String("setDescriptionField")) {
        const uint n = args.value(0).toUInt();
        (n == 0 ? j.label1 : j.label2) = args.value(1).toString();
        (n == 0 ? j.value1 : j.value2) = args.value(2).toString();
    } else if (member == QLatin1String("clearDescriptionField")) {
        if (args.value(0).toUInt() == 0)
            j.label1.clear(), j.value1.clear();
        else
            j.label2.clear(), j.value2.clear();
    } else if (member == QLatin1String("setTotalAmount") || member == QLatin1String("setProcessedAmount")) {
        const bool total = member == QLatin1String("setTotalAmount");
        const qint64 amount = args.value(0).toLongLong();
        const QString unit = args.value(1).toString();
        if (unit == QLatin1String("bytes"))
            (total ? j.total : j.processed) = amount;
        else if (unit == QLatin1String("files"))
            (total ? j.totalFiles : j.files) = amount;
    } else if (member == QLatin1String("setSpeed")) {
        j.speed = double(args.value(0).toULongLong());
    } else if (member == QLatin1String("setDestUrl")) {
        j.destUrl = args.value(0).toString();
    } else if (member == QLatin1String("setSuspended") || member == QLatin1String("suspended")) {
        j.suspended = true;
    } else if (member == QLatin1String("resumed")) {
        j.suspended = false;
    }
    deriveKde(j);
    if (!m_poll->isActive())
        m_poll->start();
    schedulePublish();
}

void Transfers::applyKdeProps(Job &j, const QVariantMap &p)
{
    auto str = [&](const char *k, QString &out) {
        if (p.contains(QLatin1String(k)))
            out = p.value(QLatin1String(k)).toString();
    };
    auto num = [&](const char *k, qint64 &out) {
        if (p.contains(QLatin1String(k)))
            out = p.value(QLatin1String(k)).toLongLong();
    };
    str("title", j.title);
    str("infoMessage", j.info);
    str("descriptionLabel1", j.label1);
    str("descriptionValue1", j.value1);
    str("descriptionLabel2", j.label2);
    str("descriptionValue2", j.value2);
    str("destUrl", j.destUrl);
    num("processedBytes", j.processed);
    num("totalBytes", j.total);
    num("processedFiles", j.files);
    num("totalFiles", j.totalFiles);
    if (p.contains(QStringLiteral("percent")))
        j.percent = p.value(QStringLiteral("percent")).toInt();
    if (p.contains(QStringLiteral("speed")))
        j.speed = p.value(QStringLiteral("speed")).toDouble();
    if (p.contains(QStringLiteral("suspended")))
        j.suspended = p.value(QStringLiteral("suspended")).toBool();
}

void Transfers::deriveKde(Job &j) const
{
    const QString t = (j.title + QLatin1Char(' ') + j.info).toLower();
    const QString app = j.app.toLower();
    if (app.contains(QLatin1String("kdeconnect")) || t.contains(QLatin1String("sending")) || t.contains(QLatin1String("receiving")))
        j.kind = QStringLiteral("transfer");
    else if (t.contains(QLatin1String("download")) || app.contains(QLatin1String("browser")) || app.contains(QLatin1String("firefox"))
             || app.contains(QLatin1String("chrom")) || app.contains(QLatin1String("brave")))
        j.kind = QStringLiteral("download");
    else if (t.contains(QLatin1String("moving")))
        j.kind = QStringLiteral("move");
    else if (t.contains(QLatin1String("delet")) || t.contains(QLatin1String("trash")))
        j.kind = QStringLiteral("delete");
    else
        j.kind = QStringLiteral("copy");

    // The first description field is the source (file being worked on),
    // the second the destination.
    QString current = j.value1;
    if (current.isEmpty())
        current = j.value2;
    j.name = current.isEmpty() ? (j.title.isEmpty() ? j.info : j.title) : nameOf(current);
    if (!current.isEmpty())
        j.icon = Desktop::iconForFile(localPath(current).isEmpty() ? j.name : localPath(current));
    else if (j.icon.isEmpty())
        j.icon = QStringLiteral("document-save");
    QString dest = j.destUrl.isEmpty() ? j.value2 : j.destUrl;
    j.path = localPath(dest);
    if (j.kind == QLatin1String("download") && j.path.isEmpty())
        j.path = localPath(j.value1);
}

void Transfers::finishJob(const QString &id, bool ok)
{
    auto it = m_jobs.find(id);
    if (it == m_jobs.end())
        return;
    const Job j = it.value();
    m_jobs.erase(it);
    qCDebug(lcTransfers) << "finished" << id << j.name << "ok" << ok;
    const qint64 age = j.started.msecsTo(QDateTime::currentDateTime());
    if (ok && age >= kShowAfterMs && j.kind != QLatin1String("delete")) {
        QVariantMap m;
        m[QStringLiteral("kind")] = j.kind;
        static const QHash<QString, QString> done = {
            {QStringLiteral("download"), tr("Downloaded")},
            {QStringLiteral("copy"), tr("Copied")},
            {QStringLiteral("move"), tr("Moved")},
            {QStringLiteral("transfer"), tr("Transferred")},
        };
        m[QStringLiteral("title")] = done.value(j.kind, tr("Done"));
        m[QStringLiteral("name")] = j.name;
        m[QStringLiteral("path")] = j.path;
        Q_EMIT finished(m);
    }
    schedulePublish();
}

// ---------------------------------------------------------------- partial downloads

void Transfers::scanDownloads()
{
    if (m_downloadDirs.isEmpty())
        return;
    const QDateTime now = QDateTime::currentDateTime();
    const qint64 nowMs = now.toMSecsSinceEpoch();
    QSet<QString> present;
    QStringList fresh;
    for (const QString &dir : std::as_const(m_downloadDirs)) {
        const QFileInfoList entries = QDir(dir).entryInfoList(QDir::Files | QDir::Hidden);
        for (const QFileInfo &fi : entries) {
            const QString suffix = partialSuffix(fi.fileName());
            if (suffix.isEmpty())
                continue;
            if (fi.lastModified().msecsTo(now) > kStalePartialMs)
                continue; // paused or left over from a crash
            const QString id = QStringLiteral("dl:") + fi.absoluteFilePath();
            present << id;
            auto it = m_jobs.find(id);
            if (it == m_jobs.end()) {
                Job j;
                j.id = id;
                j.source = QStringLiteral("download");
                j.kind = QStringLiteral("download");
                j.partial = fi.absoluteFilePath();
                j.path = fi.absoluteFilePath().chopped(suffix.size());
                j.started = now;
                it = m_jobs.insert(id, j);
                fresh << id;
            }
            Job &j = it.value();
            QString name = QFileInfo(j.path).fileName();
            if (name.startsWith(QLatin1String("Unconfirmed ")))
                name = tr("New download");
            j.name = name;
            j.icon = Desktop::iconForFile(j.path);
            j.updated = now;
            const qint64 size = fi.size();
            if (j.lastBytes >= 0 && nowMs > j.lastStamp) {
                const double inst = double(size - j.lastBytes) * 1000.0 / double(nowMs - j.lastStamp);
                j.speed = j.speed < 0 ? inst : j.speed * 0.6 + inst * 0.4;
            }
            j.lastBytes = size;
            j.lastStamp = nowMs;
            j.processed = size;
        }
    }

    // Partials that went away: finished (final file exists), renamed by the
    // browser (Chromium's "Unconfirmed 1234.crdownload"), or cancelled.
    const QStringList ids = m_jobs.keys();
    for (const QString &id : ids) {
        const Job j = m_jobs.value(id);
        if (j.source != QLatin1String("download") || present.contains(id))
            continue;
        if (QFileInfo::exists(j.partial)) { // still there but stale: hide quietly
            m_jobs.remove(id);
            continue;
        }
        if (QFileInfo(j.path).isFile() && QFileInfo(j.path).size() > 0) {
            finishJob(id, true);
        } else if (QFileInfo(j.path).fileName().startsWith(QLatin1String("Unconfirmed ")) && !fresh.isEmpty()) {
            Job &renamed = m_jobs[fresh.takeFirst()];
            renamed.started = j.started;
            m_jobs.remove(id);
        } else {
            m_jobs.remove(id);
        }
    }
    if (!present.isEmpty() && m_poll && !m_poll->isActive())
        m_poll->start();
    schedulePublish();
}

// ---------------------------------------------------------------- Persepolis

void Transfers::pollPersepolis()
{
    if (!m_persepolisReady) {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), kPersepolisConn);
        db.setDatabaseName(m_persepolisDb);
        db.setConnectOptions(QStringLiteral("QSQLITE_OPEN_READONLY;QSQLITE_BUSY_TIMEOUT=150"));
        m_persepolisReady = true;
    }
    QSqlDatabase db = QSqlDatabase::database(kPersepolisConn, false);
    if (!db.isOpen() && !db.open())
        return;
    QSqlQuery q(db);
    if (!q.exec(QStringLiteral("SELECT d.gid, d.file_name, d.status, d.size, d.downloaded_size, d.percent, d.rate, "
                               "d.estimate_time_left, a.download_path FROM download_db_table d "
                               "LEFT JOIN addlink_db_table a ON a.gid = d.gid "
                               "WHERE d.status = 'downloading' OR d.gid IN (")
                + (m_persepolisActive.isEmpty() ? QStringLiteral("''")
                                                : QStringLiteral("'") + QStringList(m_persepolisActive.values()).join(QStringLiteral("','")) + QStringLiteral("'"))
                + QStringLiteral(")"))) {
        db.close(); // locked or schema changed: try again later
        return;
    }
    const QDateTime now = QDateTime::currentDateTime();
    QSet<QString> still;
    while (q.next()) {
        const QString gid = q.value(0).toString();
        const QString status = q.value(2).toString();
        const QString id = QStringLiteral("pdm:") + gid;
        const QString name = q.value(1).toString();
        const QString folder = q.value(8).toString();
        if (status == QLatin1String("downloading")) {
            static const QRegularExpression safe(QStringLiteral("^[A-Za-z0-9_-]+$"));
            if (safe.match(gid).hasMatch())
                still << gid;
            Job &j = m_jobs[id];
            if (j.id.isEmpty()) {
                j.id = id;
                j.source = QStringLiteral("persepolis");
                j.kind = QStringLiteral("download");
                j.started = now;
                j.app = QStringLiteral("persepolis");
            }
            j.updated = now;
            j.name = name.isEmpty() || name == QLatin1String("***") ? tr("Download") : name;
            j.icon = Desktop::iconForFile(j.name);
            j.path = folder.isEmpty() ? QString() : folder + QLatin1Char('/') + name;
            const QString pct = q.value(5).toString().remove(QLatin1Char('%')).trimmed();
            bool ok = false;
            const int p = pct.toInt(&ok);
            j.percent = ok ? p : -1;
            QStringList parts;
            const QString got = q.value(4).toString(), size = q.value(3).toString();
            if (!got.isEmpty() && got != QLatin1String("***"))
                parts << (size.isEmpty() || size == QLatin1String("***") ? got : tr("%1 of %2").arg(got, size));
            const QString rate = q.value(6).toString(), eta = q.value(7).toString();
            if (!rate.isEmpty() && rate != QLatin1String("***"))
                parts << rate;
            if (!eta.isEmpty() && eta != QLatin1String("***"))
                parts << eta;
            j.detail = parts.join(QStringLiteral(" · "));
        } else if (m_persepolisActive.contains(gid)) {
            finishJob(id, status == QLatin1String("complete"));
        }
    }
    // rows that vanished (deleted from the list)
    for (const QString &gid : std::as_const(m_persepolisActive))
        if (!still.contains(gid) && m_jobs.contains(QStringLiteral("pdm:") + gid))
            m_jobs.remove(QStringLiteral("pdm:") + gid);
    m_persepolisActive = still;
    if (!still.isEmpty() && !m_poll->isActive())
        m_poll->start();
    schedulePublish();
}

// ---------------------------------------------------------------- output

QVariantMap Transfers::toMap(const Job &j) const
{
    QVariantMap m;
    m[QStringLiteral("id")] = j.id;
    m[QStringLiteral("kind")] = j.kind;
    m[QStringLiteral("name")] = j.name;
    m[QStringLiteral("path")] = j.path;
    m[QStringLiteral("suspended")] = j.suspended;
    m[QStringLiteral("icon")] = j.icon.isEmpty() ? QString() : Desktop::iconUrl(j.icon);
    int percent = j.percent;
    if (percent < 0 && j.total > 0 && j.processed >= 0)
        percent = int(std::lround(100.0 * double(j.processed) / double(j.total)));
    m[QStringLiteral("percent")] = percent;

    QString detail = j.detail;
    if (detail.isEmpty()) {
        QStringList parts;
        if (j.totalFiles > 1)
            parts << tr("%1 of %2 files").arg(qMin(j.files + 1, j.totalFiles)).arg(j.totalFiles);
        if (j.total > 0 && j.processed >= 0)
            parts << tr("%1 of %2").arg(Desktop::sizeText(j.processed), Desktop::sizeText(j.total));
        else if (j.processed > 0)
            parts << Desktop::sizeText(j.processed);
        if (j.suspended)
            parts << tr("Paused");
        else if (j.speed > 0) {
            parts << Desktop::sizeText(qint64(j.speed)) + tr("/s");
            if (j.total > 0 && j.processed >= 0 && j.total > j.processed)
                parts << durationText(qint64(double(j.total - j.processed) / j.speed));
        }
        detail = parts.join(QStringLiteral(" · "));
    }
    m[QStringLiteral("detail")] = detail;
    static const QHash<QString, QString> verbs = {
        {QStringLiteral("download"), tr("Downloading")}, {QStringLiteral("copy"), tr("Copying")},
        {QStringLiteral("move"), tr("Moving")},          {QStringLiteral("delete"), tr("Deleting")},
        {QStringLiteral("transfer"), tr("Transferring")},
    };
    m[QStringLiteral("title")] = j.title.isEmpty() ? verbs.value(j.kind, tr("Working")) : j.title;
    return m;
}

void Transfers::schedulePublish()
{
    if (!m_publishTimer->isActive())
        m_publishTimer->start();
}

void Transfers::publish()
{
    const QDateTime now = QDateTime::currentDateTime();
    QList<const Job *> shown;
    bool hiddenYoung = false;
    QSet<QString> kdeNames;
    for (const Job &j : std::as_const(m_jobs))
        if (j.source == QLatin1String("kde"))
            kdeNames << j.name;
    for (const Job &j : std::as_const(m_jobs)) {
        if (j.started.msecsTo(now) < kShowAfterMs) {
            hiddenYoung = true;
            continue;
        }
        // The same browser download reported via Plasma Browser Integration.
        if (j.source == QLatin1String("download") && kdeNames.contains(j.name))
            continue;
        shown << &j;
    }
    std::sort(shown.begin(), shown.end(), [](const Job *a, const Job *b) { return a->started > b->started; });

    QVariantList list;
    int known = 0;
    double sum = 0;
    bool unknown = false;
    for (const Job *j : std::as_const(shown)) {
        const QVariantMap m = toMap(*j);
        list << m;
        const int p = m.value(QStringLiteral("percent")).toInt();
        if (p < 0)
            unknown = true;
        else {
            sum += p;
            ++known;
        }
    }
    const qreal progress = list.isEmpty() || unknown || known == 0 ? -1 : sum / known / 100.0;
    const QString kind = shown.isEmpty() ? QString() : shown.first()->kind;
    qCDebug(lcTransfers) << "publish" << m_jobs.size() << "jobs," << list.size() << "shown";
    if (list != m_list || progress != m_progress || kind != m_kind) {
        m_list = list;
        m_progress = progress;
        m_kind = kind;
        Q_EMIT jobsChanged();
    }
    if (hiddenYoung)
        QTimer::singleShot(kShowAfterMs, this, &Transfers::schedulePublish);
}

void Transfers::reveal(const QString &path) const
{
    if (path.isEmpty())
        return;
    if (QFileInfo::exists(path))
        Desktop::reveal(path);
    else if (QFileInfo(path).absoluteDir().exists())
        Desktop::open(QFileInfo(path).absolutePath());
}

void Transfers::open(const QString &path) const
{
    if (!path.isEmpty() && QFileInfo::exists(path))
        Desktop::open(path);
}

void Transfers::demo()
{
    // A pretend 2.4 GB download that takes ~12 seconds.
    const QString id = QStringLiteral("demo:") + QString::number(QDateTime::currentMSecsSinceEpoch());
    Job j;
    j.id = id;
    j.source = QStringLiteral("demo");
    j.kind = QStringLiteral("download");
    j.name = QStringLiteral("ubuntu-24.04-desktop-amd64.iso");
    j.icon = Desktop::iconForFile(j.name);
    j.path = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation) + QLatin1Char('/') + j.name;
    j.total = 2400LL * 1000 * 1000;
    j.processed = 0;
    j.speed = 200.0 * 1000 * 1000;
    j.started = QDateTime::currentDateTime().addMSecs(-kShowAfterMs);
    m_jobs.insert(id, j);
    auto *t = new QTimer(this);
    t->setInterval(250);
    connect(t, &QTimer::timeout, this, [this, t, id] {
        auto it = m_jobs.find(id);
        if (it == m_jobs.end()) {
            t->deleteLater();
            return;
        }
        it->processed = qMin(it->total, it->processed + qint64(it->speed / 4) + qint64(std::sin(it->processed * 1e-8) * 9e6));
        if (it->processed >= it->total) {
            t->deleteLater();
            finishJob(id, true);
            return;
        }
        schedulePublish();
    });
    t->start();
    schedulePublish();
}
