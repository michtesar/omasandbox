#include "renderer.h"

#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl3.h>

#include <QFile>

#include <algorithm>
#include <cmath>

// The handful of OpenGL calls it takes, looked up by name so the same code
// runs under Qt Quick and on its own.
#define GL_CALLS(X) \
    X(void, ActiveTexture, (GLenum)) X(void, AttachShader, (GLuint, GLuint)) X(void, BindFramebuffer, (GLenum, GLuint)) \
    X(void, BindTexture, (GLenum, GLuint)) X(void, BindVertexArray, (GLuint)) X(GLenum, CheckFramebufferStatus, (GLenum)) \
    X(void, CompileShader, (GLuint)) X(GLuint, CreateProgram, ()) X(GLuint, CreateShader, (GLenum)) \
    X(void, DeleteFramebuffers, (GLsizei, const GLuint *)) X(void, DeleteProgram, (GLuint)) X(void, DeleteShader, (GLuint)) \
    X(void, DeleteTextures, (GLsizei, const GLuint *)) X(void, DeleteVertexArrays, (GLsizei, const GLuint *)) \
    X(void, Disable, (GLenum)) X(void, DrawArrays, (GLenum, GLint, GLsizei)) \
    X(void, FramebufferTexture2D, (GLenum, GLenum, GLenum, GLuint, GLint)) X(void, GenFramebuffers, (GLsizei, GLuint *)) \
    X(void, GenTextures, (GLsizei, GLuint *)) X(void, GenVertexArrays, (GLsizei, GLuint *)) \
    X(void, GetIntegerv, (GLenum, GLint *)) X(void, GetProgramiv, (GLuint, GLenum, GLint *)) \
    X(void, GetShaderInfoLog, (GLuint, GLsizei, GLsizei *, GLchar *)) X(void, GetShaderiv, (GLuint, GLenum, GLint *)) \
    X(const GLubyte *, GetString, (GLenum)) X(GLint, GetUniformLocation, (GLuint, const GLchar *)) X(void, LinkProgram, (GLuint)) \
    X(void, PixelStorei, (GLenum, GLint)) X(void, ReadPixels, (GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void *)) \
    X(void, ShaderSource, (GLuint, GLsizei, const GLchar *const *, const GLint *)) \
    X(void, TexImage2D, (GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void *)) \
    X(void, TexParameteri, (GLenum, GLenum, GLint)) \
    X(void, TexSubImage2D, (GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void *)) \
    X(void, Uniform1f, (GLint, GLfloat)) X(void, Uniform1i, (GLint, GLint)) X(void, Uniform2f, (GLint, GLfloat, GLfloat)) \
    X(void, Uniform3f, (GLint, GLfloat, GLfloat, GLfloat)) X(void, UseProgram, (GLuint)) \
    X(void, Viewport, (GLint, GLint, GLsizei, GLsizei)) X(void, ClearColor, (GLfloat, GLfloat, GLfloat, GLfloat)) \
    X(void, Clear, (GLbitfield)) X(void, ColorMask, (GLboolean, GLboolean, GLboolean, GLboolean))

struct Renderer::Gl {
#define X(result, name, arguments) result(*name) arguments = nullptr;
    GL_CALLS(X)
#undef X

    struct Target {
        GLuint texture = 0, framebuffer = 0;
        QSize size;
    };
    GLuint light = 0, composite = 0, vao = 0, cells = 0, glow = 0;
    QSize grid;
    Target near[2], far[2], out;
    int turn = 0;

