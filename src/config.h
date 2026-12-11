#pragma once

#include <QVariantMap>

namespace Config {

// Path of the user config file (~/.config/islet/config.json).
QString path();

// Defaults merged with whatever the user has in config.json. Writes the file
// with defaults on first run so every knob is discoverable.
QVariantMap load();

}
