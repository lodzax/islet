#include "calendar.h"

#include "shelf.h" // Desktop helpers

#include <QCryptographicHash>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QHash>
#include <QLocale>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>
#include <QTimeZone>
#include <QTimer>
#include <algorithm>

namespace {

const QList<QColor> kPalette = {QColor("#0a84ff"), QColor("#ff9f0a"), QColor("#30d158"), QColor("#bf5af2"),
                                QColor("#ff375f"), QColor("#64d2ff"), QColor("#ffd60a")};

constexpr int kDaysBack = 35;
constexpr int kDaysAhead = 150;

struct Prop {
    QString name;
    QHash<QString, QString> params;
    QString value;
};

QVector<Prop> parseLines(const QByteArray &data)
{
    // Unfold (RFC 5545 §3.1): CRLF followed by a space/tab continues a line.
    QString text = QString::fromUtf8(data);
    text.replace(QLatin1String("\r\n"), QLatin1String("\n"));
    text.replace(QLatin1Char('\r'), QLatin1Char('\n'));
    QStringList lines;
    for (const QString &raw : text.split(QLatin1Char('\n'))) {
        if ((raw.startsWith(QLatin1Char(' ')) || raw.startsWith(QLatin1Char('\t'))) && !lines.isEmpty())
            lines.last() += raw.mid(1);
        else if (!raw.isEmpty())
            lines << raw;
    }
    QVector<Prop> props;
    props.reserve(lines.size());
    for (const QString &line : lines) {
        // name *(";" param) ":" value — the colon may sit inside a quoted param.
        int colon = -1;
        bool quoted = false;
        for (int i = 0; i < line.size(); ++i) {
            const QChar c = line.at(i);
            if (c == QLatin1Char('"'))
                quoted = !quoted;
            else if (c == QLatin1Char(':') && !quoted) {
                colon = i;
                break;
            }
        }
        if (colon < 0)
            continue;
        Prop p;
        const QStringList head = line.left(colon).split(QLatin1Char(';'));
        p.name = head.value(0).toUpper();
        for (int i = 1; i < head.size(); ++i) {
            const int eq = head.at(i).indexOf(QLatin1Char('='));
            if (eq > 0) {
                QString v = head.at(i).mid(eq + 1);
                if (v.startsWith(QLatin1Char('"')) && v.endsWith(QLatin1Char('"')) && v.size() >= 2)
                    v = v.mid(1, v.size() - 2);
                p.params.insert(head.at(i).left(eq).toUpper(), v);
            }
        }
        p.value = line.mid(colon + 1);
        props << p;
    }
    return props;
}

QString unescape(QString s)
{
    s.replace(QLatin1String("\\n"), QLatin1String("\n"));
    s.replace(QLatin1String("\\N"), QLatin1String("\n"));
    s.replace(QLatin1String("\\,"), QLatin1String(","));
    s.replace(QLatin1String("\;"), QLatin1String(";"));
    s.replace(QLatin1String("\\\\"), QLatin1String("\\"));
    return s;
}

QTimeZone zoneFor(QString tzid)
{
    if (tzid.isEmpty())
        return {};
    // Some producers prefix the IANA name ("/mozilla.org/20070129_1/Europe/Berlin").
    while (!tzid.isEmpty()) {
        QTimeZone tz(tzid.toUtf8());
        if (tz.isValid())
            return tz;
        const QByteArray iana = QTimeZone::windowsIdToDefaultIanaId(tzid.toUtf8());
        if (!iana.isEmpty() && QTimeZone(iana).isValid())
            return QTimeZone(iana);
        const int slash = tzid.indexOf(QLatin1Char('/'), 1);
        if (slash < 0)
            break;
        tzid = tzid.mid(slash + 1);
    }
    return {};
}

// Parses DATE / DATE-TIME values. The result keeps its original zone so
// recurrences stay at the same wall-clock time across DST changes.
QDateTime parseDateTime(const QString &value, const QHash<QString, QString> &params, bool *allDay = nullptr)
{
    const QString v = value.trimmed();
    if (params.value(QStringLiteral("VALUE")).compare(QLatin1String("DATE"), Qt::CaseInsensitive) == 0 || v.size() == 8) {
        if (allDay)
            *allDay = true;
        return QDateTime(QDate::fromString(v.left(8), QStringLiteral("yyyyMMdd")), QTime(0, 0));
    }
    if (allDay)
        *allDay = false;
    const bool utc = v.endsWith(QLatin1Char('Z'), Qt::CaseInsensitive);
    const QString core = utc ? v.chopped(1) : v;
    const QDate d = QDate::fromString(core.left(8), QStringLiteral("yyyyMMdd"));
    const QTime t = QTime::fromString(core.mid(9, 6), QStringLiteral("HHmmss"));
    if (!d.isValid())
        return {};
    if (utc)
        return QDateTime(d, t.isValid() ? t : QTime(0, 0), QTimeZone::UTC);
    const QTimeZone tz = zoneFor(params.value(QStringLiteral("TZID")));
    if (tz.isValid())
        return QDateTime(d, t.isValid() ? t : QTime(0, 0), tz);
    return QDateTime(d, t.isValid() ? t : QTime(0, 0)); // floating = local
}

qint64 parseDuration(const QString &s)
{
    static const QRegularExpression re(QStringLiteral("^([+-])?P(?:(\\d+)W)?(?:(\\d+)D)?(?:T(?:(\\d+)H)?(?:(\\d+)M)?(?:(\\d+)S)?)?$"));
    const auto m = re.match(s.trimmed());
    if (!m.hasMatch())
        return -1;
    qint64 secs = m.captured(2).toLongLong() * 7 * 86400 + m.captured(3).toLongLong() * 86400
                  + m.captured(4).toLongLong() * 3600 + m.captured(5).toLongLong() * 60 + m.captured(6).toLongLong();
    return m.captured(1) == QLatin1String("-") ? -secs : secs;
}

int weekdayOf(const QString &code)
{
    static const QStringList days = {QStringLiteral("MO"), QStringLiteral("TU"), QStringLiteral("WE"), QStringLiteral("TH"),
                                     QStringLiteral("FR"), QStringLiteral("SA"), QStringLiteral("SU")};
    return int(days.indexOf(code.right(2).toUpper())) + 1; // 1..7, 0 if unknown
}

struct ByDay {
    int ordinal = 0; // 0 = every such weekday
    int weekday = 0; // 1..7
};

// Dates of `rule`'s weekdays within a month (BYDAY with optional ordinals).
QList<QDate> byDayInMonth(int year, int month, const QList<ByDay> &rules)
{
    QList<QDate> out;
    const QDate first(year, month, 1);
    const int days = first.daysInMonth();
    for (const ByDay &b : rules) {
        if (b.weekday == 0)
            continue;
        QList<QDate> all;
        for (int d = 1; d <= days; ++d) {
            const QDate day(year, month, d);
            if (day.dayOfWeek() == b.weekday)
                all << day;
        }
        if (b.ordinal == 0)
            out << all;
        else if (b.ordinal > 0 && b.ordinal <= all.size())
            out << all.at(b.ordinal - 1);
        else if (b.ordinal < 0 && -b.ordinal <= all.size())
            out << all.at(all.size() + b.ordinal);
    }
    return out;
}

QList<QDate> byMonthDayInMonth(int year, int month, const QList<int> &days)
{
    QList<QDate> out;
    const int n = QDate(year, month, 1).daysInMonth();
    for (int d : days) {
        const int day = d > 0 ? d : n + d + 1;
        if (day >= 1 && day <= n)
            out << QDate(year, month, day);
    }
    return out;
}

// QML hands over JS Dates (as QDateTime), QDates or "yyyy-MM-dd" strings.
QDate toDate(const QVariant &v)
{
    if (v.typeId() == QMetaType::QString)
        return QDate::fromString(v.toString().left(10), Qt::ISODate);
    if (v.typeId() == QMetaType::QDate)
        return v.toDate();
    return v.toDateTime().toLocalTime().date();
}

struct Event {
    QString uid;
    QString summary;
    QString location;
    QDateTime start;
    QDateTime end;
    qint64 duration = -1;
    bool allDay = false;
    QString rrule;
    QList<QDateTime> exdates;
    QDateTime recurrenceId;
    bool cancelled = false;
};

// Calls `onOccurrence` with every occurrence start of `e` up to `to`.
template<typename F>
void expand(const Event &e, const QDate &from, const QDate &to, F onOccurrence)
{
    if (!e.start.isValid())
        return;
    if (e.rrule.isEmpty()) {
        onOccurrence(e.start);
        return;
    }
    QHash<QString, QString> rule;
    for (const QString &part : e.rrule.split(QLatin1Char(';'), Qt::SkipEmptyParts)) {
        const int eq = part.indexOf(QLatin1Char('='));
        if (eq > 0)
            rule.insert(part.left(eq).toUpper(), part.mid(eq + 1));
    }
    const QString freq = rule.value(QStringLiteral("FREQ")).toUpper();
    const int interval = qMax(1, rule.value(QStringLiteral("INTERVAL"), QStringLiteral("1")).toInt());
    const int count = rule.contains(QStringLiteral("COUNT")) ? rule.value(QStringLiteral("COUNT")).toInt() : -1;
    QDateTime until;
    if (rule.contains(QStringLiteral("UNTIL")))
        until = parseDateTime(rule.value(QStringLiteral("UNTIL")), {});
    QList<ByDay> byDay;
    for (const QString &d : rule.value(QStringLiteral("BYDAY")).split(QLatin1Char(','), Qt::SkipEmptyParts)) {
        ByDay b;
        b.weekday = weekdayOf(d);
        b.ordinal = d.chopped(2).toInt();
        byDay << b;
    }
    QList<int> byMonthDay, byMonth;
    for (const QString &d : rule.value(QStringLiteral("BYMONTHDAY")).split(QLatin1Char(','), Qt::SkipEmptyParts))
        byMonthDay << d.toInt();
    for (const QString &d : rule.value(QStringLiteral("BYMONTH")).split(QLatin1Char(','), Qt::SkipEmptyParts))
        byMonth << d.toInt();

    const QDate startDate = e.start.date();
    const QTime startTime = e.start.time();
    const QTimeZone zone = e.start.timeZone();
    int emitted = 0;
    bool done = false;

    auto consider = [&](const QDate &d) {
        if (done || !d.isValid() || d < startDate)
            return;
        if (!byMonth.isEmpty() && freq != QLatin1String("YEARLY") && !byMonth.contains(d.month()))
            return;
        const QDateTime occ(d, startTime, zone);
        if (until.isValid() && occ > until) {
            done = true;
            return;
        }
        if (d > to) {
            done = true;
            return;
        }
        ++emitted;
        onOccurrence(occ);
        if (count > 0 && emitted >= count)
            done = true;
    };

    int guard = 0;
    if (freq == QLatin1String("DAILY")) {
        QDate d = startDate;
        if (count < 0 && startDate < from.addDays(-2)) // fast-forward: nothing is counted
            d = startDate.addDays((startDate.daysTo(from) - 2) / interval * interval);
        for (; !done && guard++ < 20000; d = d.addDays(interval)) {
            if (!byDay.isEmpty()) {
                bool ok = false;
                for (const ByDay &b : byDay)
                    ok = ok || b.weekday == d.dayOfWeek();
                if (!ok) {
                    if (d > to)
                        break;
                    continue;
                }
            }
            consider(d);
        }
    } else if (freq == QLatin1String("WEEKLY")) {
        QList<int> days;
        for (const ByDay &b : byDay)
            if (b.weekday)
                days << b.weekday;
        if (days.isEmpty())
            days << startDate.dayOfWeek();
        std::sort(days.begin(), days.end());
        QDate week = startDate.addDays(1 - startDate.dayOfWeek());
        if (count < 0 && week < from.addDays(-14))
            week = week.addDays((week.daysTo(from) - 14) / (7 * interval) * (7 * interval));
        for (; !done && guard++ < 20000; week = week.addDays(7 * interval)) {
            for (int wd : days)
                consider(week.addDays(wd - 1));
            if (week > to)
                break;
        }
    } else if (freq == QLatin1String("MONTHLY")) {
        QDate month(startDate.year(), startDate.month(), 1);
        for (; !done && guard++ < 5000; month = month.addMonths(interval)) {
            QList<QDate> c;
            if (!byDay.isEmpty())
                c = byDayInMonth(month.year(), month.month(), byDay);
            if (!byMonthDay.isEmpty()) {
                const QList<QDate> md = byMonthDayInMonth(month.year(), month.month(), byMonthDay);
                if (byDay.isEmpty())
                    c = md;
                else { // both given: intersection
                    QList<QDate> both;
                    for (const QDate &d : c)
                        if (md.contains(d))
                            both << d;
                    c = both;
                }
            }
            if (byDay.isEmpty() && byMonthDay.isEmpty())
                c = byMonthDayInMonth(month.year(), month.month(), {startDate.day()});
            std::sort(c.begin(), c.end());
            for (const QDate &d : c)
                consider(d);
            if (month > to)
                break;
        }
    } else if (freq == QLatin1String("YEARLY")) {
        for (int year = startDate.year(); !done && guard++ < 500; year += interval) {
            const QList<int> months = byMonth.isEmpty() ? QList<int>{startDate.month()} : byMonth;
            QList<QDate> c;
            for (int m : months) {
                if (!byDay.isEmpty())
                    c << byDayInMonth(year, m, byDay);
                else if (!byMonthDay.isEmpty())
                    c << byMonthDayInMonth(year, m, byMonthDay);
                else
                    c << byMonthDayInMonth(year, m, {startDate.day()});
            }
            std::sort(c.begin(), c.end());
            for (const QDate &d : c)
                consider(d);
            if (year > to.year())
                break;
        }
    } else {
        onOccurrence(e.start); // unsupported frequency: at least show the first one
    }
}

}

