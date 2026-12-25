#pragma once

#include <QString>
#include <QStringList>

#include "elements.h"
#include "pixelfont.h"

// What is compiled into the binary, read once on first use.
namespace Assets {

// The element table, with the user's own files from modDirectory() on top.
const ElementTable &elements();
QString modDirectory();
const PixelFont &font();
QString fontFamily(); // registers the font the first time

QStringList scenes(); // names, in the order they are shown
// A scene that comes with the app, by name, or the contents of a script file.
QString scene(const QString &nameOrPath, bool *found = nullptr);

} // namespace Assets
