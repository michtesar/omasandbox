#include <algorithm>
#include <cmath>

#include "brush.h"
#include "renderer.h"

namespace {

uint32_t pack(float r, float g, float b, float a) {
    const auto byte = [](float v) { return uint32_t(std::clamp(v, 0.0f, 255.0f)); };
    return byte(r) | byte(g) << 8 | byte(b) << 16 | byte(a) << 24;
}

struct Rgb {
    float r, g, b;
    explicit Rgb(uint32_t c) : r(float(c >> 16 & 255)), g(float(c >> 8 & 255)), b(float(c & 255)) {}
    Rgb(float r, float g, float b) : r(r), g(g), b(b) {}
    Rgb mix(const Rgb &o, float t) const { return {r + (o.r - r) * t, g + (o.g - g) * t, b + (o.b - b) * t}; }
    Rgb operator*(float k) const { return {r * k, g * k, b * k}; }
};

// The colour hot things give off: dull red at 500 degrees, through orange,
// to white.
Rgb incandescence(float temp) {
    const float t = std::clamp((temp - 500) / 1500, 0.0f, 1.0f);
    return {255 * std::min(1.0f, 0.35f + t * 2.2f), 255 * std::clamp(t * 1.25f - 0.02f, 0.0f, 0.95f),
            255 * std::clamp(t * 1.5f - 0.7f, 0.0f, 0.85f)};
}

Rgb heatColor(float temp) {
    static const std::pair<float, Rgb> stops[] = {
        {-270, Rgb(0xb8f0ff)}, {-60, Rgb(0x3a7aff)}, {0, Rgb(0x2a3ab8)}, {20, Rgb(0x2a1a5a)}, {60, Rgb(0x7a1a7a)},
        {150, Rgb(0xd82a4a)}, {500, Rgb(0xff7a1a)}, {1200, Rgb(0xffd84a)}, {4000, Rgb(0xffffff)}};
    for (size_t i = 1; i < std::size(stops); ++i)
        if (temp < stops[i].first)
            return stops[i - 1].second.mix(stops[i].second, std::clamp((temp - stops[i - 1].first) / (stops[i].first - stops[i - 1].first), 0.0f, 1.0f));
    return Rgb(0xffffff);
}

} // namespace

