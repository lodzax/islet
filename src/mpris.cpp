#include "mpris.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#include <QDateTime>
#include <QImage>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QUrl>
#include <cmath>

namespace {

const QString kPrefix = QStringLiteral("org.mpris.MediaPlayer2.");
const QString kPath = QStringLiteral("/org/mpris/MediaPlayer2");
const QString kRootIface = QStringLiteral("org.mpris.MediaPlayer2");
const QString kPlayerIface = QStringLiteral("org.mpris.MediaPlayer2.Player");
const QString kPropsIface = QStringLiteral("org.freedesktop.DBus.Properties");

QDBusConnection bus() { return QDBusConnection::sessionBus(); }

qint64 nowMs() { return QDateTime::currentMSecsSinceEpoch(); }

QVariant unwrap(const QVariant &v)
{
    if (v.userType() == qMetaTypeId<QDBusVariant>())
        return unwrap(v.value<QDBusVariant>().variant());
    return v;
}

QVariantMap toMap(const QVariant &in)
{
    const QVariant v = unwrap(in);
    if (v.userType() == qMetaTypeId<QDBusArgument>()) {
        QVariantMap m;
        v.value<QDBusArgument>() >> m;
        return m;
    }
    return v.toMap();
}

QStringList toStringList(const QVariant &in)
{
    const QVariant v = unwrap(in);
    if (v.userType() == qMetaTypeId<QDBusArgument>()) {
        QStringList l;
        v.value<QDBusArgument>() >> l;
        return l;
    }
    if (v.typeId() == QMetaType::QString)
        return {v.toString()};
    return v.toStringList();
}

QString toPathString(const QVariant &in)
{
    const QVariant v = unwrap(in);
    if (v.userType() == qMetaTypeId<QDBusObjectPath>())
        return v.value<QDBusObjectPath>().path();
    return v.toString();
}

bool ignoredService(const QString &service)
{
    // playerctld only mirrors other players.
    return service == QLatin1String("org.mpris.MediaPlayer2.playerctld");
}

}

Mpris::Mpris(QObject *parent)
    : QObject(parent)
    , m_artColor(QColor(QStringLiteral("#f5f5f7")))
{
    m_net = new QNetworkAccessManager(this);

    bus().connect(QStringLiteral("org.freedesktop.DBus"), QStringLiteral("/org/freedesktop/DBus"),
                  QStringLiteral("org.freedesktop.DBus"), QStringLiteral("NameOwnerChanged"), this,
                  SLOT(onNameOwnerChanged(QString, QString, QString)));
    bus().connect(QString(), kPath, kPropsIface, QStringLiteral("PropertiesChanged"), this,
                  SLOT(onPropertiesChanged(QDBusMessage)));
    bus().connect(QString(), kPath, kPlayerIface, QStringLiteral("Seeked"), this, SLOT(onSeeked(QDBusMessage)));

    const QStringList names = bus().interface()->registeredServiceNames().value();
    for (const QString &name : names) {
        if (name.startsWith(kPrefix) && !ignoredService(name)) {
            const QString owner = bus().interface()->serviceOwner(name).value();
            if (!owner.isEmpty())
                addPlayer(name, owner);
        }
    }
}

// ---- state accessors ------------------------------------------------------

bool Mpris::playing() const { return m_active && m_active->status == QLatin1String("Playing"); }
QString Mpris::title() const { return m_active ? m_active->title : QString(); }
QString Mpris::artist() const { return m_active ? m_active->artists.join(QStringLiteral(", ")) : QString(); }
QString Mpris::album() const { return m_active ? m_active->album : QString(); }
QString Mpris::artUrl() const { return m_active ? m_active->artUrl : QString(); }
QString Mpris::identity() const { return m_active ? m_active->identity : QString(); }
QString Mpris::desktopEntry() const { return m_active ? m_active->desktopEntry : QString(); }
double Mpris::length() const { return m_active ? m_active->lengthUs / 1000.0 : 0; }
bool Mpris::canNext() const { return m_active && m_active->canNext; }
bool Mpris::canPrevious() const { return m_active && m_active->canPrevious; }
bool Mpris::canSeek() const { return m_active && m_active->canSeek && m_active->lengthUs > 0; }
double Mpris::rate() const { return m_active ? m_active->rate : 1.0; }
double Mpris::position() const { return m_active ? m_active->positionUs / 1000.0 : 0; }
double Mpris::positionStamp() const { return m_active ? double(m_active->positionStamp) : 0; }

