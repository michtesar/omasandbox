#pragma once

#include <QQuickItem>

#include <atomic>
#include <memory>

#include "game.h"

// The sandbox on screen, and everything the mouse, the wheel and any number of
// fingers do to it.
class Canvas : public QQuickItem {
    Q_OBJECT
    Q_PROPERTY(Game *game READ game WRITE setGame NOTIFY gameChanged)
    Q_PROPERTY(QRectF brushRect READ brushRect NOTIFY pointerChanged)
    Q_PROPERTY(bool hovering READ hovering NOTIFY pointerChanged)
    Q_PROPERTY(bool lining READ lining NOTIFY pointerChanged)
    Q_PROPERTY(QPointF lineStart READ lineStart NOTIFY pointerChanged)

public:
    explicit Canvas(QQuickItem *parent = nullptr);
    ~Canvas() override;

    Game *game() const { return m_game; }
    void setGame(Game *game);
    QRectF brushRect() const;
    bool hovering() const { return m_hovering; }
    bool lining() const { return m_lining; }
    QPointF lineStart() const { return m_lineStart; }

signals:
    void gameChanged();
    void pointerChanged();

protected:
    QSGNode *updatePaintNode(QSGNode *node, UpdatePaintNodeData *) override;
    void geometryChange(const QRectF &now, const QRectF &before) override;
    void releaseResources() override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseUngrabEvent() override;
    void hoverMoveEvent(QHoverEvent *event) override;
    void hoverLeaveEvent(QHoverEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void touchEvent(QTouchEvent *event) override;
    void touchUngrabEvent() override;

private:
    QPoint cellAt(QPointF at) const;
    void point(QPointF at);
    void endTouches();
    void endMouse();

    Game *m_game = nullptr;
    QPointF m_pointer, m_lineStart;
    bool m_hovering = false, m_lining = false, m_borrowed = false;
    double m_wheel = 0;
    QList<int> m_touches;

    // Only touched while the scene graph syncs or draws.
    CellPainter m_painter;
    std::unique_ptr<Renderer> m_renderer;
    std::unique_ptr<HeadlessRenderer> m_headless;
    unsigned m_texture = 0;
    float m_time = 0;
    bool m_failed = false;
};