bool CellPainter::update(World &world, View view) {
    const bool all = world.width() != m_w || world.height() != m_h || view != m_view;
    if (all) {
        m_w = world.width();
        m_h = world.height();
        m_view = view;
        m_cells.assign(size_t(m_w * m_h), 0);
        m_glow.assign(size_t(m_w * m_h), 0);
    }
    bool changed = all;
    const ElementTable &table = world.table();
    for (int cy = 0; cy < world.chunkRows(); ++cy)
        for (int cx = 0; cx < world.chunkColumns(); ++cx) {
            if (!all && !world.dirtyChunks()[size_t(cy * world.chunkColumns() + cx)])
                continue;
            changed = true;
            const int x1 = std::min(m_w, (cx + 1) * World::kChunk), y1 = std::min(m_h, (cy + 1) * World::kChunk);
            for (int y = cy * World::kChunk; y < y1; ++y)
                for (int x = cx * World::kChunk; x < x1; ++x) {
                    const size_t i = size_t(y * m_w + x);
                    const Cell &c = world.cell(x, y);
                    if (!c.id) {
                        m_cells[i] = m_glow[i] = 0;
                        continue;
                    }
                    const Element &e = table[c.id];
                    const size_t colors = e.colors.size();
                    float kind = e.phase == Phase::Gas || e.phase == Phase::Energy ? 0.25f : e.phase == Phase::Liquid ? 0.5f : 1.0f;
                    if (view == View::Heat) {
                        const Rgb h = heatColor(c.temp);
                        m_cells[i] = pack(h.r, h.g, h.b, 255);
                        m_glow[i] = pack(0, 0, 0, kind * 255);
                        continue;
                    }

                    size_t pick = size_t(c.shade) * colors >> 8;
                    if (e.pattern == Pattern::Age && e.lifeMax > 0)
                        pick = std::min(colors - 1, size_t(std::max<int>(0, c.life)) * colors / size_t(e.lifeMax + 1));
                    Rgb color = c.paint > 3 ? Rgb(fromRgb565(c.paint)) : Rgb(e.colors[pick]);
                    // A little grain within each colour, less in what flows.
                    const float grain = (float(c.shade * 37 & 63) / 63 - 0.5f) * (e.phase == Phase::Liquid ? 0.03f : 0.08f);
                    if (e.pattern != Pattern::Age)
                        color = color * (1 + grain);
                    float opacity = e.opacity;
                    if (e.phase == Phase::Gas && e.lifeMax && c.life < 60 && c.life >= 0 && e.act == Act::None)
                        opacity *= 0.25f + 0.75f * float(c.life) / 60; // thins out before it goes
                    if (e.act == Act::Sponge)
                        color = color.mix(Rgb(0x6a7a4a), std::min(1.0f, float(c.life) / e.argN) * 0.6f);
                    if (e.tags & table.tag("clear") && e.phase == Phase::Solid)
                        opacity = 0.62f;
                    if (e.tags & table.tag("clear") && e.phase == Phase::Liquid)
                        opacity = 0.88f;

                    Rgb given(0u);
                    const bool lamp = e.act == Act::Lamp || ((e.act == Act::Gate || e.act == Act::Heat) && e.conducts > 0);
                    if (e.glow > 0 && (!lamp || c.flags & Lit)) {
                        const Rgb source = e.glowColor ? Rgb(e.glowColor) : color;
                        const float strength = std::sqrt(std::min(1.0f, e.glow / 3));
                        given = source * strength;
                        if (lamp)
                            color = color.mix(source, 0.85f);
                    }
                    if (e.phase != Phase::Energy && e.phase != Phase::Gas && c.temp > 520) {
                        const Rgb hot = incandescence(c.temp);
                        const float t = std::clamp((c.temp - 520) / 900, 0.0f, 1.0f);
                        color = color.mix(hot, t * 0.6f);
                        const Rgb shine = hot * (0.25f + 0.45f * t);
                        given = {std::max(given.r, shine.r), std::max(given.g, shine.g), std::max(given.b, shine.b)};
                    }
                    if (c.flags & Burning) {
                        // Steady embers; the flames above do the dancing.
                        color = color.mix(Rgb(c.shade & 64 ? 0xff8a2a : 0xc83a10), 0.55f);
                        given = {std::max(given.r, 170.0f), std::max(given.g, 70.0f), std::max(given.b, 16.0f)};
                    }
                    if (c.charge) {
                        const float t = float(c.charge) / kChargeHead * (view == View::Charge ? 1.0f : 0.5f);
                        color = color.mix(Rgb(0xfff27a), t);
                        given = {std::max(given.r, 120 * t), std::max(given.g, 130 * t), std::max(given.b, 90 * t)};
                    }
                    if (view == View::Charge && !c.charge) {
                        const float grey = (color.r + color.g + color.b) / 3 * 0.35f;
                        color = Rgb(grey, grey, grey * 1.15f).mix(Rgb(0x3a7aff), e.conducts * 0.45f);
                        given = Rgb(0u);
                    }
                    if (kind == 1.0f && opacity < 1)
                        kind = 0.75f;
                    m_cells[i] = pack(color.r, color.g, color.b, opacity * 255);
                    m_glow[i] = pack(given.r, given.g, given.b, kind * 255);
                }
        }
    world.clearDirty();
    return changed;
}

QImage CellPainter::plain(const QColor &background) const {
    QImage image(m_w, m_h, QImage::Format_RGB32);
    const Rgb back{uint32_t(background.rgb() & 0xffffff)};
    for (int y = 0; y < m_h; ++y) {
        auto *line = reinterpret_cast<QRgb *>(image.scanLine(y));
        for (int x = 0; x < m_w; ++x) {
            const uint32_t c = m_cells[size_t(y * m_w + x)];
            const Rgb out = back.mix(Rgb(float(c & 255), float(c >> 8 & 255), float(c >> 16 & 255)), float(c >> 24) / 255);
            line[x] = qRgb(int(out.r), int(out.g), int(out.b));
        }
    }
    return image;
}
