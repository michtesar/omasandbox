#pragma once

#include <QQmlPropertyMap>
#include <QSettings>

// What the user can change, with defaults that need no changing. QML reads and
// writes these as plain properties, settings.crt = true, and each change is
// kept in ~/.config/omasandbox/omasandbox.conf.
class Settings : public QQmlPropertyMap {
    Q_OBJECT

public:
    explicit Settings(const QString &file = {}, QObject *parent = nullptr);

    template <typename T> T get(const QString &key) const { return value(key).value<T>(); }
    void set(const QString &key, const QVariant &value);
    Q_INVOKABLE void reset();

signals:
    void changed(const QString &key);

private:
    static const QVariantMap &defaults();
    QSettings m_file;
};