    GLuint program(const QString &fragment, const QByteArray &version, QString *error) {
        const auto compile = [&](GLenum kind, const QString &path) -> GLuint {
            QFile file(path);
            if (!file.open(QIODevice::ReadOnly)) {
                *error = "missing shader " + path;
                return 0;
            }
            const QByteArray source = version + file.readAll();
            const char *text = source.constData();
            const GLuint shader = CreateShader(kind);
            ShaderSource(shader, 1, &text, nullptr);
            CompileShader(shader);
            GLint ok = 0;
            GetShaderiv(shader, GL_COMPILE_STATUS, &ok);
            if (!ok) {
                char log[2048] = {};
                GetShaderInfoLog(shader, sizeof log, nullptr, log);
                *error = path + ": " + QString::fromUtf8(log);
            }
            return shader;
        };
        const GLuint vertex = compile(GL_VERTEX_SHADER, ":/shaders/screen.vert");
        const GLuint pixel = compile(GL_FRAGMENT_SHADER, fragment);
        const GLuint id = CreateProgram();
        AttachShader(id, vertex);
        AttachShader(id, pixel);
        LinkProgram(id);
        DeleteShader(vertex);
        DeleteShader(pixel);
        GLint ok = 0;
        GetProgramiv(id, GL_LINK_STATUS, &ok);
        if (!ok && error->isEmpty())
            *error = "couldn't link " + fragment;
        return id;
    }

    GLuint texture(GLint filter) {
        GLuint id = 0;
        GenTextures(1, &id);
        BindTexture(GL_TEXTURE_2D, id);
        TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
        TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
        TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        return id;
    }

    void prepare(Target &target, QSize size, GLint format, GLenum type) {
        if (target.size == size)
            return;
        drop(target);
        target.size = size;
        target.texture = texture(GL_LINEAR);
        TexImage2D(GL_TEXTURE_2D, 0, format, size.width(), size.height(), 0, GL_RGBA, type, nullptr);
        GenFramebuffers(1, &target.framebuffer);
        BindFramebuffer(GL_FRAMEBUFFER, target.framebuffer);
        FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, target.texture, 0);
        ClearColor(0, 0, 0, 0);
        Clear(GL_COLOR_BUFFER_BIT);
    }

    void drop(Target &target) {
        if (target.texture)
            DeleteTextures(1, &target.texture);
        if (target.framebuffer)
            DeleteFramebuffers(1, &target.framebuffer);
        target = Target();
    }

    void bind(GLuint program, const char *name, int unit, GLuint texture) {
        ActiveTexture(GLenum(GL_TEXTURE0 + unit));
        BindTexture(GL_TEXTURE_2D, texture);
        Uniform1i(GetUniformLocation(program, name), unit);
    }
};

