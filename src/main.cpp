// Omasandbox: a falling-sand toy for Omarchy.

#include <QGuiApplication>
#include <QIcon>
#include <QQuickWindow>
#include <QSurfaceFormat>
#include <QTimer>

#include <cstring>

#include "app.h"
#include "cli.h"

int main(int argc, char *argv[]) {
    // Decided before QGuiApplication, which refuses to start with no display.
    const bool drawing = argc > 1 && !std::strcmp(argv[1], "window");
    if (Cli::wants(argc, argv) || drawing)
        qputenv("QT_QPA_PLATFORM", "offscreen");
    if (Cli::wants(argc, argv))
        return Cli::run(argc, argv);

    if (qgetenv("QT_QPA_PLATFORM") == "offscreen") {
        QQuickWindow::setGraphicsApi(QSGRendererInterface::Software);
    } else {
        QSurfaceFormat format;
        format.setVersion(3, 3);
        format.setProfile(QSurfaceFormat::CoreProfile);
        QSurfaceFormat::setDefaultFormat(format);
        QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);
    }

    QGuiApplication app(argc, argv);
    app.setApplicationName("omasandbox");
    app.setApplicationVersion(OMASANDBOX_VERSION);
    // Matches the window to omasandbox.desktop, so the compositor and the
    // launcher pick up the icon.
    app.setDesktopFileName("omasandbox");
    app.setWindowIcon(QIcon::fromTheme("omasandbox", QIcon(":/omasandbox.svg")));

    if (drawing)
        return Cli::window(app.arguments().mid(2));

    App sandbox;
    if (!sandbox.load())
        return 1;
    const QString file = app.arguments().value(app.arguments().value(1) == "open" ? 2 : 1);
    if (file.isEmpty() || !sandbox.game.load(file))
        sandbox.game.begin();
    // `omarchy agent look app` runs the app offscreen and tells it through
    // these where to leave a picture and which keys to press first.
    if (const QString shot = qEnvironmentVariable("OMARCHY_LOOK_SCREENSHOT"); !shot.isEmpty()) {
        Cli::photograph(sandbox, shot, qEnvironmentVariable("OMARCHY_LOOK_KEYS").split(' ', Qt::SkipEmptyParts),
                        qEnvironmentVariable("OMARCHY_LOOK_SIZE"));
    }
    return app.exec();
}
