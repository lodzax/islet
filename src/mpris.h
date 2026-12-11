#pragma once

#include <QColor>
#include <QDBusMessage>
#include <QHash>
#include <QObject>
#include <QStringList>

class QNetworkAccessManager;
class QNetworkReply;

// Tracks every MPRIS player on the session bus and exposes the one that
// matters right now (the most recently playing) to QML.
class Mpris : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool hasPlayer READ hasPlayer NOTIFY changed)
    Q_PROPERTY(bool playing READ playing NOTIFY changed)
    Q_PROPERTY(QString title READ title NOTIFY changed)
    Q_PROPERTY(QString artist READ artist NOTIFY changed)
    Q_PROPERTY(QString album READ album NOTIFY changed)
    Q_PROPERTY(QString artUrl READ artUrl NOTIFY changed)
    Q_PROPERTY(QString identity READ identity NOTIFY changed)
    Q_PROPERTY(QString desktopEntry READ desktopEntry NOTIFY changed)
    Q_PROPERTY(double length READ length NOTIFY changed) // ms
    Q_PROPERTY(bool canNext READ canNext NOTIFY changed)
    Q_PROPERTY(bool canPrevious READ canPrevious NOTIFY changed)
    Q_PROPERTY(bool canSeek READ canSeek NOTIFY changed)
    Q_PROPERTY(double rate READ rate NOTIFY changed)
    // Position in ms as of positionStamp (ms since epoch); QML extrapolates.
    Q_PROPERTY(double position READ position NOTIFY positionChanged)
    Q_PROPERTY(double positionStamp READ positionStamp NOTIFY positionChanged)
    Q_PROPERTY(QColor artColor READ artColor NOTIFY artColorChanged)

public:
    explicit Mpris(QObject *parent = nullptr);

    bool hasPlayer() const { return m_active != nullptr; }
    bool playing() const;
    QString title() const;
    QString artist() const;
    QString album() const;
    QString artUrl() const;
    QString identity() const;
    QString desktopEntry() const;
    double length() const;
    bool canNext() const;
    bool canPrevious() const;
    bool canSeek() const;
    double rate() const;
    double position() const;
    double positionStamp() const;
    QColor artColor() const { return m_artColor; }

    Q_INVOKABLE void playPause();
    Q_INVOKABLE void next();
    Q_INVOKABLE void previous();
    Q_INVOKABLE void seekTo(double ms);
    Q_INVOKABLE void refreshPosition();
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void raise();

Q_SIGNALS:
    void changed();
    void positionChanged();
    void artColorChanged();
    // A different song started on the active player (or a new player took over).
    void trackChanged();

private Q_SLOTS:
    void onNameOwnerChanged(const QString &name, const QString &oldOwner, const QString &newOwner);
    void onPropertiesChanged(const QDBusMessage &msg);
    void onSeeked(const QDBusMessage &msg);

private:
    struct Player {
        QString service;
        QString owner;
        QString identity;
        QString desktopEntry;
        QString status;
        QString title;
        QStringList artists;
        QString album;
        QString artUrl;
        QString trackId;
        qint64 lengthUs = 0;
        qint64 positionUs = 0;
        qint64 positionStamp = 0;
        double rate = 1.0;
        bool canNext = false;
        bool canPrevious = false;
        bool canSeek = false;
        qint64 lastActive = 0;
    };

    void addPlayer(const QString &service, const QString &owner);
    void removePlayer(const QString &service);
    void fetchAll(Player *p);
    void fetchPosition(Player *p);
    void applyPlayerProps(Player *p, const QVariantMap &props);
    QList<Player *> playersByOwner(const QString &owner) const;
    void choose();
    void call(const QString &method, const QVariantList &args = {});
    void updateArtColor();
    void setArtColor(const QColor &c);
    static QColor vibrantColor(const QImage &image);

    QHash<QString, Player *> m_players; // by service name
    Player *m_active = nullptr;
    QString m_lastTrackKey;
    QString m_artUrlForColor;
    QColor m_artColor;
    QNetworkAccessManager *m_net = nullptr;
    QNetworkReply *m_artReply = nullptr;
};
