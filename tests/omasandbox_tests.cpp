// What can break without anyone noticing: the scripts in tests/scenes, saves,
// sounds, the font, and the real window. How the world behaves belongs in a
// scene, which takes five lines and no C++.

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include <clocale>

#include "app.h"
#include "assets.h"
#include "numbers.h"
#include "savefile.h"
#include "script.h"
#include "synth.h"

namespace {

bool write(const QString &path, const QByteArray &contents) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size();
}

QByteArray read(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

// The window's item with this objectName, also when a Repeater made it.
QQuickItem *item(QQuickItem *from, const QString &name) {
    for (auto *child : from->childItems()) {
        if (child->objectName() == name)
            return child;
        if (auto *found = item(child, name))
            return found;
    }
    return nullptr;
}

QString errors(const Script &script) {
    QString all;
    for (const auto &error : script.errors())
        all += QString::fromStdString(error) + '\n';
    return all;
}

} // namespace

class OmasandboxTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        // Neither the user's own elements nor their speakers have a say.
        qputenv("OMASANDBOX_NO_MODS", "1");
        qputenv("OMASANDBOX_SILENT", "1");
    }

    void scenes_data() {
        QTest::addColumn<QString>("path");
        const QString root = QFileInfo(QFINDTESTDATA("omasandbox_tests.cpp")).absolutePath();
        for (const QString &folder : {root + "/scenes", root + "/../scenes"})
            for (const QFileInfo &file : QDir(folder).entryInfoList({"*.box"}, QDir::Files))
                QTest::newRow(qPrintable((folder.endsWith("../scenes") ? "app: " : "") + file.completeBaseName())) << file.filePath();
    }

    void scenes() {
        QFETCH(QString, path);
        Script script(Assets::elements());
        script.letters = [](const std::string &text) { return Assets::font().write(QString::fromStdString(text)); };
        QVERIFY2(script.run(read(path).toStdString(), path.toStdString()), qPrintable(errors(script)));
    }

    void numbersIgnoreTheLocale() {
        // In Czech, C reads "0.15" as 0 and the element table with it.
        const QByteArray before = std::setlocale(LC_NUMERIC, nullptr);
        for (const char *name : {"cs_CZ.UTF-8", "nl_NL.UTF-8", "de_DE.UTF-8"})
            if (std::setlocale(LC_NUMERIC, name))
                break;
        const double number = parseNumber("0.15");
        std::setlocale(LC_NUMERIC, before.constData());
        QCOMPARE(number, 0.15);
    }

    void savesComeBackTheSame() {
        QTemporaryDir dir;
        World world(Assets::elements(), 40, 30), back(Assets::elements(), 8, 8);
        for (int x = 0; x < 40; ++x)
            world.put(x, 29, Assets::elements().find(x % 2 ? "gold" : "magma"));
        world.setTemp(5, 29, 321);
        world.gravity = -1;
        QString error;
        QVERIFY2(SaveFile::write(world, QImage(40, 30, QImage::Format_RGB32), dir.filePath("a.png"), &error), qPrintable(error));
        QVERIFY2(SaveFile::read(back, dir.filePath("a.png"), &error), qPrintable(error));
        QCOMPARE(back.width(), 40);
        QCOMPARE(back.count(), world.count());
        QCOMPARE(back.cell(4, 29).id, world.cell(4, 29).id);
        QCOMPARE(back.cell(5, 29).temp, 321.0f);
        QCOMPARE(back.gravity, -1);
    }

    void brokenSavesAreRefused() {
        QTemporaryDir dir;
        World world(Assets::elements(), 20, 20);
        world.put(1, 1, Assets::elements().find("sand"));
        const QByteArray good = SaveFile::pack(world);
        for (qsizetype size = 0; size < good.size(); size += 1 + good.size() / 50)
            QVERIFY(!SaveFile::unpack(world, good.left(size)));
        QImage(8, 8, QImage::Format_RGB32).save(dir.filePath("holiday.png"));
        QString error;
        QVERIFY(!SaveFile::read(world, dir.filePath("holiday.png"), &error));
        QVERIFY(!error.isEmpty());
        QCOMPARE(world.count(), 1); // what was there stays
    }

    void everySoundCanBeHeard() {
        QTemporaryDir dir;
        for (const QString &name : Synth::names()) {
            QString error;
            QVERIFY2(Synth::writeWav(name, dir.filePath("a.wav"), &error), qPrintable(error));
            const QByteArray wav = read(dir.filePath("a.wav")).mid(44);
            const auto *samples = reinterpret_cast<const qint16 *>(wav.constData());
            int loudest = 0;
            for (qsizetype i = 0; i < wav.size() / 2; ++i)
                loudest = std::max(loudest, std::abs(int(samples[i])));
            QVERIFY2(loudest > 600, qPrintable(name + " is silent"));
            QVERIFY2(loudest < 32000, qPrintable(name + " is clipped"));
        }
    }

    void theFontHasEveryLetter() {
        // Of the languages the app is translated to with the font in mind.
        for (const char *code : {"en", "cs", "nl"}) {
            const QJsonObject catalog = QJsonDocument::fromJson(read(QString(":/i18n/%1.json").arg(code))).object();
            QVERIFY(!catalog.isEmpty());
            for (const QJsonValue &value : catalog) {
                QString text = value.toString();
                for (const QJsonValue &form : value.toObject())
                    text += form.toString();
                for (const char32_t letter : text.toStdU32String())
                    QVERIFY2(Assets::font().has(letter), qPrintable(QString("%1 needs a glyph for %2").arg(code, QString::fromUcs4(&letter, 1))));
            }
        }
    }

    void themeFollowsThePalette() {
        QTemporaryDir dir;
        QCOMPARE(Theme(dir.path()).accent(), QColor("#FFD60A"));
        QVERIFY(QDir(dir.path()).mkpath("theme"));
        QVERIFY(write(dir.path() + "/theme/colors.toml", "accent = \"#112233\"\nbackground = #fafafa # paper\nforeground = '#202020'\n"));
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#112233"));
        QCOMPARE(theme.background(), QColor("#fafafa"));
        QVERIFY(theme.light());
    }

    void theWindowWorks() {
        QTemporaryDir dir;
        QVERIFY(write(dir.filePath("language"), "en\n"));
        App app({dir.filePath("language"), dir.filePath("current"), dir.filePath("settings.conf"), dir.filePath("data")});
        QStringList warnings;
        connect(&app.engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &found) {
            for (const auto &warning : found)
                warnings << warning.toString();
        });
        QVERIFY(app.load());
        QQuickWindow *window = app.window();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));
        Game &game = app.game;
        auto *canvas = item(window->contentItem(), "canvas");
        QVERIFY(canvas);
        QTRY_VERIFY(game.world().width() > 100);

        // Pause, draw, undo, redo.
        QTest::keyClick(window, Qt::Key_Space);
        QVERIFY(game.paused());
        game.setElement("gold");
        const QPoint middle = canvas->mapToScene(QPointF(canvas->width() / 2, canvas->height() / 2)).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, {}, middle);
        const int drawn = game.world().count();
        QVERIFY(drawn > 0);
        QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
        QCOMPARE(game.world().count(), 0);
        QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
        QCOMPARE(game.world().count(), drawn);
        QTest::mouseClick(window, Qt::RightButton, {}, middle);
        QVERIFY(game.world().count() < drawn);

        // Finding an element by typing. The keys that are shortcuts elsewhere
        // are letters here.
        auto *search = window->findChild<QObject *>("searchPanel");
        QTest::keyClick(window, Qt::Key_E);
        QTRY_VERIFY(search->property("opened").toBool());
        for (const Qt::Key key : {Qt::Key_M, Qt::Key_A, Qt::Key_G, Qt::Key_M})
            QTest::keyClick(window, key);
        QTest::keyClick(window, Qt::Key_Return);
        QCOMPARE(game.element(), QString("magma"));
        QTRY_VERIFY(!search->property("visible").toBool());

        // Every panel opens and closes.
        for (const auto &[key, name] : {std::pair{'S', "settingsPanel"}, {'L', "savesPanel"}, {'I', "infoPanel"}, {'?', "helpPanel"}}) {
            auto *panel = window->findChild<QObject *>(name);
            QTest::keyClick(window, key);
            QTRY_VERIFY2(panel->property("opened").toBool(), name);
            QTest::keyClick(window, Qt::Key_Escape);
            QTRY_VERIFY2(!panel->property("visible").toBool(), name);
        }

        // Saving, and getting it back after clearing.
        const int before = game.world().count();
        QVERIFY(game.save("Test"));
        QCOMPARE(game.saves().size(), 1);
        QTest::keyClick(window, Qt::Key_R);
        QCOMPARE(game.world().count(), 0);
        QVERIFY(game.load(game.saves().first().toMap().value("path").toString()));
        QCOMPARE(game.world().count(), before);

        // Another language, while it runs.
        QSignalSpy changed(&app.translator, &Translator::changed);
        QVERIFY(write(dir.filePath("language"), "cs\n"));
        QTRY_VERIFY(!changed.isEmpty());
        QCOMPARE(game.elementName(), QString("Magma"));
        QCOMPARE(game.describe("sand").value("name").toString(), QString("Písek"));

        // Closing keeps the world for next time.
        window->close();
        World kept(Assets::elements(), 8, 8);
        QVERIFY(SaveFile::read(kept, dir.filePath("data/last.png"), nullptr));
        QCOMPARE(kept.count(), game.world().count());

        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
    }
};

QTEST_MAIN(OmasandboxTests)
#include "omasandbox_tests.moc"
