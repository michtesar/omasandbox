#pragma once

#include <QColor>
#include <QImage>
#include <QSize>

#include <memory>
#include <vector>

#include "world.h"

enum class View { Normal, Heat, Plain, Charge };

struct Look {
    View view = View::Normal;
    QColor background{"#0b0b10"};
    float ambient = 0.85f;
    bool lighting = true;
    bool haze = false;
    bool crt = false;
};

// The world as two small pictures, a pixel a cell, that the shaders draw
// from. Only chunks that changed are painted again.
class CellPainter {
public:
    // Returns whether anything changed since the last call.
    bool update(World &world, View view);

    int width() const { return m_w; }
    int height() const { return m_h; }
    const std::vector<uint32_t> &cells() const { return m_cells; } // RGBA, alpha is opacity
    const std::vector<uint32_t> &glow() const { return m_glow; }   // RGB given off, A the kind of cell
    // Just the cells on the background, for when there is no GPU to ask.
    QImage plain(const QColor &background) const;

private:
    int m_w = 0, m_h = 0;
    View m_view = View::Normal;
    std::vector<uint32_t> m_cells, m_glow;
};

// Draws with whatever OpenGL 3.3 or ES 3 context is current. The app calls it
// from Qt Quick's render thread, the command line from a context of its own.
class Renderer {
public:
    using Resolver = void (*(*)(const char *))();
    explicit Renderer(Resolver resolve);
    ~Renderer();

    bool valid() const { return m_valid; }
    QString error() const { return m_error; }
    // Uploads the cells and draws the picture into a texture of that size,
    // spreading the light `steps` times. Returns the texture.
    unsigned draw(const CellPainter &cells, bool changed, const Look &look, QSize size, int steps, float time);
    QImage read(QSize size);
    void release();

private:
    struct Gl;
    std::unique_ptr<Gl> gl;
    bool m_valid = false;
    QString m_error;
};

// A renderer with no window: a surfaceless EGL context, on the GPU when there
// is one and in software when there isn't.
class HeadlessRenderer {
public:
    HeadlessRenderer();
    ~HeadlessRenderer();
    bool valid() const { return m_renderer && m_renderer->valid(); }
    QString error() const { return m_error; }
    QImage draw(const CellPainter &cells, bool changed, const Look &look, QSize size, int steps, float time = 0);

private:
    void *m_display = nullptr, *m_context = nullptr;
    std::unique_ptr<Renderer> m_renderer;
    QString m_error;
};
