#pragma once

#include <QStringList>

class App;

// The command line: everything the app can do without a window, so a scene, a
// screenshot or a sound can be made and checked by a script or an agent.
namespace Cli {

// Whether these arguments ask for one of the commands below rather than the
// window. Decided before QGuiApplication exists, since that needs a display.
bool wants(int argc, char *argv[]);
int run(int argc, char *argv[]);

// `omasandbox window`: the real window, drawn offscreen into a file.
int window(QStringList arguments);
// Presses the keys, waits for things to settle, saves the window and quits.
void photograph(App &app, const QString &file, const QStringList &keys, const QString &size);

} // namespace Cli
