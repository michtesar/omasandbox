#include "cli.h"

#include <QElapsedTimer>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QTextStream>
#include <QTimer>

#include <cmath>

#include "app.h"
#include "assets.h"
#include "renderer.h"
#include "savefile.h"
#include "script.h"
#include "synth.h"

namespace {

const char *kHelp = R"(Omasandbox, a falling-sand toy for Omarchy.

  omasandbox [picture.png]              open the window, with a saved world
  omasandbox run <scene> [--json]       run a script; exits 1 if an expect fails
  omasandbox shot <scene> <out.png>     run a script and draw what it leaves,
                                        in a picture the window can open
       --ticks N   run this many more    --scale N   screen pixels a cell (6)
       --view normal|heat|plain|charge   --size WxH  world size, before the script
       --ambient 0..1  --background RRGGBB  --crt  --haze
  omasandbox window <scene> <out.png>   the whole window, drawn offscreen
       --ticks N  --size WxH  --keys "Space Ctrl+S"  --element key
       --language cs  --theme name-or-folder  --crt
  omasandbox elements [--json]          every element
  omasandbox element <key>              one element and what it reacts with
  omasandbox check                      look for mistakes in the element table
  omasandbox bench [scene] [--ticks N]  time a scene
  omasandbox sound <name> <out.wav>     one sound; without a name, their names

A <scene> is one that comes with the app (omasandbox scenes), a script, a saved
picture, or - for a script on standard input. docs/scenes.md has the language.
)";

const QStringList kCommands{"run", "shot", "elements", "element", "check", "bench", "sound", "scenes", "help", "--help", "-h", "--version"};

QTextStream &out() { static QTextStream stream(stdout); return stream; }
QTextStream &err() { static QTextStream stream(stderr); return stream; }

// Takes `--name value` out of the arguments.
QString option(QStringList &arguments, const QString &name, const QString &fallback = {}) {
    const qsizetype at = arguments.indexOf(name);
    if (at < 0 || at + 1 >= arguments.size())
        return fallback;
    const QString value = arguments[at + 1];
    arguments.remove(at, 2);
    return value;
}

bool flag(QStringList &arguments, const QString &name) { return arguments.removeAll(name) > 0; }

QString category(const Element &e) { return QString::fromStdString(e.category); }

QString fullName(const Element &e) {
    const QString name = QString::fromStdString(e.name);
    return e.form.empty() ? name : name + " (" + QString::fromStdString(e.form) + ")";
}

View viewNamed(const QString &name) {
    return name == "heat" ? View::Heat : name == "plain" ? View::Plain : name == "charge" ? View::Charge : View::Normal;
}

struct Session {
    Script script{Assets::elements()};
    HeadlessRenderer renderer;
    Look look;
    bool json = false;
    QStringList printed;

    Session() {
        script.letters = [](const std::string &text) { return Assets::font().write(QString::fromStdString(text)); };
        script.onPrint = [this](const std::string &line) {
            if (json) printed << QString::fromStdString(line);
            else out() << QString::fromStdString(line) << Qt::endl;
        };
        script.onShot = [this](const World &, const std::string &file, int scale, const std::string &view) {
            look.view = viewNamed(QString::fromStdString(view));
            return shot(QString::fromStdString(file), scale);
        };
    }

    bool shot(const QString &file, int scale) {
        World &world = script.world();
        world.wakeAll(); // the painter is new, so every chunk is
        CellPainter painter;
        painter.update(world, look.view);
        if (!renderer.valid())
            err() << "no GPU context (" << renderer.error() << "), drawing without light" << Qt::endl;
        const QImage image = renderer.draw(painter, true, look, QSize(world.width(), world.height()) * scale, 320);
        // Like a saved world, so the app can open what a script made.
        if (QString error; !SaveFile::write(world, image, file, &error)) {
            err() << "couldn't write " << file << ": " << error << Qt::endl;
            return false;
        }
        return true;
    }

