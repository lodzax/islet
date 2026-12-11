#include "config.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>

namespace {

QVariantMap defaults()
{
    return {
        // Geometry of the resting notch (logical px).
        {"idleWidth", 164},
        {"idleHeight", 32}, // MacBook notch height (≈32 pt)
        // Show the black notch when nothing is happening. false = fully hidden at rest.
        {"showIdle", true},
        // "overlay" sits above panels and fullscreen windows, "top" sits below fullscreen windows.
        {"layer", "overlay"},
        // Output connector to live on (e.g. "eDP-1"). Empty = primary screen.
        {"screen", ""},

        // Interaction
        {"expandOnHover", true},
        {"hoverDelay", 260},
        {"collapseOnLeave", true},
        {"collapseDelay", 90},

        // Activities
        {"media", true},
        {"trackPeek", true},
        {"trackPeekDuration", 3200},
        {"osd", true},
        {"osdTimeout", 1600},
        {"notifications", true},
        {"notificationTimeout", 5500},
        {"respectDoNotDisturb", true},
        {"ignoredApps", QVariantList{}},
        {"battery", true},
        // Expanded-view tabs
        {"calendar", true},
        // iCalendar sources: .ics files, folders of .ics files, or http(s)/webcal URLs
        // (e.g. Google Calendar's "secret address in iCal format").
        {"calendars", QVariantList{}},
        {"shelf", true},
        {"mirror", true},
        // Copy/move/download progress (KDE jobs + browser downloads in the Downloads folder)
        {"transfers", true},
        // Folders watched for partial browser downloads; empty = your Downloads folder.
        {"downloadDirs", QVariantList{}},
        {"lowBatteryLevels", QVariantList{20, 10, 5}},

        // Motion: SpringAnimation parameters for the morph.
        {"spring", 3.4},
        {"damping", 0.30},
        {"mass", 1.0},
        // Stiffer spring used when the expanded island closes.
        {"collapseSpring", 6.5},
        {"collapseDamping", 0.55},

        // Appearance
        {"background", "#000000"},
        {"shadow", true},
        {"use24h", true},
    };
}

}

QString Config::path()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
        + QStringLiteral("/islet/config.json");
}

QVariantMap Config::load()
{
    QVariantMap values = defaults();
    QFile f(path());
    if (f.open(QIODevice::ReadOnly)) {
        const auto doc = QJsonDocument::fromJson(f.readAll());
        if (doc.isObject()) {
            const auto user = doc.object().toVariantMap();
            for (auto it = user.begin(); it != user.end(); ++it)
                values.insert(it.key(), it.value());
        } else {
            qWarning("islet: %s is not valid JSON, using defaults", qPrintable(path()));
        }
    } else {
        QDir().mkpath(QFileInfo(path()).absolutePath());
        QFile out(path());
        if (out.open(QIODevice::WriteOnly))
            out.write(QJsonDocument(QJsonObject::fromVariantMap(values)).toJson());
    }
    return values;
}
