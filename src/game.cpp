#include "game.h"

#include <QCollator>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QLocale>
#include <QSet>
#include <QStandardPaths>
#include <QUrl>

#include <algorithm>
#include <cmath>

#include "assets.h"
#include "savefile.h"
#include "script.h"

namespace {

// Enough to take back a good few mistakes without holding on to much memory.
constexpr size_t kUndoSteps = 40, kUndoBytes = 48u << 20;

const char *const kCategories[] = {"land", "liquids", "life", "powders", "solids", "energy", "weapons", "gases", "food", "machines", "special"};

bool listed(const Element &e) { return e.phase != Phase::Empty && !e.hidden && !e.generated; }

} // namespace

Game::Game(Settings &settings, const QString &dataDirectory, QObject *parent)
    : QObject(parent), m_settings(settings),
      m_data(dataDirectory.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/omasandbox" : dataDirectory),
      m_world(std::make_unique<World>(Assets::elements(), 240, 120, quint32(QDateTime::currentMSecsSinceEpoch() & 0x7fffffff) | 1)) {
    m_clock.setTimerType(Qt::PreciseTimer);
    m_clock.setInterval(1000 / 60);
    connect(&m_clock, &QTimer::timeout, this, &Game::tick);
    // A tiling window changes size in steps; wait for the last one.
    m_resize.setSingleShot(true);
    m_resize.setInterval(90);
    connect(&m_resize, &QTimer::timeout, this, &Game::fit);
    connect(&m_settings, &Settings::changed, this, [this](const QString &key) {
        applyRules();
        if (key == "pixelSize")
            fit();
        if (key == "units")
            refreshStatus(true);
        wakeUp();
    });
    m_brush.color = toRgb565(0xf25a5a);
    m_brush.size = std::clamp(m_settings.get<int>("brush"), 1, 60);
    const QString element = m_settings.get<QString>("element");
    m_element = Assets::elements().has(element.toStdString()) && element != "empty" ? element : "sand";
    m_brush.element = Assets::elements().find(m_element.toStdString());
    applyRules();
    m_sinceStatus.start();
    m_sinceSound.start();
}

Game::~Game() = default;

void Game::applyRules() {
    m_world->airTemp = float(m_settings.get<double>("airTemp"));
    m_world->gravity = std::clamp(m_settings.get<int>("gravity"), -1, 1);
    m_world->edge = Edge(std::clamp(m_settings.get<int>("edge"), 0, 2));
    m_audio.setVolume(float(m_settings.get<double>("effects")), float(m_settings.get<double>("ambience")));
    m_world->wakeAll();
}

void Game::begin() {
    if (m_settings.get<bool>("resume") && QFileInfo::exists(m_data + "/last.png") && SaveFile::read(*m_world, m_data + "/last.png", nullptr)
        && m_world->count() > 0) {
        adopted();
        return;
    }
    openScene("title");
    hold(1.5); // long enough to read
    m_undo.clear();
    emit historyChanged();
}

void Game::keep() {
    if (m_settings.get<bool>("resume") && QDir().mkpath(m_data))
        SaveFile::write(*m_world, picture(2), m_data + "/last.png", nullptr);
    m_settings.set("element", m_element);
    m_settings.set("brush", m_brush.size);
}

// ---- time ----

// The clock only runs while there is something to do: the world is moving, a
// finger is down, or the light is still settling.
void Game::wakeUp(int settle) {
    m_settle = std::max(m_settle, settle);
    if (!m_clock.isActive()) {
        m_elapsed.start();
        m_owed = 0;
        m_clock.start();
    }
}

void Game::hold(double seconds) {
    wakeUp();
    m_owed = -seconds * m_settings.get<int>("speed");
}

void Game::tick() {
    const double seconds = double(m_elapsed.nsecsElapsed()) / 1e9;
    m_elapsed.start();
    for (auto &stroke : m_strokes)
        if (!stroke.line && Assets::elements()[stroke.element].key != "drag")
            dab(stroke, stroke.last, false);

    const bool moving = !m_paused && m_world->awake();
    if (moving) {
        // Falls behind rather than trying to catch up after a hiccup.
        m_owed = std::min(m_owed + seconds * m_settings.get<int>("speed"), 5.0);
        int ticks = 0;
        for (; m_owed >= 1; m_owed -= 1, ++ticks)
            m_world->step();
        if (ticks) {
            m_audio.listen(m_world->noise, m_world->width(), ticks);
            int largest = 0;
            for (const auto &blast : m_world->noise.booms)
                largest = std::max(largest, blast.radius);
            if (largest > 5)
                emit boom(largest);
            m_world->noise.clear();
            m_settle = 70;
        }
    } else {
        m_audio.hush();
        --m_settle;
    }
    refreshStatus();
    if (!moving && m_strokes.isEmpty() && m_settle <= 0) {
        m_clock.stop();
        refreshStatus(true);
    }
    emit frame();
}

void Game::setPaused(bool paused) {
    if (paused == m_paused)
        return;
    m_paused = paused;
    m_audio.play(paused ? "pause" : "resume");
    wakeUp();
    emit pausedChanged();
}

void Game::step() {
    setPaused(true);
    m_world->step();
    m_audio.listen(m_world->noise, m_world->width(), 1);
    m_world->noise.clear();
    wakeUp();
}

// ---- size ----

void Game::setViewSize(QSizeF size) {
    if (size.isEmpty() || size == m_viewSize)
        return;
    const bool first = m_viewSize.isEmpty();
    m_viewSize = size;
    if (first)
        fit();
    else
        m_resize.start();
}

// Matches the grid to the window without ever losing a cell: when what is
// there no longer fits at the chosen pixel size, the pixels get smaller.
void Game::fit() {
    if (m_viewSize.isEmpty())
        return;
    const double pixel = std::clamp(m_settings.get<int>("pixelSize"), 2, 20);
    double width = std::max(8.0, m_viewSize.width() / pixel), height = std::max(8.0, m_viewSize.height() / pixel);
    int half = 0, rows = 0;
    m_world->extent(&half, &rows);
    const double scale = std::max({1.0, 2.0 * half / width, rows / height});
    m_world->resize(int(std::ceil(width * scale - 0.01)), int(std::ceil(height * scale - 0.01)));
    wakeUp();
}

void Game::adopted() {
    applyRules();
    fit();
    m_strokes.clear();
    refreshStatus(true);
    wakeUp();
}

// ---- drawing ----

void Game::strokeStart(int pointer, QPoint at, Qt::MouseButton button, bool line) {
    m_owed = std::max(m_owed, 0.0);
    const ElementTable &table = Assets::elements();
    const std::string tool = table[m_brush.element].key;
    if (button == Qt::MiddleButton || (tool == "pick" && button == Qt::LeftButton)) {
        if (m_world->inside(at.x(), at.y()))
            if (const Id id = m_world->cell(at.x(), at.y()).id)
                setElement(QString::fromStdString(table[id].key));
        return;
    }
    if (tool == "info" && button == Qt::LeftButton) {
        if (m_world->inside(at.x(), at.y()))
            if (const Id id = m_world->cell(at.x(), at.y()).id)
                emit lookedUp(QString::fromStdString(table[id].key));
        return;
    }
    if (m_strokes.isEmpty())
        remember(); // fingers that join in are part of the same step
    Stroke stroke;
    stroke.start = stroke.last = at;
    stroke.element = button == Qt::RightButton ? table.find("erase") : m_brush.element;
    stroke.line = line && table[stroke.element].phase != Phase::Tool;
    if (!stroke.line)
        dab(stroke, at, true);
    m_strokes.insert(pointer, stroke);
    placeSound(stroke.element, at);
    wakeUp();
}

void Game::strokeMove(int pointer, QPoint at) {
    const auto it = m_strokes.find(pointer);
    if (it == m_strokes.end() || it->last == at)
        return;
    if (!it->line) {
        if (Assets::elements()[it->element].key == "drag")
            dragBy(it->last, at);
        else
            dab(*it, at, false);
        placeSound(it->element, at);
    }
    it->last = at;
    wakeUp();
}

void Game::strokeEnd(int pointer) {
    const auto it = m_strokes.find(pointer);
    if (it == m_strokes.end())
        return;
    if (it->line) {
        Brush brush = m_brush;
        brush.element = it->element;
        brush.line(*m_world, it->start.x(), it->start.y(), it->last.x(), it->last.y(), true);
        placeSound(it->element, it->last);
    }
    m_strokes.erase(it);
    wakeUp();
    refreshStatus(true);
}

void Game::dab(Stroke &stroke, QPoint to, bool first) {
    Brush brush = m_brush;
    brush.element = stroke.element;
    brush.line(*m_world, stroke.last.x(), stroke.last.y(), to.x(), to.y(), first);
}

// Carries what is under the brush along, one cell at a time, by trading
// places with whatever is in the way.
void Game::dragBy(QPoint from, QPoint to) {
    const int size = m_brush.size;
    while (from != to) {
        const int dx = to.x() > from.x() ? 1 : to.x() < from.x() ? -1 : 0, dy = to.y() > from.y() ? 1 : to.y() < from.y() ? -1 : 0;
        const int x0 = from.x() - (size - 1) / 2, y0 = from.y() - (size - 1) / 2;
        for (int row = 0; row < size; ++row)
            for (int column = 0; column < size; ++column) {
                // Leading edge first, so nothing is carried twice.
                const int x = dx > 0 ? x0 + size - 1 - column : x0 + column, y = dy > 0 ? y0 + size - 1 - row : y0 + row;
                if (!m_world->inside(x, y) || !m_world->inside(x + dx, y + dy) || !m_world->cell(x, y).id)
                    continue;
                if (Assets::elements()[m_world->cell(x + dx, y + dy).id].hardness < 1)
                    m_world->swapCells(x, y, x + dx, y + dy);
            }
        from += QPoint(dx, dy);
    }
}

// Each element has its own note, from a scale where any two sound fine
// together, so scribbling with several makes a small tune.
void Game::placeSound(Id element, QPoint at) {
    if (m_sinceSound.elapsed() < 85)
        return;
    m_sinceSound.start();
    const Element &e = Assets::elements()[element];
    static const char *const phases[] = {"erase", "solid", "powder", "liquid", "gas", "energy", "tap"};
    QString name = phases[int(e.phase)];
    if (e.key == "erase") name = "erase";
    else if (e.category == "machines") name = "machine";
    else if (e.category == "life" && e.lifeMax == 0 && e.phase == Phase::Powder) name = "creature";
    static const int scale[] = {0, 2, 4, 7, 9, 12, 14, 16};
    const float pitch = std::exp2(float(scale[element % 8]) / 12.0f - 0.4f);
    m_audio.play(name, 0.2f + 0.6f * float(at.x()) / float(m_world->width()), pitch, 0.8f);
}

// ---- undo ----

void Game::remember() {
    m_undo.push_back({m_world->width(), m_world->height(), m_world->cells()});
    size_t bytes = 0, keep = 0;
    for (auto it = m_undo.rbegin(); it != m_undo.rend() && keep < kUndoSteps; ++it, ++keep)
        if ((bytes += it->cells.size() * sizeof(Cell)) > kUndoBytes && keep)
            break;
    while (m_undo.size() > keep)
        m_undo.pop_front();
    m_redo.clear();
    emit historyChanged();
}

void Game::restore(std::deque<Snapshot> &from, std::deque<Snapshot> &to) {
    if (from.empty())
        return;
    to.push_back({m_world->width(), m_world->height(), m_world->cells()});
    Snapshot &back = from.back();
    m_world->setCells(back.width, back.height, std::move(back.cells));
    from.pop_back();
    fit();
    refreshStatus(true);
    emit historyChanged();
}

void Game::undo() {
    if (canUndo())
        m_audio.play("undo");
    restore(m_undo, m_redo);
}

void Game::redo() {
    if (canRedo())
        m_audio.play("redo");
    restore(m_redo, m_undo);
}

void Game::clear() {
    remember();
    m_world->clear();
    m_audio.play("clear");
    adopted();
}

// ---- the pointer's belongings ----

void Game::setElement(const QString &key) {
    const Id id = Assets::elements().find(key.toStdString());
    if (!id || key == m_element)
        return;
    m_element = key;
    m_brush.element = id;
    static const int scale[] = {0, 2, 4, 7, 9, 12, 14, 16};
    m_audio.play("select", 0.5f, std::exp2(float(scale[id % 8]) / 12.0f));
    emit elementChanged();
    emit namesChanged();
}

QString Game::elementName() const { return displayName(Assets::elements()[m_brush.element]); }

void Game::setBrush(int size) {
    size = std::clamp(size, 1, 60);
    if (size == m_brush.size)
        return;
    m_brush.size = size;
    emit brushChanged();
}

void Game::setReplace(bool replace) {
    if (replace == m_brush.replace)
        return;
    m_brush.replace = replace;
    m_audio.play(replace ? "on" : "off");
    emit replaceChanged();
}

void Game::setIntense(bool intense) {
    if (intense == m_brush.intense)
        return;
    m_brush.intense = intense;
    emit intenseChanged();
}

void Game::setPaint(const QString &color) {
    m_paint = color;
    m_brush.color = toRgb565(QColor(color).rgb() & 0xffffff);
    emit paintChanged();
}

void Game::setView(int view) {
    view = std::clamp(view, 0, 3);
    if (view == int(m_view))
        return;
    m_view = View(view);
    m_audio.play("tap");
    wakeUp();
    emit viewChanged();
}

void Game::setBackdrop(const QColor &color) {
    if (color == m_backdrop)
        return;
    m_backdrop = color;
    wakeUp();
}

Look Game::look() const {
    Look look;
    look.view = m_view;
    look.background = m_backdrop;
    look.ambient = float(m_settings.get<double>("ambient"));
    look.lighting = m_settings.get<bool>("lighting");
    look.haze = m_settings.get<bool>("haze");
    look.crt = m_settings.get<bool>("crt");
    return look;
}

// ---- status ----

QString Game::temperature(float celsius) const {
    const QString units = m_settings.get<QString>("units");
    const double value = units == "F" ? celsius * 1.8 + 32 : units == "K" ? celsius + 273.15 : celsius;
    return QLocale().toString(value, 'f', 0) + (units == "K" ? " K" : " °" + units);
}

void Game::hoverAt(QPoint at) {
    m_hoverAt = at;
    refreshStatus(!m_clock.isActive());
}

void Game::hoverLeft() {
    m_hoverAt = {-1, -1};
    refreshStatus(true);
}

void Game::refreshStatus(bool now) {
    if (!now && m_sinceStatus.elapsed() < 120)
        return;
    m_sinceStatus.start();
    const int pixels = m_world->count();
    QString hover;
    if (m_world->inside(m_hoverAt.x(), m_hoverAt.y())) {
        const Cell &c = m_world->cell(m_hoverAt.x(), m_hoverAt.y());
        if (c.id)
            hover = displayName(Assets::elements()[c.id]) + "  " + temperature(c.temp);
    }
    if (pixels == m_pixels && hover == m_hover)
        return;
    m_pixels = pixels;
    m_hover = hover;
    emit statusChanged();
}

// ---- words ----

QString Game::displayName(const Element &e) {
    const QString name = QCoreApplication::translate("Element", e.name.c_str());
    if (e.form == "molten") return tr("%1 (molten)").arg(name);
    if (e.form == "frozen") return tr("%1 (frozen)").arg(name);
    if (e.form == "vapor") return tr("%1 (vapor)").arg(name);
    return name;
}

void Game::retranslate() {
    refreshStatus(true);
    emit namesChanged();
    emit statusChanged();
}

QVariantMap Game::entry(const Element &e) const {
    // Dark words on a light element and the other way round.
    const uint32_t c = e.colors[e.colors.size() / 2];
    const double light = 0.299 * double(c >> 16 & 255) + 0.587 * double(c >> 8 & 255) + 0.114 * double(c & 255);
    return {{"key", QString::fromStdString(e.key)}, {"name", displayName(e)}, {"color", QColor::fromRgb(c)}, {"bright", light > 172}};
}

QVariantList Game::tools() const { return elementsIn("tools"); }

QVariantList Game::elementsIn(const QString &category) const {
    QVariantList list;
    for (const Element &e : Assets::elements().all())
        if (listed(e) && e.category == category.toStdString())
            list << entry(e);
    return list;
}

QVariantList Game::categories() const {
    const QHash<QString, QString> names{
        {"land", tr("Land")}, {"liquids", tr("Liquids")}, {"life", tr("Life")}, {"powders", tr("Powders")}, {"solids", tr("Solids")},
        {"energy", tr("Energy")}, {"weapons", tr("Weapons")}, {"gases", tr("Gases")}, {"food", tr("Food")},
        {"machines", tr("Machines")}, {"special", tr("Special")}};
    QVariantList list;
    for (const char *key : kCategories)
        list << QVariantMap{{"key", key}, {"name", names.value(key)}};
    // The user's own files may add categories of their own.
    QSet<QString> seen{"tools", "states"};
    for (const Element &e : Assets::elements().all())
        if (const QString key = QString::fromStdString(e.category); listed(e) && !names.contains(key) && !seen.contains(key)) {
            seen << key;
            list << QVariantMap{{"key", key}, {"name", key}};
        }
    return list;
}

QVariantList Game::search(const QString &text) const {
    // In the user's language or in English, with or without the accents.
    const auto plain = [](const QString &s) {
        QString out;
        for (const QChar c : s.normalized(QString::NormalizationForm_D))
            if (c.category() != QChar::Mark_NonSpacing)
                out += c.toLower();
        return out;
    };
    const QString wanted = plain(text.trimmed());
    QList<std::pair<int, QVariantMap>> found;
    for (const Element &e : Assets::elements().all()) {
        if (e.phase == Phase::Empty || e.hidden)
            continue;
        const QString name = plain(displayName(e)), english = plain(QString::fromStdString(e.name));
        const int rank = name.startsWith(wanted) ? 0 : english.startsWith(wanted) ? 1 : name.contains(wanted) ? 2 : english.contains(wanted) ? 3 : -1;
        if (rank >= 0)
            found.append({rank * 2 + e.generated, entry(e)});
    }
    std::stable_sort(found.begin(), found.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    QVariantList list;
    for (const auto &[rank, item] : found)
        list << item;
    return list;
}

QVariantMap Game::describe(const QString &key) const {
    const ElementTable &table = Assets::elements();
    const Id id = table.find(key.toStdString());
    if (!id)
        return {};
    const Element &e = table[id];
    const auto name = [&](Id other) { return other == kEmpty ? tr("nothing") : displayName(table[other]); };
    QStringList facts;
    switch (e.phase) {
    case Phase::Solid: facts << tr("Solid, stays where you put it"); break;
    case Phase::Powder: facts << tr("Powder, falls and piles up"); break;
    case Phase::Liquid: facts << (e.viscosity > 0.6f ? tr("Thick liquid, flows slowly") : tr("Liquid, flows")); break;
    case Phase::Gas: facts << (e.density < 1.2f ? tr("Gas, rises") : tr("Gas, sinks")); break;
    case Phase::Energy: facts << tr("Energy, doesn't last"); break;
    default: break;
    }
    if (std::isfinite(e.hotAt)) facts << tr("Above %1 turns into: %2").arg(temperature(e.hotAt), name(e.hotTo));
    if (std::isfinite(e.coldAt)) facts << tr("Below %1 turns into: %2").arg(temperature(e.coldAt), name(e.coldTo));
    if (e.burn > 0) facts << (e.burnTo ? tr("Burns and leaves: %1").arg(name(e.burnTo)) : tr("Burns"));
    if (e.boom) facts << tr("Explodes");
    if (e.conducts > 0) facts << tr("Conducts electricity");
    if (e.breakTo != kSame) facts << tr("Breaks into: %1").arg(name(e.breakTo));
    if (e.glow > 0) facts << tr("Gives off light");
    if (e.hardness >= 1) facts << tr("Can't be destroyed");

    // Reactions with a whole group are one line in the table but dozens here;
    // keep to a list someone might read.
    QStringList reactions;
    for (size_t i = 1; i < table.all().size(); ++i)
        for (const Reaction &r : table.all()[i].reactions) {
            if ((Id(i) != id && r.other != id) || r.chance <= 0 || table.all()[i].generated || table[r.other].generated)
                continue;
            QStringList to;
            const Id first = r.selfTo == kSame ? Id(i) : r.selfTo, second = r.otherTo == kSame ? r.other : r.otherTo;
            for (const Id product : {first, second})
                if (product != kEmpty)
                    to << displayName(table[product]);
            reactions << displayName(table.all()[i]) + " + " + displayName(table[r.other]) + " → " + (to.isEmpty() ? tr("nothing") : to.join(" + "));
        }
    reactions.removeDuplicates();
    const qsizetype more = reactions.size() - 40;
    if (more > 0) {
        reactions = reactions.first(40);
        reactions << tr("and %Ln more", "", int(more));
    }
    QVariantMap map = entry(e);
    map["facts"] = facts;
    map["reactions"] = reactions;
    return map;
}

QString Game::iconFont() const { return Assets::fontFamily(); }

QVariantMap Game::icons() const {
    QVariantMap map;
    for (auto it = Assets::font().icons().begin(); it != Assets::font().icons().end(); ++it)
        map[it.key()] = QString::fromUcs4(&it.value(), 1);
    return map;
}

QStringList Game::problems() const {
    QStringList list;
    for (const auto &problem : Assets::elements().errors())
        list << QString::fromStdString(problem);
    return list;
}

// ---- saves ----

QImage Game::picture(int scale) {
    if (!m_headless)
        m_headless = std::make_unique<HeadlessRenderer>();
    // A painter of its own, since the canvas is still owed the dirty chunks.
    const std::vector<uint8_t> dirty = m_world->dirtyChunks();
    CellPainter painter;
    painter.update(*m_world, View::Normal);
    m_world->markDirty(dirty);
    Look plain = look();
    plain.view = View::Normal;
    return m_headless->draw(painter, true, plain, QSize(m_world->width(), m_world->height()) * scale, 200);
}

bool Game::save(const QString &name) {
    QString file = name.trimmed();
    for (QChar &c : file)
        if (c == '/' || c == '\\' || c == '\0')
            c = '-';
    while (file.startsWith('.'))
        file.remove(0, 1);
    if (file.isEmpty())
        file = QLocale().toString(QDateTime::currentDateTime(), "yyyy-MM-dd HH-mm-ss");
    QString error;
    if (!QDir().mkpath(m_data + "/saves") || !SaveFile::write(*m_world, picture(4), m_data + "/saves/" + file + ".png", &error)) {
        m_audio.play("wrong");
        emit said(tr("Couldn't save: %1").arg(error));
        return false;
    }
    m_audio.play("save");
    emit savesChanged();
    emit said(tr("Saved as %1").arg(file));
    return true;
}

bool Game::load(const QString &path) {
    const QString file = path.startsWith("file:") ? QUrl(path).toLocalFile() : path;
    QString error;
    // Read into a spare world first, so a bad file costs nothing.
    World loaded(Assets::elements(), 8, 8);
    if (!SaveFile::read(loaded, file, &error)) {
        m_audio.play("wrong");
        emit said(error);
        return false;
    }
    remember();
    m_world->setCells(loaded.width(), loaded.height(), loaded.cells());
    m_audio.play("open");
    adopted();
    return true;
}

// To the trash, where it can be fetched back from.
void Game::removeSave(const QString &path) {
    if (QFileInfo(path).absolutePath() != QFileInfo(m_data + "/saves").absoluteFilePath())
        return;
    if (!QFile::moveToTrash(path))
        emit said(tr("Couldn't move it to the trash."));
    m_audio.play("erase");
    emit savesChanged();
}

QVariantList Game::saves() const {
    QVariantList list;
    for (const QFileInfo &file : QDir(m_data + "/saves").entryInfoList({"*.png"}, QDir::Files, QDir::Time))
        list << QVariantMap{{"name", file.completeBaseName()}, {"path", file.absoluteFilePath()},
                            {"image", QUrl::fromLocalFile(file.absoluteFilePath()).toString() + "?" + QString::number(file.lastModified().toMSecsSinceEpoch())}};
    return list;
}

QVariantList Game::scenes() const {
    const QHash<QString, QString> names{{"title", tr("Title")}, {"volcano", tr("Volcano")}, {"aquarium", tr("Aquarium")}, {"garden", tr("Garden")},
        {"night-city", tr("Night city")}, {"storm", tr("Storm")}, {"fireworks", tr("Fireworks")}, {"foundry", tr("Foundry")}};
    QVariantList list;
    for (const QString &key : Assets::scenes())
        list << QVariantMap{{"key", key}, {"name", names.value(key, key)}};
    return list;
}

bool Game::openScene(const QString &name) {
    bool found = false;
    const QString text = Assets::scene(name, &found);
    Script script(Assets::elements());
    if (!m_viewSize.isEmpty())
        script.setAspect(m_viewSize.width() / m_viewSize.height());
    script.letters = [](const std::string &letters) { return Assets::font().write(QString::fromStdString(letters)); };
    if (!found || !script.run(text.toStdString(), name.toStdString())) {
        emit said(script.errors().empty() ? tr("There is no scene called %1.").arg(name) : QString::fromStdString(script.errors().front()));
        return false;
    }
    remember();
    m_world->setCells(script.world().width(), script.world().height(), script.world().cells());
    m_audio.play(name == "title" ? "hello" : "open");
    adopted();
    return true;
}

QString Game::capture() {
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation) + "/Omasandbox";
    const QString file = folder + "/" + QDateTime::currentDateTime().toString("yyyy-MM-dd_HH-mm-ss") + ".png";
    QString error;
    if (!QDir().mkpath(folder) || !SaveFile::write(*m_world, picture(6), file, &error)) {
        m_audio.play("wrong");
        emit said(tr("Couldn't save: %1").arg(error));
        return {};
    }
    m_audio.play("shutter");
    emit said(tr("Picture saved to %1").arg(QString(file).replace(QDir::homePath(), "~")));
    return file;
}