// ---------------------------------------------------------------- Calendar

Calendar::Calendar(const QVariantList &sources, QObject *parent)
    : QObject(parent)
    , m_configured(sources)
{
    QDir().mkpath(folder());
    m_watcher = new QFileSystemWatcher(this);
    connect(m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] { rescanFolder(); });
    connect(m_watcher, &QFileSystemWatcher::fileChanged, this, [this] { m_rebuildTimer->start(); });

    m_rebuildTimer = new QTimer(this);
    m_rebuildTimer->setSingleShot(true);
    m_rebuildTimer->setInterval(400);
    connect(m_rebuildTimer, &QTimer::timeout, this, &Calendar::reload);

    m_refresh = new QTimer(this);
    m_refresh->setInterval(30 * 60 * 1000);
    connect(m_refresh, &QTimer::timeout, this, [this] {
        for (int i = 0; i < m_sources.size(); ++i)
            if (m_sources.at(i).remote)
                fetch(i);
        if (QDate::currentDate() != m_builtFor)
            rebuild();
    });
    m_refresh->start();

    // Re-expand recurrences when the day changes.
    auto *midnight = new QTimer(this);
    midnight->setInterval(60 * 1000);
    connect(midnight, &QTimer::timeout, this, [this] {
        if (QDate::currentDate() != m_builtFor)
            rebuild();
    });
    midnight->start();

    setupSources(sources);
}

