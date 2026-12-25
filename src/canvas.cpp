#include "canvas.h"

#include <QCursor>
#include <QOpenGLContext>
#include <QQuickOpenGLUtils>
#include <QQuickWindow>
#include <QRunnable>
#include <QSGImageNode>
#include <QSGRendererInterface>
#include <QtQuick/qsgtexture_platform.h>

#include <cmath>

Canvas::Canvas(QQuickItem *parent) : QQuickItem(parent) {
    setFlag(ItemHasContents);
    setAcceptedMouseButtons(Qt::LeftButton | Qt::RightButton | Qt::MiddleButton);
    setAcceptHoverEvents(true);
    setAcceptTouchEvents(true);
    setCursor(Qt::BlankCursor);
}

Canvas::~Canvas() = default;

void Canvas::setGame(Game *game) {
    if (m_game == game)
        return;
    m_game = game;
    if (m_game) {
        connect(m_game, &Game::frame, this, &QQuickItem::update);
        connect(m_game, &Game::brushChanged, this, &Canvas::pointerChanged);
        m_game->setViewSize(size());
    }
    emit gameChanged();
}

void Canvas::geometryChange(const QRectF &now, const QRectF &before) {
    QQuickItem::geometryChange(now, before);
    if (m_game && now.size() != before.size())
        m_game->setViewSize(now.size());
    update();
}

QPoint Canvas::cellAt(QPointF at) const {
    if (!m_game || width() <= 0 || height() <= 0)
        return {-1, -1};
    return {int(std::floor(at.x() * m_game->world().width() / width())), int(std::floor(at.y() * m_game->world().height() / height()))};
}

QRectF Canvas::brushRect() const {
    if (!m_game || width() <= 0)
        return {};
    const QPoint cell = cellAt(m_pointer);
    const double w = width() / m_game->world().width(), h = height() / m_game->world().height();
    const int size = m_game->brush(), back = (size - 1) / 2;
    return {(cell.x() - back) * w, (cell.y() - back) * h, size * w, size * h};
}

void Canvas::point(QPointF at) {
    m_pointer = at;
    m_hovering = true;
    if (m_game)
        m_game->hoverAt(cellAt(at));
    emit pointerChanged();
}

void Canvas::mousePressEvent(QMouseEvent *event) {
    if (!m_game)
        return;
    forceActiveFocus();
    m_lining = event->button() == Qt::LeftButton && event->modifiers() & Qt::ShiftModifier;
    m_lineStart = event->position();
    if (event->modifiers() & Qt::ShiftModifier && !m_game->intense()) {
        m_game->setIntense(true); // only for as long as this stroke
        m_borrowed = true;
    }
    m_game->strokeStart(-1, cellAt(event->position()), event->button(), m_lining);
    point(event->position());
}

void Canvas::mouseMoveEvent(QMouseEvent *event) {
    if (m_game)
        m_game->strokeMove(-1, cellAt(event->position()));
    point(event->position());
}

void Canvas::mouseReleaseEvent(QMouseEvent *) { endMouse(); }

void Canvas::mouseUngrabEvent() { endMouse(); }

void Canvas::endMouse() {
    if (m_game) {
        m_game->strokeEnd(-1);
        if (std::exchange(m_borrowed, false))
            m_game->setIntense(false);
    }
    m_lining = false;
    emit pointerChanged();
}

void Canvas::hoverMoveEvent(QHoverEvent *event) { point(event->position()); }

void Canvas::hoverLeaveEvent(QHoverEvent *) {
    m_hovering = false;
    if (m_game)
        m_game->hoverLeft();
    emit pointerChanged();
}

void Canvas::wheelEvent(QWheelEvent *event) {
    if (!m_game)
        return;
    // A touchpad sends many small turns; a notch of a wheel is 120.
    m_wheel += event->angleDelta().y();
    const int turns = int(m_wheel / 60);
    m_wheel -= turns * 60;
    if (turns)
        m_game->setBrush(m_game->brush() + turns);
    event->accept();
}

