#include "battery.h"
#include "busmonitor.h"
#include "calendar.h"
#include "config.h"
#include "imageproviders.h"
#include "mpris.h"
#include "notifications.h"
#include "osd.h"
#include "phones.h"
#include "shelf.h"
#include "shell.h"
#include "transfers.h"

#include <LayerShellQt/Window>

#include <QCommandLineParser>
#include <QFileInfo>
#include <QGuiApplication>
#include <QIcon>
#include <QLocalServer>
#include <QLocalSocket>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickView>
#include <QScreen>
#include <QSurfaceFormat>
#include <QTextStream>
#include <QTimer>
#include <unistd.h>

namespace {

constexpr int kSurfaceWidth = 680;
constexpr int kSurfaceHeight = 300;

QString socketName()
{
    return QStringLiteral("islet-%1").arg(getuid());
}

bool sendToRunning(const QByteArray &command)
{
    QLocalSocket socket;
    socket.connectToServer(socketName());
    if (!socket.waitForConnected(300))
        return false;
    socket.write(command + '\n');
    socket.waitForBytesWritten(300);
    socket.disconnectFromServer();
    return true;
}

QScreen *pickScreen(const QString &name)
{
    if (!name.isEmpty()) {
        for (QScreen *s : QGuiApplication::screens()) {
            if (s->name() == name)
                return s;
        }
    }
    return QGuiApplication::primaryScreen();
}

}