QString Calendar::folder() const
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/islet/calendars");
}

QString Calendar::cachePath(const QString &url) const
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + QStringLiteral("/islet/calendars/")
        + QString::fromLatin1(QCryptographicHash::hash(url.toUtf8(), QCryptographicHash::Sha1).toHex()) + QStringLiteral(".ics");
}

void Calendar::setupSources(const QVariantList &configured)
{
    m_sources.clear();
    for (const QVariant &v : configured) {
        Source s;
        if (v.typeId() == QMetaType::QVariantMap) {
            const QVariantMap m = v.toMap();
            s.location = m.value(QStringLiteral("url")).toString();
            if (s.location.isEmpty())
                s.location = m.value(QStringLiteral("path")).toString();
            s.color = QColor(m.value(QStringLiteral("color")).toString());
            s.userColor = s.color.isValid();
            s.name = m.value(QStringLiteral("name")).toString();
        } else {
            s.location = v.toString();
        }
        s.location = s.location.trimmed();
        if (s.location.isEmpty())
            continue;
        if (s.location.startsWith(QLatin1String("webcal://"), Qt::CaseInsensitive))
            s.location = QStringLiteral("https://") + s.location.mid(9);
        if (s.location.startsWith(QLatin1String("~/")))
            s.location = QDir::homePath() + s.location.mid(1);
        if (s.location.startsWith(QLatin1String("file://")))
            s.location = QUrl(s.location).toLocalFile();
        s.remote = s.location.startsWith(QLatin1String("http"), Qt::CaseInsensitive);
        if (!s.remote && QFileInfo(s.location).isDir()) {
            // a folder of .ics files
            for (const QFileInfo &fi : QDir(s.location).entryInfoList({QStringLiteral("*.ics")}, QDir::Files)) {
                Source f = s;
                f.location = fi.absoluteFilePath();
                m_sources << f;
            }
            m_watcher->addPath(s.location);
            continue;
        }
        m_sources << s;
    }
    m_watcher->addPath(folder());
    rescanFolder();
}

