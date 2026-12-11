#pragma once

#include <QDBusMessage>
#include <QObject>

// UPower's DisplayDevice: the composite battery the shell shows.
class Battery : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool present READ present NOTIFY changed)
    Q_PROPERTY(int percent READ percent NOTIFY changed)
    Q_PROPERTY(bool pluggedIn READ pluggedIn NOTIFY changed)
    Q_PROPERTY(bool charging READ charging NOTIFY changed)
    Q_PROPERTY(bool full READ full NOTIFY changed)
    Q_PROPERTY(int minutesLeft READ minutesLeft NOTIFY changed)

public:
    explicit Battery(QObject *parent = nullptr);

    bool present() const { return m_present; }
    int percent() const { return m_percent; }
    bool pluggedIn() const { return m_pluggedIn; }
    bool charging() const { return m_state == 1; }
    bool full() const { return m_state == 4; }
    int minutesLeft() const;

Q_SIGNALS:
    void changed();
    void pluggedInChanged(bool pluggedIn);

private Q_SLOTS:
    void onDeviceChanged(const QDBusMessage &msg);
    void onUPowerChanged(const QDBusMessage &msg);

private:
    void fetch();
    void apply(const QVariantMap &props);
    void setPlugged(bool plugged, bool announce);

    bool m_present = false;
    int m_percent = 0;
    uint m_state = 0;
    qint64 m_timeToEmpty = 0;
    qint64 m_timeToFull = 0;
    bool m_pluggedIn = false;
    bool m_ready = false;
};