int main(int argc, char **argv)
{
    QGuiApplication::setDesktopFileName(QStringLiteral("islet"));
    QQuickWindow::setDefaultAlphaBuffer(true);
    QSurfaceFormat fmt = QSurfaceFormat::defaultFormat();
    fmt.setAlphaBufferSize(8);
    QSurfaceFormat::setDefaultFormat(fmt);

    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("islet"));
    app.setApplicationVersion(QStringLiteral(PROJECT_VERSION_STRING));
    app.setQuitOnLastWindowClosed(false);

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("A Dynamic Island style notch for KDE Plasma"));
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption toggle(QStringLiteral("toggle"), QStringLiteral("Expand or collapse the running island."));
    QCommandLineOption quit(QStringLiteral("quit"), QStringLiteral("Quit the running island."));
    QCommandLineOption demo(QStringLiteral("demo"),
                            QStringLiteral("Preview an activity on the running island: charging, full, low, "
                                           "notification, volume, brightness, text, transfer, dropzone, "
                                           "home, calendar, shelf, mirror."),
                            QStringLiteral("activity"));
    QCommandLineOption agenda(QStringLiteral("agenda"),
                              QStringLiteral("Print the next two weeks of calendar events and exit."));
    parser.addOption(agenda);
    QCommandLineOption snapshot(QStringLiteral("snapshot"),
                                QStringLiteral("Save what the running island shows (transparent PNG) to <file>."),
                                QStringLiteral("file"));
    parser.addOption(snapshot);
    parser.addOption(toggle);
    parser.addOption(quit);
    parser.addOption(demo);
    parser.process(app);

    if (parser.isSet(agenda)) {
        // Local files and cached links only; the running island refreshes links.
        Calendar cal(Config::load().value(QStringLiteral("calendars")).toList());
        QTextStream out(stdout);
        out << cal.sourceCount() << " calendar source(s)\n";
        const QDate today = QDate::currentDate();
        for (int i = 0; i < 14; ++i) {
            const QDate d = today.addDays(i);
            const QVariantList events = cal.eventsOn(d);
            if (events.isEmpty())
                continue;
            out << "\n" << QLocale().toString(d, QStringLiteral("ddd d MMM")) << "\n";
            for (const QVariant &v : events) {
                const QVariantMap e = v.toMap();
                out << "  " << e.value(QStringLiteral("timeText")).toString().leftJustified(16) << e.value(QStringLiteral("title")).toString() << "\n";
            }
        }
        return 0;
    }
    if (parser.isSet(toggle))
        return sendToRunning("toggle") ? 0 : 1;
    if (parser.isSet(quit))
        return sendToRunning("quit") ? 0 : 1;
    if (parser.isSet(snapshot))
        return sendToRunning("snapshot:" + QFileInfo(parser.value(snapshot)).absoluteFilePath().toUtf8()) ? 0 : 1;
    if (parser.isSet(demo))
        return sendToRunning("demo:" + parser.value(demo).toUtf8()) ? 0 : 1;
    if (sendToRunning("ping")) {
        qWarning("islet is already running");
        return 0;
    }

    // "offscreen" is accepted for headless smoke tests (packaging/ci.sh test).
    if (app.platformName() != QLatin1String("wayland") && app.platformName() != QLatin1String("offscreen")) {
        qCritical("islet needs a Wayland session (got %s)", qPrintable(app.platformName()));
        return 2;
    }
    if (QIcon::themeName().isEmpty())
        QIcon::setThemeName(QStringLiteral("breeze-dark"));

    const QVariantMap cfg = Config::load();

    auto *shell = new Shell(&app);
    auto *images = new NotificationImages; // owned by the engine
    auto *mpris = new Mpris(&app);
    auto *battery = new Battery(&app);
    auto *osd = new Osd(&app);
    auto *monitor = new BusMonitorThread(&app);
    auto *notifications = new Notifications(monitor, images, shell, &app);
    auto *transfers = new Transfers(monitor, cfg, &app);
    auto *shelf = new Shelf(&app);
    auto *phones = new Phones(&app);
    auto *calendar = new Calendar(cfg.value(QStringLiteral("calendars")).toList(), &app);
    monitor->start();
    QObject::connect(&app, &QCoreApplication::aboutToQuit, monitor, [monitor] {
        monitor->stop();
        monitor->wait(1500);
    });

    QLocalServer::removeServer(socketName());
    QLocalServer server;
    server.listen(socketName());
    QObject::connect(&server, &QLocalServer::newConnection, &server, [&server, shell] {
        while (QLocalSocket *c = server.nextPendingConnection()) {
            QObject::connect(c, &QLocalSocket::readyRead, c, [c, shell] {
                const QByteArray cmd = c->readAll().trimmed();
                if (cmd == "toggle")
                    Q_EMIT shell->toggleRequested();
                else if (cmd == "quit")
                    QCoreApplication::quit();
                else if (cmd.startsWith("demo:"))
                    Q_EMIT shell->demoRequested(QString::fromUtf8(cmd.mid(5)));
                else if (cmd.startsWith("snapshot:"))
                    Q_EMIT shell->snapshotRequested(QString::fromUtf8(cmd.mid(9)));
            });
            QObject::connect(c, &QLocalSocket::disconnected, c, &QObject::deleteLater);
        }
    });

    QQuickView view;
    view.setColor(Qt::transparent);
    view.setFlags(Qt::FramelessWindowHint | Qt::WindowDoesNotAcceptFocus);
    view.setTitle(QStringLiteral("Islet"));
    view.setResizeMode(QQuickView::SizeRootObjectToView);

    QScreen *screen = pickScreen(cfg.value(QStringLiteral("screen")).toString());
    view.setScreen(screen);
    view.resize(kSurfaceWidth, kSurfaceHeight);

    auto *layer = LayerShellQt::Window::get(&view);
    layer->setScope(QStringLiteral("islet"));
    layer->setLayer(cfg.value(QStringLiteral("layer")).toString() == QLatin1String("top")
                        ? LayerShellQt::Window::LayerTop
                        : LayerShellQt::Window::LayerOverlay);
    layer->setAnchors(LayerShellQt::Window::AnchorTop);
    layer->setExclusiveZone(-1); // hug the very top edge, ignore panels
    layer->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityNone);
    layer->setActivateOnShow(false);
    layer->setWantsToBeOnActiveScreen(false);
    layer->setScreen(screen);

    QQmlEngine *engine = view.engine();
    engine->addImageProvider(QStringLiteral("icon"), new IconProvider);
    engine->addImageProvider(QStringLiteral("notif"), images);
    QQmlContext *ctx = engine->rootContext();
    ctx->setContextProperty(QStringLiteral("Cfg"), cfg);
    ctx->setContextProperty(QStringLiteral("Shell"), shell);
    ctx->setContextProperty(QStringLiteral("Mpris"), mpris);
    ctx->setContextProperty(QStringLiteral("Battery"), battery);
    ctx->setContextProperty(QStringLiteral("Osd"), osd);
    ctx->setContextProperty(QStringLiteral("Notifications"), notifications);
    ctx->setContextProperty(QStringLiteral("Transfers"), transfers);
    ctx->setContextProperty(QStringLiteral("Shelf"), shelf);
    ctx->setContextProperty(QStringLiteral("Phones"), phones);
    ctx->setContextProperty(QStringLiteral("Calendar"), calendar);

    shell->setWindow(&view);
    // Renders only the island itself, never what is underneath it.
    QObject::connect(shell, &Shell::snapshotRequested, &view, [&view](const QString &path) {
        if (!view.grabWindow().save(path))
            qWarning("could not save snapshot to %s", qPrintable(path));
    });
    view.loadFromModule(QStringLiteral("Islet"), QStringLiteral("Main"));
    if (view.status() == QQuickView::Error) {
        for (const auto &e : view.errors())
            qCritical("%s", qPrintable(e.toString()));
        monitor->stop(); // a running QThread would abort the process on destruction
        monitor->wait(1500);
        return 1;
    }
    view.show();

    // Follow the screen if it goes away (e.g. lid closed on a docked laptop).
    QObject::connect(&app, &QGuiApplication::screenRemoved, &view, [&view, layer, cfg](QScreen *gone) {
        if (layer->screen() != gone && view.screen() != gone)
            return;
        QTimer::singleShot(400, &view, [&view, layer, cfg] {
            QScreen *s = pickScreen(cfg.value(QStringLiteral("screen")).toString());
            view.hide();
            view.setScreen(s);
            layer->setScreen(s);
            view.show();
        });
    });
    QObject::connect(&app, &QGuiApplication::screenAdded, &view, [&view, layer, cfg](QScreen *added) {
        const QString wanted = cfg.value(QStringLiteral("screen")).toString();
        if (wanted.isEmpty() || added->name() != wanted)
            return;
        QTimer::singleShot(400, &view, [&view, layer, added] {
            view.hide();
            view.setScreen(added);
            layer->setScreen(added);
            view.show();
        });
    });

    return app.exec();
}