void Calendar::rescanFolder()
{
    // Keep configured sources, refresh the ones coming from the drop folder.
    const QString dir = folder();
    QVector<Source> kept;
    for (const Source &s : std::as_const(m_sources))
        if (s.remote || QFileInfo(s.location).absolutePath() != dir)
            kept << s;
    for (const QFileInfo &fi : QDir(dir).entryInfoList({QStringLiteral("*.ics")}, QDir::Files, QDir::Name)) {
        Source s;
        s.location = fi.absoluteFilePath();
        kept << s;
    }
    m_sources = kept;
    reload();
    for (int i = 0; i < m_sources.size(); ++i)
        if (m_sources.at(i).remote && m_sources.at(i).data.isEmpty())
            fetch(i);
}

void Calendar::reload()
{
    for (int i = 0; i < m_sources.size(); ++i) {
        Source &s = m_sources[i];
        if (!s.color.isValid())
            s.color = kPalette.at(i % kPalette.size());
        const QString path = s.remote ? cachePath(s.location) : s.location;
        QFile f(path);
        if (f.open(QIODevice::ReadOnly))
            s.data = f.readAll();
        if (!s.remote && !m_watcher->files().contains(path) && QFileInfo::exists(path))
            m_watcher->addPath(path);
    }
    rebuild();
}

