#pragma once

#include <QColor>
#include <QDateTime>
#include <QObject>
#include <QVariantList>
#include <QVector>

class QFileSystemWatcher;
class QNetworkAccessManager;
class QTimer;

// Read-only agenda built from iCalendar (.ics) sources: local files, every
// .ics in ~/.local/share/islet/calendars/, and http(s)/webcal links such as
// Google Calendar's "secret address in iCal format". Recurring events
// (RRULE/EXDATE/RECURRENCE-ID) are expanded for a few months around today.
class Calendar : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int revision READ revision NOTIFY changed)
    Q_PROPERTY(int sourceCount READ sourceCount NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(QString folder READ folder CONSTANT)

public:
    explicit Calendar(const QVariantList &sources, QObject *parent = nullptr);

    int revision() const { return m_revision; }
    int sourceCount() const { return int(m_sources.size()); }
    QString error() const { return m_error; }
    QString folder() const;

    // [{title, location, allDay, start, end, timeText, color, calendar}]
    Q_INVOKABLE QVariantList eventsOn(const QVariant &day) const;
    Q_INVOKABLE int countOn(const QVariant &day) const;
    Q_INVOKABLE void reload();
    Q_INVOKABLE void openFolder() const;

Q_SIGNALS:
    void changed();

private:
    struct Source {
        QString location; // path or URL
        bool remote = false;
        QColor color;
        bool userColor = false;
        QByteArray data;
        QString name;
    };
    struct Instance {
        QDateTime start;
        QDateTime end;
        bool allDay = false;
        QString title;
        QString location;
        QColor color;
        QString calendar;
    };

    void setupSources(const QVariantList &configured);
    void rescanFolder();
    void fetch(int index);
    void rebuild();
    void parse(const Source &src, QDate from, QDate to, QVector<Instance> &out) const;
    QString cachePath(const QString &url) const;

    QVariantList m_configured;
    QVector<Source> m_sources;
    QVector<Instance> m_instances;
    QFileSystemWatcher *m_watcher = nullptr;
    QNetworkAccessManager *m_net = nullptr;
    QTimer *m_refresh = nullptr;
    QTimer *m_rebuildTimer = nullptr;
    QDate m_builtFor;
    QString m_error;
    int m_revision = 0;
};