    // A scene by name, a script file, a saved picture or standard input.
    bool load(const QString &what) {
        if (what.endsWith(".png")) {
            QString error;
            if (SaveFile::read(script.world(), what, &error))
                return true;
            err() << what << ": " << error << Qt::endl;
            return false;
        }
        bool found = true;
        QString text;
        if (what == "-") {
            QFile in;
            if (in.open(stdin, QIODevice::ReadOnly))
                text = QString::fromUtf8(in.readAll());
        } else {
            text = Assets::scene(what, &found);
        }
        if (!found) {
            err() << "no scene called " << what << Qt::endl;
            return false;
        }
        const bool ok = script.run(text.toStdString(), what.toStdString());
        if (!json)
            for (const auto &problem : script.errors())
                err() << QString::fromStdString(problem) << Qt::endl;
        return ok;
    }
};

QJsonObject describe(const ElementTable &table, const Element &e) {
    static const char *phases[] = {"empty", "solid", "powder", "liquid", "gas", "energy", "tool"};
    QJsonObject object{{"key", QString::fromStdString(e.key)}, {"name", fullName(e)}, {"category", category(e)},
                       {"phase", phases[int(e.phase)]}, {"density", e.density}, {"hidden", e.hidden}};
    const auto name = [&](Id id) { return QString::fromStdString(table[id].key); };
    if (std::isfinite(e.hotAt)) object["above"] = QJsonObject{{"temp", e.hotAt}, {"becomes", name(e.hotTo)}};
    if (std::isfinite(e.coldAt)) object["below"] = QJsonObject{{"temp", e.coldAt}, {"becomes", name(e.coldTo)}};
    if (e.burn > 0) object["burns"] = QJsonObject{{"chance", e.burn}, {"ticks", e.burnTime}, {"leaves", name(e.burnTo)}};
    if (e.boom) object["explodes"] = e.boom;
    if (e.conducts > 0) object["conducts"] = e.conducts;
    return object;
}

QString outcome(const ElementTable &table, Id from, Id to) {
    return QString::fromStdString(table[to == kSame ? from : to].key);
}

int elements(QStringList arguments) {
    const ElementTable &table = Assets::elements();
    const bool json = flag(arguments, "--json");
    QJsonArray array;
    for (size_t i = 1; i < table.all().size(); ++i) {
        const Element &e = table.all()[i];
        if (json)
            array << describe(table, e);
        else
            out() << QString::fromStdString(e.key).leftJustified(26) << category(e).leftJustified(10) << fullName(e) << Qt::endl;
    }
    if (json)
        out() << QJsonDocument(array).toJson();
    return 0;
}

int element(const QStringList &arguments) {
    const ElementTable &table = Assets::elements();
    const Id id = arguments.isEmpty() ? kEmpty : table.find(arguments[0].toStdString());
    if (!id) {
        err() << "which element? omasandbox elements lists them" << Qt::endl;
        return 1;
    }
    out() << QJsonDocument(describe(table, table[id])).toJson();
    for (size_t i = 1; i < table.all().size(); ++i)
        for (const Reaction &r : table.all()[i].reactions)
            if (Id(i) == id || r.other == id) {
                out() << QString::fromStdString(table.all()[i].key) << " + " << QString::fromStdString(table[r.other].key) << " = "
                      << outcome(table, Id(i), r.selfTo) << " + " << outcome(table, r.other, r.otherTo) << "  (" << r.chance << ")";
                if (std::isfinite(r.minTemp)) out() << " above " << r.minTemp;
                if (std::isfinite(r.maxTemp)) out() << " below " << r.maxTemp;
                out() << Qt::endl;
            }
    return 0;
}

int check() {
    const ElementTable &table = Assets::elements();
    for (const auto &problem : table.errors())
        err() << QString::fromStdString(problem) << Qt::endl;
    size_t reactions = 0, shown = 0;
    for (const Element &e : table.all()) {
        reactions += e.reactions.size();
        shown += e.phase != Phase::Tool && e.phase != Phase::Empty && !e.hidden;
    }
    out() << shown << " elements, " << reactions << " reactions, " << table.errors().size() << " mistakes" << Qt::endl;
    return table.errors().empty() ? 0 : 1;
}