// ---- bus plumbing -----------------------------------------------------------

void Mpris::onNameOwnerChanged(const QString &name, const QString &oldOwner, const QString &newOwner)
{
    Q_UNUSED(oldOwner)
    if (!name.startsWith(kPrefix) || ignoredService(name))
        return;
    if (newOwner.isEmpty())
        removePlayer(name);
    else
        addPlayer(name, newOwner);
}

void Mpris::addPlayer(const QString &service, const QString &owner)
{
    Player *p = m_players.value(service);
    if (!p) {
        p = new Player;
        p->service = service;
        m_players.insert(service, p);
    }
    p->owner = owner;
    fetchAll(p);
}

void Mpris::removePlayer(const QString &service)
{
    Player *p = m_players.take(service);
    if (!p)
        return;
    if (m_active == p)
        m_active = nullptr;
    delete p;
    choose();
}

QList<Mpris::Player *> Mpris::playersByOwner(const QString &owner) const
{
    QList<Player *> out;
    for (Player *p : std::as_const(m_players)) {
        if (p->owner == owner)
            out.append(p);
    }
    return out;
}

void Mpris::fetchAll(Player *p)
{
    const QString service = p->service;
    auto getAll = [this, service](const QString &iface) {
        auto msg = QDBusMessage::createMethodCall(service, kPath, kPropsIface, QStringLiteral("GetAll"));
        msg << iface;
        auto *w = new QDBusPendingCallWatcher(bus().asyncCall(msg, 3000), this);
        connect(w, &QDBusPendingCallWatcher::finished, this, [this, service, w] {
            w->deleteLater();
            QDBusPendingReply<QVariantMap> reply = *w;
            Player *pl = m_players.value(service);
            if (!pl || reply.isError())
                return;
            applyPlayerProps(pl, reply.value());
        });
    };
    getAll(kRootIface);
    getAll(kPlayerIface);
}

void Mpris::fetchPosition(Player *p)
{
    const QString service = p->service;
    auto msg = QDBusMessage::createMethodCall(service, kPath, kPropsIface, QStringLiteral("Get"));
    msg << kPlayerIface << QStringLiteral("Position");
    auto *w = new QDBusPendingCallWatcher(bus().asyncCall(msg, 2000), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, service, w] {
        w->deleteLater();
        QDBusPendingReply<QDBusVariant> reply = *w;
        Player *pl = m_players.value(service);
        if (!pl || reply.isError())
            return;
        pl->positionUs = reply.value().variant().toLongLong();
        pl->positionStamp = nowMs();
        if (pl == m_active)
            Q_EMIT positionChanged();
    });
}

void Mpris::onPropertiesChanged(const QDBusMessage &msg)
{
    const auto args = msg.arguments();
    if (args.size() < 2)
        return;
    const QString iface = args.at(0).toString();
    if (iface != kPlayerIface && iface != kRootIface)
        return;
    // One process may own several MPRIS names (VLC does); keep them all in sync.
    const QVariantMap props = toMap(args.at(1));
    const bool invalidated = args.size() > 2 && !toStringList(args.at(2)).isEmpty();
    for (Player *p : playersByOwner(msg.service())) {
        applyPlayerProps(p, props);
        if (invalidated)
            fetchAll(p); // some players only invalidate
    }
}

void Mpris::onSeeked(const QDBusMessage &msg)
{
    if (msg.arguments().isEmpty())
        return;
    for (Player *p : playersByOwner(msg.service())) {
        p->positionUs = msg.arguments().at(0).toLongLong();
        p->positionStamp = nowMs();
        if (p == m_active)
            Q_EMIT positionChanged();
    }
}