Renderer::Renderer(Resolver resolve) : gl(new Gl) {
#define X(result, name, arguments) \
    gl->name = reinterpret_cast<result(*) arguments>(resolve("gl" #name)); \
    if (!gl->name) { m_error = "OpenGL has no gl" #name; return; }
    GL_CALLS(X)
#undef X
    const QByteArray version = reinterpret_cast<const char *>(gl->GetString(GL_VERSION));
    const QByteArray header = version.contains("OpenGL ES")
        ? "#version 300 es\nprecision highp float;\nprecision highp int;\n" : "#version 330 core\n";
    gl->light = gl->program(":/shaders/light.frag", header, &m_error);
    gl->composite = gl->program(":/shaders/composite.frag", header, &m_error);
    gl->GenVertexArrays(1, &gl->vao);
    m_valid = m_error.isEmpty();
}

Renderer::~Renderer() = default;

// Separate from the destructor, because it needs the context current and the
// destructor may run after that is gone.
void Renderer::release() {
    if (!m_valid)
        return;
    for (auto *target : {&gl->near[0], &gl->near[1], &gl->far[0], &gl->far[1], &gl->out})
        gl->drop(*target);
    gl->DeleteTextures(1, &gl->cells);
    gl->DeleteTextures(1, &gl->glow);
    gl->DeleteProgram(gl->light);
    gl->DeleteProgram(gl->composite);
    gl->DeleteVertexArrays(1, &gl->vao);
    m_valid = false;
}

unsigned Renderer::draw(const CellPainter &cells, bool changed, const Look &look, QSize size, int steps, float time) {
    if (!m_valid || size.isEmpty() || !cells.width())
        return 0;
    // Qt Quick expects to find these as it left them.
    GLint framebuffer = 0, vao = 0, viewport[4] = {};
    gl->GetIntegerv(GL_FRAMEBUFFER_BINDING, &framebuffer);
    gl->GetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao);
    gl->GetIntegerv(GL_VIEWPORT, viewport);
    for (const GLenum state : {GL_BLEND, GL_DEPTH_TEST, GL_SCISSOR_TEST, GL_CULL_FACE, GL_STENCIL_TEST})
        gl->Disable(state);
    gl->ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    gl->BindVertexArray(gl->vao);
    gl->ActiveTexture(GL_TEXTURE0);
    gl->PixelStorei(GL_UNPACK_ALIGNMENT, 4);

    const QSize grid(cells.width(), cells.height());
    if (gl->grid != grid) {
        gl->grid = grid;
        for (auto *id : {&gl->cells, &gl->glow}) {
            if (*id)
                gl->DeleteTextures(1, id);
            *id = gl->texture(id == &gl->cells ? GL_NEAREST : GL_LINEAR);
            gl->TexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, grid.width(), grid.height(), 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        }
        changed = true;
    }
    if (changed) {
        gl->BindTexture(GL_TEXTURE_2D, gl->cells);
        gl->TexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, grid.width(), grid.height(), GL_RGBA, GL_UNSIGNED_BYTE, cells.cells().data());
        gl->BindTexture(GL_TEXTURE_2D, gl->glow);
        gl->TexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, grid.width(), grid.height(), GL_RGBA, GL_UNSIGNED_BYTE, cells.glow().data());
    }

    // Two layers: one a texel per cell for edges and short glow, one a
    // quarter of that, where the same steps reach four times as far.
    const QSize farSize(std::max(1, grid.width() / 4), std::max(1, grid.height() / 4));
    for (int i = 0; i < 2; ++i) {
        gl->prepare(gl->near[i], grid, GL_RGBA16F, GL_HALF_FLOAT);
        gl->prepare(gl->far[i], farSize, GL_RGBA16F, GL_HALF_FLOAT);
    }
    if (look.lighting && look.view != View::Plain) {
        gl->UseProgram(gl->light);
        const auto uniform = [&](const char *name) { return gl->GetUniformLocation(gl->light, name); };
        for (int step = 0; step < steps; ++step) {
            const int from = gl->turn, to = 1 - gl->turn;
            for (auto *layer : {gl->near, gl->far}) {
                const QSize at = layer[0].size;
                gl->BindFramebuffer(GL_FRAMEBUFFER, layer[to].framebuffer);
                gl->Viewport(0, 0, at.width(), at.height());
                gl->bind(gl->light, "light", 0, layer[from].texture);
                gl->bind(gl->light, "cells", 1, gl->cells);
                gl->bind(gl->light, "glow", 2, gl->glow);
                gl->Uniform2f(uniform("texel"), 1.0f / float(at.width()), 1.0f / float(at.height()));
                gl->Uniform1f(uniform("keep"), layer == gl->far ? 0.985f : 0.93f);
                gl->Uniform1f(uniform("follow"), layer == gl->far ? 0.35f : 0.45f);
                gl->DrawArrays(GL_TRIANGLES, 0, 3);
            }
            gl->turn = to;
        }
    }

    gl->prepare(gl->out, size, GL_RGBA8, GL_UNSIGNED_BYTE);
    gl->BindFramebuffer(GL_FRAMEBUFFER, gl->out.framebuffer);
    gl->Viewport(0, 0, size.width(), size.height());
    gl->UseProgram(gl->composite);
    const auto uniform = [&](const char *name) { return gl->GetUniformLocation(gl->composite, name); };
    gl->bind(gl->composite, "cells", 0, gl->cells);
    gl->bind(gl->composite, "glow", 1, gl->glow);
    gl->bind(gl->composite, "nearLight", 2, gl->near[gl->turn].texture);
    gl->bind(gl->composite, "farLight", 3, gl->far[gl->turn].texture);
    gl->Uniform2f(uniform("grid"), float(grid.width()), float(grid.height()));
    gl->Uniform2f(uniform("screen"), float(size.width()), float(size.height()));
    gl->Uniform3f(uniform("background"), look.background.redF(), look.background.greenF(), look.background.blueF());
    const bool data = look.view == View::Heat || look.view == View::Charge;
    gl->Uniform1f(uniform("ambient"), data ? 1.0f : look.ambient);
    gl->Uniform1f(uniform("lighting"), look.lighting && look.view != View::Plain && !data ? 1.0f : 0.0f);
    gl->Uniform1f(uniform("haze"), look.haze ? 1.0f : 0.0f);
    gl->Uniform1f(uniform("crt"), look.crt && look.view != View::Plain ? 1.0f : 0.0f);
    gl->Uniform1f(uniform("time"), std::fmod(time, 1000.0f));
    gl->DrawArrays(GL_TRIANGLES, 0, 3);

    gl->ActiveTexture(GL_TEXTURE0);
    gl->BindTexture(GL_TEXTURE_2D, 0);
    gl->UseProgram(0);
    gl->BindVertexArray(GLuint(vao));
    gl->BindFramebuffer(GL_FRAMEBUFFER, GLuint(framebuffer));
    gl->Viewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    return gl->out.texture;
}

