#include "brush.h"

#include <algorithm>
#include <cstdlib>

uint16_t toRgb565(uint32_t rgb) {
    const uint16_t color = uint16_t((rgb >> 8 & 0xf800) | (rgb >> 5 & 0x07e0) | (rgb >> 3 & 0x001f));
    return color ? color : 0x0020; // 0 means unpainted, so black is almost black
}

uint32_t fromRgb565(uint16_t color) {
    const uint32_t r = color >> 11 & 31, g = color >> 5 & 63, b = color & 31;
    return (r * 255 / 31) << 16 | (g * 255 / 63) << 8 | (b * 255 / 31);
}

namespace {

// How much of the brush an element fills. Loose things look better as a
// sprinkle, and one tap should be one frog.
float density(const Element &e) {
    if (e.tags == 0 && e.boom == 0 && e.act == Act::None)
        return e.phase == Phase::Gas || e.phase == Phase::Energy ? 0.35f : 1;
    if (e.phase == Phase::Gas || e.phase == Phase::Energy)
        return 0.35f;
    return 1;
}

bool single(const Element &e) {
    switch (e.act) {
    case Act::Walk: case Act::Hop: case Act::Fly: case Act::Swim: case Act::Crawl: case Act::Body: case Act::Head:
    case Act::Tree: case Act::Tornado: case Act::Quake: case Act::Wave: case Act::Bolt: case Act::Rocket:
    case Act::Hole: case Act::Snake: case Act::Balloon:
        return true;
    default:
        return e.boom >= 5 && e.phase == Phase::Powder;
    }
}

} // namespace

void Brush::dab(World &world, int cx, int cy, bool first) const {
    const Element &e = world.table()[element];
    const int x0 = cx - (size - 1) / 2, y0 = cy - (size - 1) / 2;
    Rng &rng = world.rng();

    if (e.phase != Phase::Tool && element != kEmpty && single(e)) {
        if (first && (replace || !world.inside(cx, cy) || !world.cell(cx, cy).id))
            world.put(cx, cy, element);
        return;
    }
    const float fill = density(e);
    for (int y = y0; y < y0 + size; ++y)
        for (int x = x0; x < x0 + size; ++x) {
            if (!world.inside(x, y))
                continue;
            const Cell &c = world.cell(x, y);
            if (element == kEmpty || e.key == "erase") {
                if (c.id)
                    world.put(x, y, kEmpty);
            } else if (e.phase != Phase::Tool) {
                if ((!c.id || (replace && c.id != element)) && rng.chance(fill))
                    world.put(x, y, element);
            } else if (e.key == "heat") {
                world.setTemp(x, y, c.temp + (intense ? 60 : 8) * (0.5f + rng.unit()));
                if (c.temp > 350)
                    world.ignite(x, y);
            } else if (e.key == "cool") {
                world.setTemp(x, y, c.temp - (intense ? 60 : 8) * (0.5f + rng.unit()));
            } else if (e.key == "shock") {
                world.charge(x, y);
                if (intense && c.id && rng.chance(0.03f))
                    world.ignite(x, y);
            } else if (e.key == "smash") {
                if (c.id && rng.chance((intense ? 0.9f : 0.25f) * (1 - world.table()[c.id].hardness)))
                    world.smash(x, y);
            } else if (e.key == "paint") {
                world.setPaint(x, y, color);
            } else if (e.key == "mix") {
                const int ox = rng.between(x0, x0 + size - 1), oy = rng.between(y0, y0 + size - 1);
                if (!world.inside(ox, oy) || !rng.chance(0.4f))
                    continue;
                const auto loose = [&](const Cell &cell) {
                    const Phase phase = world.table()[cell.id].phase;
                    return phase == Phase::Powder || phase == Phase::Liquid || (intense && cell.id && world.table()[cell.id].hardness < 1);
                };
                if (loose(c) && loose(world.cell(ox, oy)))
                    world.swapCells(x, y, ox, oy);
            }
        }
}

void Brush::line(World &world, int x0, int y0, int x1, int y1, bool first) const {
    // A dab every cell would be the brush's area over and over; every third
    // of its width leaves no gaps.
    const int distance = std::max(std::abs(x1 - x0), std::abs(y1 - y0));
    const int spacing = std::max(1, size / 3), steps = std::max(1, (distance + spacing - 1) / spacing);
    const bool wind = world.table()[element].key == "wind";
    // Mid-stroke, the last call already dabbed where this one starts.
    for (int s = first || !distance ? 0 : 1; s <= steps; ++s)
        dab(world, x0 + (x1 - x0) * s / steps, y0 + (y1 - y0) * s / steps, first && s == 0);
    if (wind && distance) {
        const int reach = size + 4, vx = std::clamp(x1 - x0, -8, 8), vy = std::clamp(y1 - y0, -8, 8);
        for (int y = y1 - reach / 2; y <= y1 + reach / 2; ++y)
            for (int x = x1 - reach / 2; x <= x1 + reach / 2; ++x)
                if (world.rng().chance(intense ? 0.9f : 0.4f))
                    world.push(x, y, vx, vy);
    }
}