void Canvas::touchEvent(QTouchEvent *event) {
    if (!m_game)
        return;
    event->accept();
    if (event->type() == QEvent::TouchCancel) {
        endTouches();
        return;
    }
    for (const QEventPoint &finger : event->points()) {
        const QPoint cell = cellAt(finger.position());
        switch (finger.state()) {
        case QEventPoint::Pressed:
            m_game->strokeStart(finger.id(), cell, Qt::LeftButton, false);
            m_touches << finger.id();
            m_game->hoverAt(cell);
            break;
        case QEventPoint::Updated:
            m_game->strokeMove(finger.id(), cell);
            m_game->hoverAt(cell);
            break;
        case QEventPoint::Released:
            m_game->strokeEnd(finger.id());
            m_touches.removeAll(finger.id());
            break;
        default: break;
        }
    }
    // A finger covers the brush, so there is no outline to show under it.
    m_hovering = false;
    emit pointerChanged();
}

void Canvas::touchUngrabEvent() { endTouches(); }

void Canvas::endTouches() {
    for (const int id : std::exchange(m_touches, {}))
        if (m_game)
            m_game->strokeEnd(id);
}

QSGNode *Canvas::updatePaintNode(QSGNode *old, UpdatePaintNodeData *) {
    auto *node = static_cast<QSGImageNode *>(old);
    const QSize pixels = (size() * window()->effectiveDevicePixelRatio()).toSize();
    if (!m_game || pixels.isEmpty()) {
        delete node;
        m_texture = 0;
        return nullptr;
    }
    const bool changed = m_painter.update(m_game->world(), View(m_game->view()));
    const Look look = m_game->look();
    m_time += 1.0f / 60;

    const bool gl = window()->rendererInterface()->graphicsApi() == QSGRendererInterface::OpenGL && !m_failed;
    if (!node) {
        node = window()->createImageNode();
        node->setOwnsTexture(true);
        node->setFiltering(QSGTexture::Nearest);
        m_texture = 0;
    }
    if (gl) {
        if (!m_renderer) {
            m_renderer = std::make_unique<Renderer>(+[](const char *name) { return QOpenGLContext::currentContext()->getProcAddress(name); });
            if (!m_renderer->valid()) {
                qWarning("Drawing without the GPU: %s", qPrintable(m_renderer->error()));
                m_failed = true;
            }
        }
        if (m_renderer->valid()) {
            const unsigned texture = m_renderer->draw(m_painter, changed, look, pixels, 4, m_time);
            QQuickOpenGLUtils::resetOpenGLState();
            // The renderer reuses its texture, so usually it is the same one.
            if (texture != m_texture || !node->texture() || node->texture()->textureSize() != pixels) {
                node->setTexture(QNativeInterface::QSGOpenGLTexture::fromNative(texture, window(), pixels));
                m_texture = texture;
            }
        }
    }
    if (!gl || !m_renderer->valid()) {
        // Offscreen, for tests and screenshots, or a machine without OpenGL.
        // Few frames are drawn, so the light settles in one go.
        if (!m_headless)
            m_headless = std::make_unique<HeadlessRenderer>();
        node->setTexture(window()->createTextureFromImage(m_headless->draw(m_painter, changed, look, pixels, 60, m_time)));
    }
    node->setRect(boundingRect());
    node->markDirty(QSGNode::DirtyMaterial);
    return node;
}

// The GL objects belong to the render thread's context, so they go there.
void Canvas::releaseResources() {
    if (!m_renderer || !window())
        return;
    struct Cleanup : QRunnable {
        std::unique_ptr<Renderer> renderer;
        void run() override { renderer->release(); }
    };
    auto *cleanup = new Cleanup;
    cleanup->renderer = std::move(m_renderer);
    window()->scheduleRenderJob(cleanup, QQuickWindow::BeforeSynchronizingStage);
}