void Mpris::applyPlayerProps(Player *p, const QVariantMap &props)
{
    bool statusChanged = false;
    bool trackChangedFlag = false;

    for (auto it = props.begin(); it != props.end(); ++it) {
        const QString &key = it.key();
        const QVariant value = unwrap(it.value());
        if (key == QLatin1String("Identity")) {
            p->identity = value.toString();
        } else if (key == QLatin1String("DesktopEntry")) {
            p->desktopEntry = value.toString();
        } else if (key == QLatin1String("PlaybackStatus")) {
            const QString s = value.toString();
            if (s != p->status) {
                p->status = s;
                statusChanged = true;
            }
        } else if (key == QLatin1String("Metadata")) {
            const QVariantMap md = toMap(value);
            const QString oldTitle = p->title;
            const QStringList oldArtists = p->artists;
            p->title = unwrap(md.value(QStringLiteral("xesam:title"))).toString();
            p->artists = toStringList(md.value(QStringLiteral("xesam:artist")));
            p->album = unwrap(md.value(QStringLiteral("xesam:album"))).toString();
            p->artUrl = unwrap(md.value(QStringLiteral("mpris:artUrl"))).toString();
            p->trackId = toPathString(md.value(QStringLiteral("mpris:trackid")));
            p->lengthUs = unwrap(md.value(QStringLiteral("mpris:length"))).toLongLong();
            if (p->title.isEmpty()) {
                // Some browsers only publish a URL; show its file name.
                const QUrl url(unwrap(md.value(QStringLiteral("xesam:url"))).toString());
                p->title = url.fileName();
            }
            if (p->title != oldTitle || p->artists != oldArtists) {
                trackChangedFlag = true;
                p->positionUs = 0;
                p->positionStamp = nowMs();
            }
        } else if (key == QLatin1String("Position")) {
            p->positionUs = value.toLongLong();
            p->positionStamp = nowMs();
        } else if (key == QLatin1String("Rate")) {
            p->rate = value.toDouble() > 0 ? value.toDouble() : 1.0;
        } else if (key == QLatin1String("CanGoNext")) {
            p->canNext = value.toBool();
        } else if (key == QLatin1String("CanGoPrevious")) {
            p->canPrevious = value.toBool();
        } else if (key == QLatin1String("CanSeek")) {
            p->canSeek = value.toBool();
        }
    }

    if ((statusChanged || trackChangedFlag) && p->status == QLatin1String("Playing"))
        p->lastActive = nowMs();
    if (statusChanged || trackChangedFlag)
        fetchPosition(p);

    choose();
    if (p == m_active)
        Q_EMIT changed();
}

void Mpris::choose()
{
    Player *best = nullptr;
    for (Player *p : std::as_const(m_players)) {
        if (p->status == QLatin1String("Playing") && (!best || p->lastActive > best->lastActive))
            best = p;
    }
    if (!best) {
        // Nothing is playing: keep the current one if it still has a track,
        // otherwise the most recently active player with something loaded.
        if (m_active && m_players.values().contains(m_active) && !m_active->title.isEmpty()
            && m_active->status != QLatin1String("Stopped")) {
            best = m_active;
        } else {
            for (Player *p : std::as_const(m_players)) {
                if (p->title.isEmpty() || p->status == QLatin1String("Stopped"))
                    continue;
                if (!best || p->lastActive > best->lastActive)
                    best = p;
            }
        }
    }

    const bool switched = best != m_active;
    m_active = best;

    const QString key = m_active ? m_active->service + QLatin1Char('|') + m_active->title + QLatin1Char('|')
                                       + m_active->artists.join(QLatin1Char(','))
                                 : QString();
    if (switched) {
        Q_EMIT changed();
        Q_EMIT positionChanged();
    }
    if (key != m_lastTrackKey) {
        const bool hadTrack = !m_lastTrackKey.isEmpty();
        m_lastTrackKey = key;
        if (m_active && !m_active->title.isEmpty() && (hadTrack || playing()))
            Q_EMIT trackChanged();
    }
    updateArtColor();
}

void Mpris::call(const QString &method, const QVariantList &args)
{
    if (!m_active)
        return;
    auto msg = QDBusMessage::createMethodCall(m_active->service, kPath, kPlayerIface, method);
    msg.setArguments(args);
    bus().asyncCall(msg);
}

void Mpris::playPause() { call(QStringLiteral("PlayPause")); }
void Mpris::next() { call(QStringLiteral("Next")); }
void Mpris::previous() { call(QStringLiteral("Previous")); }

void Mpris::seekTo(double ms)
{
    if (!m_active)
        return;
    const qint64 target = qint64(ms * 1000.0);
    const QString &tid = m_active->trackId;
    if (!tid.isEmpty() && tid.startsWith(QLatin1Char('/')) && !tid.endsWith(QLatin1String("NoTrack"))) {
        call(QStringLiteral("SetPosition"), {QVariant::fromValue(QDBusObjectPath(tid)), target});
    } else {
        const qint64 current =
            m_active->positionUs + (playing() ? (nowMs() - m_active->positionStamp) * 1000 : 0);
        call(QStringLiteral("Seek"), {target - current});
    }
    m_active->positionUs = target;
    m_active->positionStamp = nowMs();
    Q_EMIT positionChanged();
}

