#pragma once

#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QPointF>
#include <QSizeF>
#include <QTimer>
#include <QVariantList>

#include <deque>
#include <memory>

#include "audio.h"
#include "brush.h"
#include "renderer.h"
#include "settings.h"
#include "world.h"

// The sandbox as the window sees it: the world and its clock, what the
// pointer is holding, undo, saves, and the words for everything.
class Game : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool paused READ paused WRITE setPaused NOTIFY pausedChanged)
    Q_PROPERTY(QString element READ element WRITE setElement NOTIFY elementChanged)
    Q_PROPERTY(QString elementName READ elementName NOTIFY namesChanged)
    Q_PROPERTY(int brush READ brush WRITE setBrush NOTIFY brushChanged)
    Q_PROPERTY(bool replace READ replace WRITE setReplace NOTIFY replaceChanged)
    Q_PROPERTY(bool intense READ intense WRITE setIntense NOTIFY intenseChanged)
    Q_PROPERTY(QString paint READ paint WRITE setPaint NOTIFY paintChanged)
    Q_PROPERTY(int view READ view WRITE setView NOTIFY viewChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY historyChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY historyChanged)
    Q_PROPERTY(int pixels READ pixels NOTIFY statusChanged)
    Q_PROPERTY(QString hover READ hover NOTIFY statusChanged)
    Q_PROPERTY(QVariantList tools READ tools NOTIFY namesChanged)
    Q_PROPERTY(QVariantList categories READ categories NOTIFY namesChanged)
    Q_PROPERTY(QVariantList saves READ saves NOTIFY savesChanged)
    Q_PROPERTY(QVariantList scenes READ scenes NOTIFY namesChanged)
    Q_PROPERTY(QString iconFont READ iconFont CONSTANT)
    Q_PROPERTY(QVariantMap icons READ icons CONSTANT)
    Q_PROPERTY(QStringList problems READ problems CONSTANT)

public:
    explicit Game(Settings &settings, const QString &dataDirectory = {}, QObject *parent = nullptr);
    ~Game() override;

    World &world() { return *m_world; }
    Settings &settings() { return m_settings; }

    bool paused() const { return m_paused; }
    void setPaused(bool paused);
    QString element() const { return m_element; }
    void setElement(const QString &key);
    QString elementName() const;
    int brush() const { return m_brush.size; }
    void setBrush(int size);
    bool replace() const { return m_brush.replace; }
    void setReplace(bool replace);
    bool intense() const { return m_brush.intense; }
    void setIntense(bool intense);
    QString paint() const { return m_paint; }
    void setPaint(const QString &color);
    int view() const { return int(m_view); }
    void setView(int view);
    bool canUndo() const { return !m_undo.empty(); }
    bool canRedo() const { return !m_redo.empty(); }
    int pixels() const { return m_pixels; }
    QString hover() const { return m_hover; }
    QVariantList tools() const;
    QVariantList categories() const;
    QVariantList saves() const;
    QVariantList scenes() const;
    QString iconFont() const;
    QVariantMap icons() const;
    QStringList problems() const;

    Q_INVOKABLE QVariantList elementsIn(const QString &category) const;
    Q_INVOKABLE QVariantList search(const QString &text) const;
    Q_INVOKABLE QVariantMap describe(const QString &key) const;
    // `units` is only there so a binding notices when they change.
    Q_INVOKABLE QString degrees(double celsius, const QString &units) const { Q_UNUSED(units) return temperature(float(celsius)); }
    Q_INVOKABLE void step();
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();
    Q_INVOKABLE void clear();
    Q_INVOKABLE bool save(const QString &name);
    Q_INVOKABLE bool load(const QString &path);
    Q_INVOKABLE void removeSave(const QString &path);
    Q_INVOKABLE bool openScene(const QString &name);
    Q_INVOKABLE QString capture();
    Q_INVOKABLE void sound(const QString &name) { m_audio.play(name); }

    // The canvas calls these. Places are cells, and may be outside the world.
    void setViewSize(QSizeF size);
    void strokeStart(int pointer, QPoint at, Qt::MouseButton button, bool line);
    void strokeMove(int pointer, QPoint at);
    void strokeEnd(int pointer);
    void hoverAt(QPoint at);
    void hoverLeft();

    // Opens what was here last time, or the title.
    void begin();
    // Nothing moves for this long, or until something is drawn.
    void hold(double seconds);
    Q_INVOKABLE void keep(); // so begin() can, next time
    static QString displayName(const Element &e);
    Look look() const;
    Q_INVOKABLE void setBackdrop(const QColor &color);

signals:
    void pausedChanged();
    void elementChanged();
    void namesChanged();
    void brushChanged();
    void replaceChanged();
    void intenseChanged();
    void paintChanged();
    void viewChanged();
    void historyChanged();
    void statusChanged();
    void savesChanged();
    void frame();                        // there is something new to draw
    void lookedUp(const QString &key);   // the info tool touched something
    void boom(int radius);
    void said(const QString &message);   // a short word for the user

public slots:
    void retranslate();

private:
    struct Snapshot {
        int width, height;
        std::vector<Cell> cells;
    };
    struct Stroke {
        QPoint start, last;
        Id element = kEmpty;
        bool line = false;
    };

    void tick();
    void wakeUp(int settle = 70);
    void remember();
    void restore(std::deque<Snapshot> &from, std::deque<Snapshot> &to);
    void applyRules();
    void fit();
    void adopted(); // a different world was just put in place
    void dab(Stroke &stroke, QPoint to, bool first);
    void dragBy(QPoint from, QPoint to);
    void placeSound(Id element, QPoint at);
    void refreshStatus(bool now = false);
    QString temperature(float celsius) const;
    QImage picture(int scale);
    QVariantMap entry(const Element &e) const;

    Settings &m_settings;
    QString m_data;
    std::unique_ptr<World> m_world;
    Audio m_audio;
    std::unique_ptr<HeadlessRenderer> m_headless;
    Brush m_brush;
    QString m_paint = "#f25a5a";
    QString m_element = "sand";
    View m_view = View::Normal;
    QColor m_backdrop{"#0b0b10"};
    bool m_paused = false;
    QTimer m_clock, m_resize;
    QElapsedTimer m_elapsed, m_sinceStatus, m_sinceSound;
    double m_owed = 0;
    int m_settle = 0, m_pixels = 0;
    QString m_hover;
    QPoint m_hoverAt{-1, -1};
    QSizeF m_viewSize;
    QHash<int, Stroke> m_strokes;
    std::deque<Snapshot> m_undo, m_redo;
};
