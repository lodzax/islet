#pragma once

#include <QObject>
#include <QVariantList>

// "AirDrop" for Plasma: lists phones paired with KDE Connect that are in
// reach, and sends files to them. Transfer progress then shows up through
// KDE's job tracker like any other copy.
class Phones : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList devices READ devices NOTIFY devicesChanged)
    Q_PROPERTY(bool available READ available NOTIFY availableChanged)

public:
    explicit Phones(QObject *parent = nullptr);

    QVariantList devices() const { return m_devices; }
    bool available() const { return m_available; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void send(const QString &deviceId, const QStringList &urls);
    Q_INVOKABLE void sendText(const QString &deviceId, const QString &text);

Q_SIGNALS:
    void devicesChanged();
    void availableChanged();
    void sent(const QString &deviceName, int count);

private Q_SLOTS:
    void scheduleRefresh();

private:
    QVariantList m_devices;
    bool m_available = false;
    bool m_refreshQueued = false;
    int m_generation = 0;
};
