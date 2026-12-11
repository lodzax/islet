#pragma once

#include <QObject>

// Mirrors Plasma's on-screen display. plasmashell broadcasts osdProgress /
// osdText for every volume, brightness, layout... change, so we just listen.
class Osd : public QObject
{
    Q_OBJECT
public:
    explicit Osd(QObject *parent = nullptr);

Q_SIGNALS:
    void progress(const QString &icon, int percent, int maximum, const QString &text);
    void message(const QString &icon, const QString &text);

private Q_SLOTS:
    void onProgress(const QString &icon, int percent, int maximum, const QString &text);
    void onText(const QString &icon, const QString &text);
};
