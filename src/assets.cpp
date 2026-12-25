#include "assets.h"

#include <QDir>
#include <QFile>
#include <QFontDatabase>
#include <QStandardPaths>

namespace {

QString read(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
}

} // namespace

QString Assets::modDirectory() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/omasandbox/elements";
}

const ElementTable &Assets::elements() {
    static const ElementTable table = [] {
        ElementTable t;
        t.parse(read(":/data/elements.txt").toStdString(), "elements.txt");
        if (!qEnvironmentVariableIsSet("OMASANDBOX_NO_MODS"))
            for (const QFileInfo &mod : QDir(modDirectory()).entryInfoList({"*.txt"}, QDir::Files, QDir::Name))
                t.parse(read(mod.filePath()).toStdString(), mod.fileName().toStdString());
        return t;
    }();
    return table;
}

const PixelFont &Assets::font() {
    static const PixelFont font(read(":/data/font.txt"));
    return font;
}

QString Assets::fontFamily() {
    static const QString family = [] {
        const int id = QFontDatabase::addApplicationFontFromData(font().trueType("Omasandbox"));
        return QFontDatabase::applicationFontFamilies(id).value(0);
    }();
    return family;
}

QStringList Assets::scenes() {
    return read(":/scenes/order.txt").split('\n', Qt::SkipEmptyParts);
}

QString Assets::scene(const QString &nameOrPath, bool *found) {
    const QString inside = ":/scenes/" + nameOrPath + ".box";
    const QString path = QFile::exists(inside) ? inside : nameOrPath;
    if (found)
        *found = QFileInfo(path).isFile();
    return read(path);
}
