#include "settings.h"

#include <QLocale>
#include <QStandardPaths>

const QVariantMap &Settings::defaults() {
    static const QVariantMap values{
        {"pixelSize", 5},          // screen pixels a cell, before display scaling
        {"speed", 60},             // ticks a second
        {"airTemp", 20.0},
        {"gravity", 1},
        {"edge", 0},               // Edge: wall, void, loop
        {"lighting", true},
        {"ambient", 0.85},
        {"haze", false},           // moves on its own, so it is asked for
        {"crt", false},
        {"backdrop", "theme"},     // theme, black, day
        {"shake", true},
        {"effects", 0.8},          // volumes
        {"ambience", 0.6},
        {"resume", true},
        {"units", QLocale::system().measurementSystem() == QLocale::ImperialUSSystem ? "F" : "C"},
        {"element", "sand"},
        {"brush", 5},
    };
    return values;
}

Settings::Settings(const QString &file, QObject *parent)
    : QQmlPropertyMap(this, parent),
      m_file(file.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/omasandbox/omasandbox.conf" : file,
             QSettings::IniFormat) {
    for (auto it = defaults().begin(); it != defaults().end(); ++it) {
        // The file holds text; bring it back to the type the default has.
        QVariant value = m_file.value(it.key(), it.value());
        if (!value.convert(it.value().metaType()))
            value = it.value();
        insert(it.key(), value);
    }
    connect(this, &QQmlPropertyMap::valueChanged, this, [this](const QString &key, const QVariant &value) {
        m_file.setValue(key, value);
        emit changed(key);
    });
}

void Settings::set(const QString &key, const QVariant &value) {
    if (this->value(key) == value)
        return;
    insert(key, value);
    m_file.setValue(key, value);
    emit changed(key);
}

void Settings::reset() {
    for (auto it = defaults().begin(); it != defaults().end(); ++it)
        if (it.key() != "element" && it.key() != "brush")
            set(it.key(), it.value());
}