void Calendar::fetch(int index)
{
    if (!m_net) {
        m_net = new QNetworkAccessManager(this);
        m_net->setRedirectPolicy(QNetworkRequest::NoLessSafeRedirectPolicy);
    }
    const QString url = m_sources.at(index).location;
    QNetworkRequest req{QUrl(url)};
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Islet calendar"));
    req.setTransferTimeout(30000);
    QNetworkReply *reply = m_net->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, url] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            m_error = tr("Couldn't refresh a calendar: %1").arg(reply->errorString());
            Q_EMIT changed();
            return;
        }
        const QByteArray body = reply->readAll();
        if (!body.contains("BEGIN:VCALENDAR")) {
            m_error = tr("A calendar link didn't return iCalendar data");
            Q_EMIT changed();
            return;
        }
        m_error.clear();
        const QString cache = cachePath(url);
        QDir().mkpath(QFileInfo(cache).absolutePath());
        QFile f(cache);
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate))
            f.write(body);
        for (Source &s : m_sources)
            if (s.location == url)
                s.data = body;
        rebuild();
    });
}

void Calendar::parse(const Source &src, QDate from, QDate to, QVector<Instance> &out) const
{
    const QVector<Prop> props = parseLines(src.data);
    QColor color = src.color;
    QString calName = src.name;
    QVector<Event> events;
    Event cur;
    int depth = 0; // nesting inside VEVENT (VALARM etc.)
    bool inEvent = false;
    for (const Prop &p : props) {
        if (p.name == QLatin1String("BEGIN")) {
            if (p.value.trimmed().compare(QLatin1String("VEVENT"), Qt::CaseInsensitive) == 0 && !inEvent) {
                inEvent = true;
                depth = 0;
                cur = Event();
            } else if (inEvent) {
                ++depth;
            }
            continue;
        }
        if (p.name == QLatin1String("END")) {
            if (inEvent && depth > 0)
                --depth;
            else if (inEvent) {
                inEvent = false;
                events << cur;
            }
            continue;
        }
        if (!inEvent) {
            if (p.name == QLatin1String("X-WR-CALNAME") && calName.isEmpty())
                calName = unescape(p.value);
            else if ((p.name == QLatin1String("X-APPLE-CALENDAR-COLOR") || p.name == QLatin1String("COLOR")) && !src.userColor
                     && QColor(p.value.trimmed().left(7)).isValid())
                color = QColor(p.value.trimmed().left(7));
            continue;
        }
        if (depth > 0)
            continue;
        if (p.name == QLatin1String("UID"))
            cur.uid = p.value;
        else if (p.name == QLatin1String("SUMMARY"))
            cur.summary = unescape(p.value);
        else if (p.name == QLatin1String("LOCATION"))
            cur.location = unescape(p.value);
        else if (p.name == QLatin1String("DTSTART"))
            cur.start = parseDateTime(p.value, p.params, &cur.allDay);
        else if (p.name == QLatin1String("DTEND"))
            cur.end = parseDateTime(p.value, p.params);
        else if (p.name == QLatin1String("DURATION"))
            cur.duration = parseDuration(p.value);
        else if (p.name == QLatin1String("RRULE"))
            cur.rrule = p.value;
        else if (p.name == QLatin1String("EXDATE")) {
            for (const QString &v : p.value.split(QLatin1Char(','), Qt::SkipEmptyParts))
                cur.exdates << parseDateTime(v, p.params);
        } else if (p.name == QLatin1String("RECURRENCE-ID"))
            cur.recurrenceId = parseDateTime(p.value, p.params);
        else if (p.name == QLatin1String("STATUS"))
            cur.cancelled = p.value.trimmed().compare(QLatin1String("CANCELLED"), Qt::CaseInsensitive) == 0;
    }

    // Occurrences moved/cancelled individually (RECURRENCE-ID) replace the
    // master's generated ones.
    QHash<QString, QList<QDateTime>> overridden;
    for (const Event &e : std::as_const(events))
        if (e.recurrenceId.isValid())
            overridden[e.uid] << e.recurrenceId;

    const QDateTime windowStart(from, QTime(0, 0));
    const QDateTime windowEnd(to.addDays(1), QTime(0, 0));
    for (const Event &e : std::as_const(events)) {
        if (e.cancelled || !e.start.isValid())
            continue;
        qint64 length = 0;
        if (e.end.isValid())
            length = e.start.secsTo(e.end);
        else if (e.duration >= 0)
            length = e.duration;
        else if (e.allDay)
            length = 86400;
        const QList<QDateTime> skip = e.recurrenceId.isValid() ? QList<QDateTime>() : overridden.value(e.uid);
        expand(e, from, to, [&](const QDateTime &occ) {
            auto same = [&](const QDateTime &x) {
                return e.allDay ? x.date() == occ.date() : qAbs(x.secsTo(occ)) < 60;
            };
            for (const QDateTime &x : e.exdates)
                if (same(x))
                    return;
            for (const QDateTime &x : skip)
                if (same(x))
                    return;
            Instance in;
            in.allDay = e.allDay;
            if (e.allDay) {
                in.start = QDateTime(occ.date(), QTime(0, 0));
                in.end = QDateTime(occ.date().addDays(qMax<qint64>(1, (length + 86399) / 86400)), QTime(0, 0));
            } else {
                in.start = occ.toLocalTime();
                in.end = occ.addSecs(length).toLocalTime();
            }
            if (in.end <= windowStart || in.start >= windowEnd)
                return;
            in.title = e.summary.isEmpty() ? tr("(No title)") : e.summary;
            in.location = e.location;
            in.color = color;
            in.calendar = calName;
            out << in;
        });
    }
}

