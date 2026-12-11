#pragma once

#include <QObject>
#include <QPointer>
#include <QRect>
#include <QWindow>

// Glue between QML and the compositor: input region, desktop-entry lookups,
// and the "--toggle" remote command.
class Shell : public QObject
{
    Q_OBJECT
public:
    explicit Shell(QObject *parent = nullptr);

    void setWindow(QWindow *window);

    // Only this rectangle of the surface receives pointer input; everything
    // else clicks through to whatever is underneath.
    Q_INVOKABLE void setInputRegion(qreal x, qreal y, qreal w, qreal h);

    // Icon name for a desktop entry id ("org.kde.dolphin" -> "system-file-manager").
    Q_INVOKABLE QString iconForDesktopEntry(const QString &entry) const;

    // Starts an application by desktop entry id.
    Q_INVOKABLE void launch(const QString &entry) const;

Q_SIGNALS:
    void toggleRequested();
    void demoRequested(const QString &what);
    void snapshotRequested(const QString &path);

private:
    void applyRegion();

    QPointer<QWindow> m_window;
    QRect m_region;
    QRect m_applied;
    bool m_pending = false;
};