void Mpris::refreshPosition()
{
    if (m_active)
        fetchPosition(m_active);
}

void Mpris::refresh()
{
    // Some players (VLC) correct metadata such as the track length without
    // announcing it, so re-read everything when the full view opens.
    if (!m_active)
        return;
    fetchAll(m_active);
    fetchPosition(m_active);
}

void Mpris::raise()
{
    if (!m_active)
        return;
    auto msg = QDBusMessage::createMethodCall(m_active->service, kPath, kRootIface, QStringLiteral("Raise"));
    bus().asyncCall(msg);
}

// ---- album art colour -------------------------------------------------------

void Mpris::updateArtColor()
{
    const QString url = artUrl();
    if (url == m_artUrlForColor)
        return;
    m_artUrlForColor = url;
    if (m_artReply) {
        m_artReply->abort();
        m_artReply = nullptr;
    }
    if (url.isEmpty()) {
        setArtColor(QColor(QStringLiteral("#f5f5f7")));
        return;
    }
    const QUrl u(url);
    if (u.isLocalFile()) {
        setArtColor(vibrantColor(QImage(u.toLocalFile())));
    } else if (u.scheme() == QLatin1String("http") || u.scheme() == QLatin1String("https")) {
        QNetworkRequest req(u);
        req.setTransferTimeout(8000);
        auto *reply = m_net->get(req);
        m_artReply = reply;
        connect(reply, &QNetworkReply::finished, this, [this, reply, url] {
            reply->deleteLater();
            if (m_artReply == reply)
                m_artReply = nullptr;
            if (reply->error() != QNetworkReply::NoError || url != m_artUrlForColor)
                return;
            setArtColor(vibrantColor(QImage::fromData(reply->readAll())));
        });
    } else if (u.scheme() == QLatin1String("data")) {
        const int comma = url.indexOf(QLatin1Char(','));
        if (comma > 0)
            setArtColor(vibrantColor(QImage::fromData(QByteArray::fromBase64(url.mid(comma + 1).toLatin1()))));
    }
}

void Mpris::setArtColor(const QColor &c)
{
    if (c == m_artColor)
        return;
    m_artColor = c;
    Q_EMIT artColorChanged();
}

QColor Mpris::vibrantColor(const QImage &image)
{
    const QColor fallback(QStringLiteral("#f5f5f7"));
    if (image.isNull())
        return fallback;
    const QImage img = image.scaled(40, 40, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                           .convertToFormat(QImage::Format_RGB32);

    // Hue histogram weighted by how vivid each pixel is; the winning hue
    // bucket's average colour becomes the accent.
    constexpr int bins = 24;
    double weight[bins] = {};
    double rs[bins] = {}, gs[bins] = {}, bs[bins] = {};
    for (int y = 0; y < img.height(); ++y) {
        const QRgb *line = reinterpret_cast<const QRgb *>(img.constScanLine(y));
        for (int x = 0; x < img.width(); ++x) {
            const QColor c = QColor::fromRgb(line[x]);
            float h, s, l;
            c.getHslF(&h, &s, &l);
            if (h < 0)
                continue; // achromatic
            const double w = s * s * (1.0 - std::abs(l - 0.5) * 1.6);
            if (w <= 0.02)
                continue;
            const int b = qBound(0, int(h * bins), bins - 1);
            weight[b] += w;
            rs[b] += c.redF() * w;
            gs[b] += c.greenF() * w;
            bs[b] += c.blueF() * w;
        }
    }
    int best = -1;
    for (int i = 0; i < bins; ++i) {
        if (best < 0 || weight[i] > weight[best])
            best = i;
    }
    if (best < 0 || weight[best] < 1.5)
        return fallback; // greyscale artwork

    QColor avg = QColor::fromRgbF(rs[best] / weight[best], gs[best] / weight[best], bs[best] / weight[best]);
    float h, s, l;
    avg.getHslF(&h, &s, &l);
    s = qBound(0.45f, s * 1.15f, 0.95f);
    l = qBound(0.58f, l, 0.74f);
    return QColor::fromHslF(h, s, l);
}
