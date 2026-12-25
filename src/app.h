#pragma once

#include <QObject>
#include <QQmlApplicationEngine>
#include <QQmlPropertyMap>
#include <QString>

#include <memory>

#include "game.h"
#include "settings.h"
#include "theme.h"
#include "translator.h"

class QQuickWindow;

// The window and what it is wired to. The app, the offscreen screenshots and
// the tests all start from here, so they all look at the same thing. Tests
// give paths of their own, to stay out of the user's files.
class App {
public:
    struct Paths {
        QString language, theme, settings, data;
    };
    explicit App(const Paths &paths = {});
    ~App();

    bool load();
    QQuickWindow *window() const;
    // For screenshots: presses "Space Ctrl+S" through the window's shortcuts.
    void press(const QString &key);

    Translator translator;
    Theme theme;
    Settings settings;
    Game game;
    std::unique_ptr<QQmlPropertyMap> ui;
    QQmlApplicationEngine engine;
};