int bench(QStringList arguments) {
    const int ticks = option(arguments, "--ticks", "1200").toInt();
    const QString size = option(arguments, "--size");
    Session session;
    if (!size.isEmpty())
        session.script.world().resize(size.section('x', 0, 0).toInt(), size.section('x', 1, 1).toInt());
    if (!session.load(arguments.value(0, "volcano")))
        return 1;
    World &world = session.script.world();
    QElapsedTimer clock;
    qint64 worst = 0;
    double total = 0;
    for (int i = 0; i < ticks; ++i) {
        clock.start();
        world.step();
        const qint64 took = clock.nsecsElapsed();
        worst = std::max(worst, took);
        total += double(took);
    }
    CellPainter painter;
    world.wakeAll();
    clock.start();
    painter.update(world, View::Normal);
    const double paint = double(clock.nsecsElapsed()) / 1e6;
    clock.start();
    session.renderer.draw(painter, true, session.look, QSize(world.width(), world.height()) * 6, 4);
    const double first = double(clock.nsecsElapsed()) / 1e6;
    clock.start();
    for (int i = 0; i < 20; ++i)
        session.renderer.draw(painter, true, session.look, QSize(world.width(), world.height()) * 6, 4);
    out() << QString("%1x%2, %3 cells filled\n").arg(world.width()).arg(world.height()).arg(world.count())
          << QString("tick   %1 ms on average, %2 ms at worst\n").arg(total / ticks / 1e6, 0, 'f', 3).arg(double(worst) / 1e6, 0, 'f', 3)
          << QString("paint  %1 ms for every cell\n").arg(paint, 0, 'f', 3)
          << QString("draw   %1 ms and reading it back (first %2 ms)\n").arg(double(clock.nsecsElapsed()) / 2e7, 0, 'f', 3).arg(first, 0, 'f', 1)
          << QString("memory %1 KB for the world\n").arg(world.cells().size() * sizeof(Cell) / 1024) << Qt::flush;
    return 0;
}

} // namespace

bool Cli::wants(int argc, char *argv[]) { return argc > 1 && kCommands.contains(QString::fromLocal8Bit(argv[1])); }

int Cli::run(int argc, char *argv[]) {
    QGuiApplication app(argc, argv);
    QStringList arguments = app.arguments().mid(1);
    const QString command = arguments.takeFirst();

    if (command == "--version") {
        out() << "omasandbox " << OMASANDBOX_VERSION << Qt::endl;
        return 0;
    }
    if (command == "scenes") {
        for (const QString &name : Assets::scenes())
            out() << name << Qt::endl;
        return 0;
    }
    if (command == "elements") return elements(arguments);
    if (command == "element") return element(arguments);
    if (command == "check") return check();
    if (command == "bench") return bench(arguments);
    if (command == "sound") {
        if (arguments.size() < 2) {
            for (const QString &name : Synth::names())
                out() << name << Qt::endl;
            return arguments.isEmpty() ? 0 : 1;
        }
        QString error;
        if (Synth::writeWav(arguments[0], arguments[1], &error))
            return 0;
        err() << error << Qt::endl;
        return 1;
    }
    if (command == "run" && !arguments.isEmpty()) {
        Session session;
        session.json = flag(arguments, "--json");
        const bool ok = session.load(arguments[0]);
        if (session.json) {
            QJsonArray errors;
            for (const auto &problem : session.script.errors())
                errors << QString::fromStdString(problem);
            out() << QJsonDocument(QJsonObject{{"ok", ok}, {"ticks", qint64(session.script.world().ticks())},
                                               {"expectations", session.script.expectations()}, {"errors", errors},
                                               {"output", QJsonArray::fromStringList(session.printed)}}).toJson();
        }
        return ok ? 0 : 1;
    }
    if (command == "shot") {
        Session session;
        const int ticks = option(arguments, "--ticks", "0").toInt(), scale = std::clamp(option(arguments, "--scale", "6").toInt(), 1, 20);
        const QString size = option(arguments, "--size");
        session.look.view = viewNamed(option(arguments, "--view"));
        session.look.ambient = option(arguments, "--ambient", "0.85").toFloat();
        session.look.background = QColor("#" + option(arguments, "--background", "0e0e14"));
        session.look.crt = flag(arguments, "--crt");
        session.look.haze = flag(arguments, "--haze");
        if (arguments.size() == 2) {
            if (!size.isEmpty())
                session.script.world().resize(size.section('x', 0, 0).toInt(), size.section('x', 1, 1).toInt());
            const bool ok = session.load(arguments[0]);
            for (int i = 0; i < ticks; ++i)
                session.script.world().step();
            return session.shot(arguments[1], scale) && ok ? 0 : 1;
        }
    }
    const bool asked = command.contains("help") || command == "-h";
    (asked ? out() : err()) << kHelp << Qt::flush;
    return asked ? 0 : 1;
}