QImage Renderer::read(QSize size) {
    QImage image(size, QImage::Format_RGBA8888);
    gl->BindFramebuffer(GL_FRAMEBUFFER, gl->out.framebuffer);
    gl->PixelStorei(GL_PACK_ALIGNMENT, 4);
    gl->ReadPixels(0, 0, size.width(), size.height(), GL_RGBA, GL_UNSIGNED_BYTE, image.bits());
    return image.convertToFormat(QImage::Format_RGB32);
}

HeadlessRenderer::HeadlessRenderer() {
    const auto platform = reinterpret_cast<PFNEGLGETPLATFORMDISPLAYEXTPROC>(eglGetProcAddress("eglGetPlatformDisplayEXT"));
    EGLDisplay display = platform ? platform(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, nullptr)
                                  : eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (display == EGL_NO_DISPLAY || !eglInitialize(display, nullptr, nullptr)) {
        m_error = "no EGL display without a window";
        return;
    }
    eglBindAPI(EGL_OPENGL_ES_API);
    const EGLint wanted[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT, EGL_SURFACE_TYPE, 0, EGL_NONE};
    EGLConfig config = nullptr;
    EGLint found = 0;
    eglChooseConfig(display, wanted, &config, 1, &found);
    const EGLint version[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    EGLContext context = eglCreateContext(display, found ? config : nullptr, EGL_NO_CONTEXT, version);
    if (context == EGL_NO_CONTEXT || !eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, context)) {
        m_error = "no OpenGL ES 3 context";
        return;
    }
    m_display = display;
    m_context = context;
    m_renderer.reset(new Renderer(eglGetProcAddress));
    m_error = m_renderer->error();
}

HeadlessRenderer::~HeadlessRenderer() {
    if (!m_context)
        return;
    eglMakeCurrent(m_display, EGL_NO_SURFACE, EGL_NO_SURFACE, m_context);
    m_renderer->release();
    m_renderer.reset();
    eglMakeCurrent(m_display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    eglDestroyContext(m_display, m_context);
}

QImage HeadlessRenderer::draw(const CellPainter &cells, bool changed, const Look &look, QSize size, int steps, float time) {
    // Another context may be current here, Qt Quick's own when it draws on this
    // thread, and it doesn't check whether somebody swapped it.
    const EGLDisplay display = eglGetCurrentDisplay();
    const EGLContext context = eglGetCurrentContext();
    const EGLSurface drawing = eglGetCurrentSurface(EGL_DRAW), reading = eglGetCurrentSurface(EGL_READ);
    if (!valid() || !eglMakeCurrent(m_display, EGL_NO_SURFACE, EGL_NO_SURFACE, m_context))
        return cells.plain(look.background).scaled(size);
    m_renderer->draw(cells, changed, look, size, steps, time);
    const QImage image = m_renderer->read(size);
    if (context != EGL_NO_CONTEXT)
        eglMakeCurrent(display, drawing, reading, context);
    else
        eglMakeCurrent(m_display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    return image;
}
