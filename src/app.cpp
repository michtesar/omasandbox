#include "app.h"

#include <QCoreApplication>
#include <QKeySequence>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>

#include "assets.h"
#include "canvas.h"
#include "swatch.h"

App::App(const Paths &paths)
    : translator(paths.language), theme(paths.theme), settings(paths.settings), game(settings, paths.data), ui(QQmlPropertyMap::create()) {
    if (QQuickStyle::name().isEmpty())
        QQuickStyle::setStyle("Material");
    qmlRegisterType<Canvas>("Omasandbox", 1, 0, "Canvas");
    Assets::fontFamily();
    // Before anything is translated; qsTr() bindings follow a switch live.
    QCoreApplication::installTranslator(&translator);
    QObject::connect(&translator, &Translator::changed, &engine, [this] {
        engine.retranslate();
        game.retranslate();
    });
    for (const auto &[key, value] : std::initializer_list<std::pair<const char *, QVariant>>{
             {"u", 2.0}, {"font", 24}, {"surface", QColor("#222")}, {"raised", QColor("#333")}, {"line", QColor("#444")}, {"faint", QColor("#888")}})
        ui->insert(key, value);
    engine.addImageProvider("element", new Swatch);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("settings", &settings);
    engine.rootContext()->setContextProperty("game", &game);
    // Inside Canvas, "game" is its own property.
    engine.rootContext()->setContextProperty("theGame", &game);
    engine.rootContext()->setContextProperty("ui", ui.get());
}

App::~App() {
    // The window goes before what it is bound to.
    qDeleteAll(engine.rootObjects());
}

bool App::load() {
    engine.load(QUrl("qrc:/Main.qml"));
    return !engine.rootObjects().isEmpty();
}

QQuickWindow *App::window() const {
    return engine.rootObjects().isEmpty() ? nullptr : qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
}

void App::press(const QString &key) {
    const QKeySequence wanted(key);
    for (QObject *shortcut : window()->findChildren<QObject *>()) {
        if (!shortcut->inherits("QQuickShortcut") || !shortcut->property("enabled").toBool())
            continue;
        QVariantList sequences = shortcut->property("sequences").toList();
        sequences << shortcut->property("sequence");
        for (const QVariant &sequence : sequences)
            if (sequence.typeId() == QMetaType::QString && QKeySequence(sequence.toString()) == wanted) {
                QMetaObject::invokeMethod(shortcut, "activated");
                return;
            }
    }
}