void Calendar::rebuild()
{
    const QDate today = QDate::currentDate();
    const QDate from = today.addDays(-kDaysBack);
    const QDate to = today.addDays(kDaysAhead);
    QVector<Instance> all;
    for (const Source &s : std::as_const(m_sources))
        if (!s.data.isEmpty())
            parse(s, from, to, all);
    std::sort(all.begin(), all.end(), [](const Instance &a, const Instance &b) {
        if (a.allDay != b.allDay)
            return a.allDay;
        return a.start < b.start;
    });
    m_instances = all;
    m_builtFor = today;
    ++m_revision;
    Q_EMIT changed();
}

QVariantList Calendar::eventsOn(const QVariant &dayValue) const
{
    const QDate day = toDate(dayValue);
    QVariantList out;
    const QDateTime s(day, QTime(0, 0));
    const QDateTime e(day.addDays(1), QTime(0, 0));
    const QLocale loc;
    const bool h24 = !loc.timeFormat(QLocale::ShortFormat).contains(QLatin1String("AP"), Qt::CaseInsensitive);
    const QString fmt = h24 ? QStringLiteral("HH:mm") : QStringLiteral("h:mm AP");
    for (const Instance &in : m_instances) {
        if (in.end <= s || in.start >= e)
            continue;
        QVariantMap m;
        m[QStringLiteral("title")] = in.title;
        m[QStringLiteral("location")] = in.location;
        m[QStringLiteral("allDay")] = in.allDay;
        m[QStringLiteral("start")] = in.start;
        m[QStringLiteral("end")] = in.end;
        m[QStringLiteral("color")] = in.color.name();
        m[QStringLiteral("calendar")] = in.calendar;
        QString when;
        if (in.allDay)
            when = tr("All day");
        else if (in.start < s)
            when = tr("until %1").arg(in.end.time().toString(fmt));
        else
            when = in.start.time().toString(fmt) + QStringLiteral(" – ") + in.end.time().toString(fmt);
        m[QStringLiteral("timeText")] = when;
        m[QStringLiteral("past")] = !in.allDay && in.end < QDateTime::currentDateTime();
        out << m;
    }
    return out;
}

int Calendar::countOn(const QVariant &dayValue) const
{
    const QDate day = toDate(dayValue);
    const QDateTime s(day, QTime(0, 0));
    const QDateTime e(day.addDays(1), QTime(0, 0));
    int n = 0;
    for (const Instance &in : m_instances)
        if (in.end > s && in.start < e)
            ++n;
    return n;
}

void Calendar::openFolder() const
{
    QDesktopServices::openUrl(QUrl::fromLocalFile(folder()));
}