void Cli::photograph(App &app, const QString &file, const QStringList &keys, const QString &size) {
    if (size.contains('x'))
        app.window()->resize(size.section('x', 0, 0).toInt(), size.section('x', 1, 1).toInt());
    int at = 250;
    for (const QString &key : keys)
        QTimer::singleShot(at += 220, app.window(), [&app, key] { app.press(key); });
    QTimer::singleShot(at + 350, app.window(), [&app, file] {
        // The offscreen mouse starts out over the window.
        QEvent leave(QEvent::Leave);
        QCoreApplication::sendEvent(app.window(), &leave);
        const bool saved = app.window()->grabWindow().save(file);
        QCoreApplication::exit(saved ? 0 : 1);
    });
}

int Cli::window(QStringList arguments) {
    // Settings, saves and the title scene of a fresh install, so what comes
    // out doesn't depend on whose machine this is.
    QTemporaryDir scratch;
    const QString size = option(arguments, "--size", "1280x860"), keys = option(arguments, "--keys"), element = option(arguments, "--element"),
                  language = option(arguments, "--language"), theme = option(arguments, "--theme");
    const int ticks = option(arguments, "--ticks", "0").toInt();
    const bool crt = flag(arguments, "--crt");
    if (arguments.size() != 2) {
        err() << kHelp << Qt::flush;
        return 1;
    }
    QFile file(scratch.filePath("language"));
    if (file.open(QIODevice::WriteOnly))
        file.write(language.toUtf8());
    file.close();
    // A theme by its name or its folder, laid out the way Omarchy has the
    // current one. With neither, the app's own colours.
    for (const QString &folder : {theme, QDir::homePath() + "/.config/omarchy/themes/" + theme, "/usr/share/omarchy/themes/" + theme})
        if (!theme.isEmpty() && QFile::exists(folder + "/colors.toml") && !QFile::exists(scratch.filePath("theme")))
            QFile::link(QFileInfo(folder).absoluteFilePath(), scratch.filePath("theme"));
    qputenv("OMASANDBOX_SILENT", "1");
    App app({scratch.filePath("language"), scratch.path(), scratch.filePath("settings.conf"), scratch.path() + "/data"});
    app.settings.set("crt", crt);
    if (!app.load())
        return 1;
    app.window()->resize(size.section('x', 0, 0).toInt(), size.section('x', 1, 1).toInt());
    QCoreApplication::processEvents();
    if (!(arguments[0].endsWith(".png") ? app.game.load(arguments[0]) : app.game.openScene(arguments[0])))
        return 1;
    for (int i = 0; i < ticks; ++i)
        app.game.world().step();
    app.game.hold(3600); // the same picture every time
    if (!element.isEmpty())
        app.game.setElement(element);
    photograph(app, arguments[1], keys.split(' ', Qt::SkipEmptyParts), {});
    return QCoreApplication::exec();
}
