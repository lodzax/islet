#include "busmonitor.h"

#include <QImage>
#include <cstring>
#include <dbus/dbus.h>

// A private libdbus connection that becomes a D-Bus *monitor*: it receives
// copies of matching messages without anyone noticing. QtDBus cannot be used
// for this because it would try to answer the method calls it sees.

namespace {

QString iterString(DBusMessageIter *it)
{
    const char *s = nullptr;
    dbus_message_iter_get_basic(it, &s);
    return QString::fromUtf8(s ? s : "");
}

QImage iterImage(DBusMessageIter *variant)
{
    // (iiibiiay): width, height, rowstride, has_alpha, bits_per_sample, channels, data
    if (dbus_message_iter_get_arg_type(variant) != DBUS_TYPE_STRUCT)
        return {};
    DBusMessageIter s;
    dbus_message_iter_recurse(variant, &s);
    dbus_int32_t w = 0, h = 0, stride = 0, bps = 0, channels = 0;
    dbus_bool_t alpha = false;
    auto nextInt = [&s](dbus_int32_t &out) {
        if (dbus_message_iter_get_arg_type(&s) != DBUS_TYPE_INT32)
            return false;
        dbus_message_iter_get_basic(&s, &out);
        dbus_message_iter_next(&s);
        return true;
    };
    if (!nextInt(w) || !nextInt(h) || !nextInt(stride))
        return {};
    if (dbus_message_iter_get_arg_type(&s) != DBUS_TYPE_BOOLEAN)
        return {};
    dbus_message_iter_get_basic(&s, &alpha);
    dbus_message_iter_next(&s);
    if (!nextInt(bps) || !nextInt(channels))
        return {};
    if (dbus_message_iter_get_arg_type(&s) != DBUS_TYPE_ARRAY)
        return {};
    DBusMessageIter data;
    dbus_message_iter_recurse(&s, &data);
    const uchar *bytes = nullptr;
    int len = 0;
    dbus_message_iter_get_fixed_array(&data, &bytes, &len);

    if (w <= 0 || h <= 0 || w > 4096 || h > 4096 || bps != 8 || (channels != 3 && channels != 4))
        return {};
    if (qint64(len) < qint64(stride) * (h - 1) + qint64(w) * channels)
        return {};
    const QImage::Format fmt = (alpha && channels == 4) ? QImage::Format_RGBA8888
                             : channels == 4            ? QImage::Format_RGBX8888
                                                        : QImage::Format_RGB888;
    QImage img(bytes, w, h, stride, fmt);
    img = img.copy(); // detach from the message buffer
    if (img.width() > 160 || img.height() > 160)
        img = img.scaled(160, 160, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    return img;
}

QVariantMap parseNotify(DBusMessage *msg)
{
    QVariantMap n;
    if (std::strcmp(dbus_message_get_signature(msg), "susssasa{sv}i") != 0)
        return n;
    DBusMessageIter it;
    if (!dbus_message_iter_init(msg, &it))
        return n;

    n[QStringLiteral("appName")] = iterString(&it);
    dbus_message_iter_next(&it);
    dbus_uint32_t replaces = 0;
    dbus_message_iter_get_basic(&it, &replaces);
    n[QStringLiteral("replacesId")] = uint(replaces);
    dbus_message_iter_next(&it);
    n[QStringLiteral("appIcon")] = iterString(&it);
    dbus_message_iter_next(&it);
    n[QStringLiteral("summary")] = iterString(&it);
    dbus_message_iter_next(&it);
    n[QStringLiteral("body")] = iterString(&it);
    dbus_message_iter_next(&it);

    QStringList actions;
    {
        DBusMessageIter arr;
        dbus_message_iter_recurse(&it, &arr);
        while (dbus_message_iter_get_arg_type(&arr) == DBUS_TYPE_STRING) {
            actions << iterString(&arr);
            dbus_message_iter_next(&arr);
        }
    }
    n[QStringLiteral("actions")] = actions;
    dbus_message_iter_next(&it);

    {
        DBusMessageIter hints;
        dbus_message_iter_recurse(&it, &hints);
        while (dbus_message_iter_get_arg_type(&hints) == DBUS_TYPE_DICT_ENTRY) {
            DBusMessageIter entry, var;
            dbus_message_iter_recurse(&hints, &entry);
            const QString key = iterString(&entry);
            dbus_message_iter_next(&entry);
            dbus_message_iter_recurse(&entry, &var);
            const int t = dbus_message_iter_get_arg_type(&var);

            if (key == QLatin1String("desktop-entry") && t == DBUS_TYPE_STRING) {
                n[QStringLiteral("desktopEntry")] = iterString(&var);
            } else if ((key == QLatin1String("image-path") || key == QLatin1String("image_path"))
                       && t == DBUS_TYPE_STRING) {
                n[QStringLiteral("imagePath")] = iterString(&var);
            } else if (key == QLatin1String("urgency") && t == DBUS_TYPE_BYTE) {
                unsigned char u = 1;
                dbus_message_iter_get_basic(&var, &u);
                n[QStringLiteral("urgency")] = int(u);
            } else if ((key == QLatin1String("image-data") || key == QLatin1String("image_data")
                        || key == QLatin1String("icon_data"))
                       && t == DBUS_TYPE_STRUCT) {
                const QImage img = iterImage(&var);
                if (!img.isNull())
                    n[QStringLiteral("image")] = img;
            } else if (key == QLatin1String("transient") && t == DBUS_TYPE_BOOLEAN) {
                dbus_bool_t b = false;
                dbus_message_iter_get_basic(&var, &b);
                n[QStringLiteral("transient")] = bool(b);
            }
            dbus_message_iter_next(&hints);
        }
    }
    dbus_message_iter_next(&it);
    dbus_int32_t timeout = -1;
    if (dbus_message_iter_get_arg_type(&it) == DBUS_TYPE_INT32)
        dbus_message_iter_get_basic(&it, &timeout);
    n[QStringLiteral("timeout")] = int(timeout);
    return n;
}

}

namespace {

QVariant readValue(DBusMessageIter *it);

QVariant readArray(DBusMessageIter *it)
{
    const int elem = dbus_message_iter_get_element_type(it);
    DBusMessageIter sub;
    dbus_message_iter_recurse(it, &sub);
    if (elem == DBUS_TYPE_DICT_ENTRY) {
        QVariantMap map;
        while (dbus_message_iter_get_arg_type(&sub) == DBUS_TYPE_DICT_ENTRY) {
            DBusMessageIter entry;
            dbus_message_iter_recurse(&sub, &entry);
            const QVariant key = readValue(&entry);
            dbus_message_iter_next(&entry);
            map.insert(key.toString(), readValue(&entry));
            dbus_message_iter_next(&sub);
        }
        return map;
    }
    if (elem == DBUS_TYPE_BYTE) {
        const char *bytes = nullptr;
        int len = 0;
        dbus_message_iter_get_fixed_array(&sub, &bytes, &len);
        return QByteArray(bytes, qMin(len, 4096));
    }
    QVariantList list;
    while (dbus_message_iter_get_arg_type(&sub) != DBUS_TYPE_INVALID) {
        list << readValue(&sub);
        dbus_message_iter_next(&sub);
    }
    return list;
}

QVariant readValue(DBusMessageIter *it)
{
    DBusBasicValue v;
    switch (dbus_message_iter_get_arg_type(it)) {
    case DBUS_TYPE_STRING:
    case DBUS_TYPE_OBJECT_PATH:
    case DBUS_TYPE_SIGNATURE:
        dbus_message_iter_get_basic(it, &v);
        return QString::fromUtf8(v.str ? v.str : "");
    case DBUS_TYPE_BOOLEAN:
        dbus_message_iter_get_basic(it, &v);
        return bool(v.bool_val);
    case DBUS_TYPE_BYTE:
        dbus_message_iter_get_basic(it, &v);
        return int(v.byt);
    case DBUS_TYPE_INT16:
        dbus_message_iter_get_basic(it, &v);
        return int(v.i16);
    case DBUS_TYPE_UINT16:
        dbus_message_iter_get_basic(it, &v);
        return uint(v.u16);
    case DBUS_TYPE_INT32:
        dbus_message_iter_get_basic(it, &v);
        return int(v.i32);
    case DBUS_TYPE_UINT32:
        dbus_message_iter_get_basic(it, &v);
        return uint(v.u32);
    case DBUS_TYPE_INT64:
        dbus_message_iter_get_basic(it, &v);
        return qlonglong(v.i64);
    case DBUS_TYPE_UINT64:
        dbus_message_iter_get_basic(it, &v);
        return qulonglong(v.u64);
    case DBUS_TYPE_DOUBLE:
        dbus_message_iter_get_basic(it, &v);
        return v.dbl;
    case DBUS_TYPE_VARIANT: {
        DBusMessageIter sub;
        dbus_message_iter_recurse(it, &sub);
        return readValue(&sub);
    }
    case DBUS_TYPE_ARRAY:
        return readArray(it);
    case DBUS_TYPE_STRUCT: {
        QVariantList fields;
        DBusMessageIter sub;
        dbus_message_iter_recurse(it, &sub);
        while (dbus_message_iter_get_arg_type(&sub) != DBUS_TYPE_INVALID) {
            fields << readValue(&sub);
            dbus_message_iter_next(&sub);
        }
        return fields;
    }
    default:
        return {};
    }
}

QVariantList readArgs(DBusMessage *msg)
{
    QVariantList args;
    DBusMessageIter it;
    if (!dbus_message_iter_init(msg, &it))
        return args;
    do {
        args << readValue(&it);
    } while (dbus_message_iter_next(&it));
    return args;
}

QString str(const char *s) { return QString::fromUtf8(s ? s : ""); }

}

void BusMonitorThread::run()
{
    DBusError err;
    dbus_error_init(&err);
    DBusConnection *conn = dbus_bus_get_private(DBUS_BUS_SESSION, &err);
    if (!conn) {
        Q_EMIT failed(QString::fromUtf8(err.message ? err.message : "no session bus"));
        dbus_error_free(&err);
        return;
    }
    dbus_connection_set_exit_on_disconnect(conn, false);

    DBusMessage *call = dbus_message_new_method_call("org.freedesktop.DBus", "/org/freedesktop/DBus",
                                                     "org.freedesktop.DBus.Monitoring", "BecomeMonitor");
    DBusMessageIter it, arr;
    dbus_message_iter_init_append(call, &it);
    dbus_message_iter_open_container(&it, DBUS_TYPE_ARRAY, "s", &arr);
    const char *rules[] = {
        // desktop notifications
        "type='method_call',interface='org.freedesktop.Notifications',member='Notify'",
        // KDE job progress (file copies/moves, KDE Connect, KIO downloads...)
        "type='method_call',interface='org.kde.JobViewServer',member='requestView'",
        "type='method_call',interface='org.kde.JobViewServerV2',member='requestView'",
        "type='method_call',interface='org.kde.JobViewV2'",
        "type='method_call',interface='org.kde.JobViewV3'",
    };
    for (const char *rule : rules)
        dbus_message_iter_append_basic(&arr, DBUS_TYPE_STRING, &rule);
    dbus_message_iter_close_container(&it, &arr);
    dbus_uint32_t flags = 0;
    dbus_message_iter_append_basic(&it, DBUS_TYPE_UINT32, &flags);

    DBusMessage *reply = dbus_connection_send_with_reply_and_block(conn, call, 3000, &err);
    dbus_message_unref(call);
    if (!reply) {
        Q_EMIT failed(QString::fromUtf8(err.message ? err.message : "BecomeMonitor refused"));
        dbus_error_free(&err);
        dbus_connection_close(conn);
        dbus_connection_unref(conn);
        return;
    }
    dbus_message_unref(reply);

    while (!m_stop) {
        if (!dbus_connection_read_write(conn, 500))
            break; // disconnected
        while (DBusMessage *msg = dbus_connection_pop_message(conn)) {
            if (dbus_message_get_type(msg) == DBUS_MESSAGE_TYPE_METHOD_CALL) {
                const QString iface = str(dbus_message_get_interface(msg));
                const QString member = str(dbus_message_get_member(msg));
                if (iface == QLatin1String("org.freedesktop.Notifications") && member == QLatin1String("Notify")) {
                    QVariantMap n = parseNotify(msg);
                    if (!n.isEmpty())
                        Q_EMIT notify(n);
                } else if (iface.startsWith(QLatin1String("org.kde.JobView"))) {
                    Q_EMIT jobCall(str(dbus_message_get_sender(msg)), str(dbus_message_get_path(msg)), iface, member,
                                   readArgs(msg));
                }
            }
            dbus_message_unref(msg);
        }
    }
    if (!m_stop)
        Q_EMIT failed(QStringLiteral("monitor connection closed"));
    dbus_connection_close(conn);
    dbus_connection_unref(conn);
}
