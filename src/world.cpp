#include "world.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "behaviour.h"

namespace {
constexpr int kDx[4] = {0, 1, 0, -1};
constexpr int kDy[4] = {-1, 0, 1, 0};
// How far a liquid looks for somewhere lower. Far enough that pools end up
// flat, short enough that a still pool costs nothing.
constexpr int kReach = 40;
constexpr float kIgnition = 420;

// Air reaches even what passes heat on slowly, such as magma, so it crusts
// over. Only what doesn't pass heat at all keeps it.
float airShare(float heatFlow) { return heatFlow <= 0 ? 0 : std::clamp(heatFlow * 2.5f, 0.5f, 1.0f); }
}

World::World(const ElementTable &table, int width, int height, uint32_t seed) : m_table(&table) {
    m_rng.state = seed ? seed : 1;
    m_fire = table.find("fire");
    m_smoke = table.find("smoke");
    m_steam = table.find("steam");
    m_wet = table.tag("wet");
    m_soil = table.tag("soil");
    m_clear = table.tag("clear");
    m_shiny = table.tag("shiny");
    m_machine = table.tag("machine");
    m_magnetic = table.tag("magnetic");
    m_plant = table.tag("plant");
    setCells(width, height, {});
}

void World::setCells(int width, int height, std::vector<Cell> cells) {
    m_w = std::max(8, width);
    m_h = std::max(8, height);
    m_cw = (m_w + kChunk - 1) / kChunk;
    m_ch = (m_h + kChunk - 1) / kChunk;
    m_cells = std::move(cells);
    Cell air;
    air.temp = airTemp;
    m_cells.resize(size_t(m_w * m_h), air);
    m_active.assign(size_t(m_cw * m_ch), 0);
    m_next = m_active;
    m_dirty = m_active;
    m_fronts.clear();
    m_booms.clear();
    m_portals.clear();
    wakeAll();
}

void World::wakeAll() {
    std::fill(m_next.begin(), m_next.end(), uint8_t(1));
    std::fill(m_dirty.begin(), m_dirty.end(), uint8_t(1));
    m_awake = true;
}

void World::clear() { setCells(m_w, m_h, {}); }

void World::resize(int width, int height) {
    width = std::max(8, width);
    height = std::max(8, height);
    if (width == m_w && height == m_h)
        return;
    Cell air;
    air.temp = airTemp;
    std::vector<Cell> cells(size_t(width * height), air);
    const int left = (width - m_w) / 2, top = height - m_h;
    for (int y = 0; y < m_h; ++y)
        for (int x = 0; x < m_w; ++x)
            if (const int nx = x + left, ny = y + top; nx >= 0 && ny >= 0 && nx < width && ny < height)
                cells[size_t(ny * width + nx)] = cell(x, y);
    setCells(width, height, std::move(cells));
}

void World::extent(int *halfWidth, int *rows) const {
    *halfWidth = *rows = 0;
    for (int y = 0; y < m_h; ++y)
        for (int x = 0; x < m_w; ++x)
            if (cell(x, y).id) {
                *halfWidth = std::max(*halfWidth, std::abs(2 * x + 1 - m_w) / 2 + 1);
                *rows = std::max(*rows, m_h - y);
            }
}

int World::count() const {
    return int(std::count_if(m_cells.begin(), m_cells.end(), [](const Cell &c) { return c.id != kEmpty; }));
}

int World::count(Id id) const {
    return int(std::count_if(m_cells.begin(), m_cells.end(), [id](const Cell &c) { return c.id == id; }));
}

int World::index(int x, int y) const {
    if (inside(x, y))
        return y * m_w + x;
    if (edge == Edge::Loop)
        return ((y % m_h + m_h) % m_h) * m_w + (x % m_w + m_w) % m_w;
    return edge == Edge::Void ? -2 : -1;
}

void World::wakeAt(int x, int y) {
    // A change matters to the cells around it too, which may be in the
    // chunk next door.
    const int x0 = std::max(0, x - 1) / kChunk, x1 = std::min(m_w - 1, x + 1) / kChunk;
    const int y0 = std::max(0, y - 1) / kChunk, y1 = std::min(m_h - 1, y + 1) / kChunk;
    m_next[size_t(y0 * m_cw + x0)] = m_next[size_t(y0 * m_cw + x1)] = 1;
    m_next[size_t(y1 * m_cw + x0)] = m_next[size_t(y1 * m_cw + x1)] = 1;
    m_dirty[size_t(y / kChunk * m_cw + x / kChunk)] = 1;
    m_awake = true;
}

uint8_t World::shade(const Element &e, int x, int y, Rng &rng) {
    const uint8_t noise = uint8_t(rng.next() >> 24);
    switch (e.pattern) {
    case Pattern::Brick: {
        // Colours are bricks first and the mortar last.
        const int row = y / 3;
        if (y % 3 == 2 || (x + row % 2 * 3) % 6 == 5)
            return 255;
        return uint8_t(noise % (e.colors.size() > 1 ? 256 - 256 / e.colors.size() : 256));
    }
    case Pattern::Wood: return uint8_t(((x * 2654435761u >> 24) & 0xc0) + (noise & 0x3f));
    case Pattern::Bands: return uint8_t(((y + (x * 7 / 13 & 1)) * 40 & 0xe0) + (noise & 0x1f));
    case Pattern::Check: return (x / 2 + y / 2) & 1 ? 255 : 0;
    case Pattern::Dots: return (x + y * 2) % 5 == 0 ? 255 : noise / 2;
    case Pattern::Place: return uint8_t((x * 5 + y * 3) & 255);
    default: return noise;
    }
}

void World::set(int i, Id id, bool keepTemp) {
    Cell &c = m_cells[size_t(i)];
    const Element &e = (*m_table)[id];
    const bool wasEmpty = c.id == kEmpty;
    const float temp = c.temp;
    c = Cell();
    c.id = id;
    c.stamp = m_stamp;
    c.temp = id == kEmpty ? airTemp
        : std::isnan(e.temp) ? (keepTemp && !wasEmpty ? temp : airTemp)
        : keepTemp && !wasEmpty ? (e.phase == Phase::Energy ? std::max(temp, e.temp) : temp) : e.temp;
    if (id) {
        c.shade = shade(e, i % m_w, i / m_w, m_rng);
        if (e.lifeMax)
            c.life = int16_t(m_rng.between(e.lifeMin, e.lifeMax));
        if (m_rng.next() & 0x10000)
            c.flags = Left;
    }
    wake(i);
}

void World::swap(int a, int b) {
    std::swap(m_cells[size_t(a)], m_cells[size_t(b)]);
    m_cells[size_t(a)].stamp = m_cells[size_t(b)].stamp = m_stamp;
    wake(a);
    wake(b);
}

void World::put(int x, int y, Id id) {
    if (!inside(x, y) || (*m_table)[id].phase == Phase::Tool)
        return;
    set(y * m_w + x, id, false);
    const Element &e = (*m_table)[id];
    if (e.act == Act::Body && y > 0)
        set((y - 1) * m_w + x, e.arg, false);
}

void World::setTemp(int x, int y, float temp) {
    if (!inside(x, y) || !cell(x, y).id)
        return;
    m_cells[size_t(y * m_w + x)].temp = std::clamp(temp, -273.0f, 20000.0f);
    wakeAt(x, y);
}

void World::setPaint(int x, int y, uint16_t color) {
    if (!inside(x, y) || !cell(x, y).id)
        return;
    m_cells[size_t(y * m_w + x)].paint = color;
    wakeAt(x, y);
}

void World::charge(int x, int y) {
    if (inside(x, y))
        chargeAt(y * m_w + x);
}

void World::ignite(int x, int y) {
    if (inside(x, y))
        igniteAt(y * m_w + x);
}

void World::smash(int x, int y) {
    if (!inside(x, y) || !cell(x, y).id)
        return;
    const Element &e = (*m_table)[cell(x, y).id];
    if (e.boom)
        m_booms.push_back({x, y, e.boom, e.boomFill}), set(y * m_w + x, kEmpty, false);
    else if (e.breakTo != kSame)
        set(y * m_w + x, e.breakTo, true);
}

void World::swapCells(int ax, int ay, int bx, int by) {
    if (inside(ax, ay) && inside(bx, by))
        swap(ay * m_w + ax, by * m_w + bx);
}

void World::push(int x, int y, int vx, int vy) {
    if (!inside(x, y))
        return;
    Cell &c = m_cells[size_t(y * m_w + x)];
    const Phase phase = (*m_table)[c.id].phase;
    if (phase == Phase::Empty || phase == Phase::Solid)
        return;
    c.vx = int8_t(std::clamp(vx, -12, 12));
    c.vy = int8_t(std::clamp(vy, -12, 12));
    wakeAt(x, y);
}

// Whether something may take the place of what is at `to`, trading places.
bool World::canEnter(const Element &mover, int to, bool vertical) {
    const Cell &target = m_cells[size_t(to)];
    if (!target.id)
        return true;
    const Element &t = (*m_table)[target.id];
    // A liquid has had its turn by the time something above wants to sink into
    // it, so only the others are left alone once they have moved.
    if (t.phase == Phase::Solid || (target.stamp == m_stamp && t.phase != Phase::Liquid))
        return false;
    if (t.phase == Phase::Gas || t.phase == Phase::Energy) {
        if (mover.phase != Phase::Gas && mover.phase != Phase::Energy)
            return true;
        return target.id != kEmpty && vertical && mover.phase == Phase::Gas
            && std::abs(mover.density - t.density) > 0.05f && m_rng.chance(0.25f);
    }
    if (t.phase == Phase::Liquid) {
        if (mover.phase == Phase::Gas || mover.phase == Phase::Energy)
            return vertical && mover.phase == Phase::Gas && m_rng.chance(0.6f);
        if (&t == &mover || mover.density <= t.density || t.viscosity >= 1)
            return false;
        wake(to); // it will get there, even if not this time
        // The closer the densities and the thicker the liquid, the slower it sinks.
        const float ease = std::min(1.0f, (mover.density - t.density) / t.density + 0.15f);
        return m_rng.chance(ease * (1 - t.viscosity) * (vertical ? 0.7f : 0.25f));
    }
    return false;
}

bool World::tryMove(int from, int toX, int toY, bool vertical) {
    const int to = index(toX, toY);
    if (to == -2) {
        set(from, kEmpty, false);
        return true;
    }
    if (to < 0 || to == from || !canEnter((*m_table)[m_cells[size_t(from)].id], to, vertical))
        return false;
    swap(from, to);
    return true;
}

bool World::react(int i, int j) {
    Cell &a = m_cells[size_t(i)], &b = m_cells[size_t(j)];
    const float temp = std::max(a.temp, b.temp), low = std::min(a.temp, b.temp);
    for (const Reaction &r : (*m_table)[a.id].reactions) {
        if (r.other != b.id || temp < r.minTemp || low > r.maxTemp || (r.charged && !a.charge && !b.charge))
            continue;
        if (!m_rng.chance(r.chance)) {
            wake(i); // still touching, so it gets another go
            continue;
        }
        a.temp += r.heat;
        b.temp += r.heat;
        if (r.heat != 0)
            wake(j);
        noise.add(Noise::Fizz, i % m_w, 0.5f);
        if (r.otherTo != kSame)
            set(j, r.otherTo, true);
        if (r.selfTo != kSame) {
            set(i, r.selfTo, true);
            return true;
        }
        return false;
    }
    return false;
}

bool World::reactAround(int i, int x, int y) {
    const Element &e = (*m_table)[m_cells[size_t(i)].id];
    if (e.reactions.empty())
        return false;
    const int start = int(m_rng.next() >> 30);
    for (int k = 0; k < 4; ++k) {
        const int d = (start + k) & 3, j = index(x + kDx[d], y + kDy[d]);
        if (j >= 0 && e.reactsWith[m_cells[size_t(j)].id] && react(i, j))
            return true;
    }
    return false;
}

void World::igniteAt(int i) {
    Cell &c = m_cells[size_t(i)];
    const Element &e = (*m_table)[c.id];
    if (e.boom && e.triggers & OnFire) {
        m_booms.push_back({i % m_w, i / m_w, e.boom, e.boomFill});
        set(i, kEmpty, false);
        return;
    }
    if (e.burn <= 0 || c.flags & Burning)
        return;
    c.flags |= Burning;
    c.life = int16_t(std::max(1, e.burnTime * m_rng.between(60, 140) / 100));
    wake(i);
}

// Returns whether the cell burned up.
bool World::burnOn(int i, int x, int y) {
    Cell &c = m_cells[size_t(i)];
    const Element &e = (*m_table)[c.id];
    const Id flame = e.flame ? e.flame : m_fire;
    wake(i);
    noise.add(Noise::Fire, x, 0.5f);
    const float flameTemp = (*m_table)[flame].temp;
    c.temp += (flameTemp - c.temp) * 0.06f;
    // Mostly upwards, where flames go.
    const int d = m_rng.chance(0.4f) ? (gravity < 0 ? 2 : 0) : m_rng.below(4);
    if (const int j = index(x + kDx[d], y + kDy[d]); j >= 0) {
        const Cell &n = m_cells[size_t(j)];
        const Element &ne = (*m_table)[n.id];
        if (!n.id) {
            if (m_rng.chance(0.3f))
                set(j, flame, false);
        } else if (ne.tags & m_wet) {
            c.flags &= uint8_t(~Burning);
            c.temp = std::min(c.temp, 90.0f);
            if (e.lifeMax) c.life = int16_t(e.lifeMin);
            return false;
        } else if (m_rng.chance(ne.burn)) {
            igniteAt(j);
        }
    }
    if (--c.life > 0)
        return false;
    set(i, e.burnTo ? e.burnTo : m_rng.chance(0.4f) ? m_smoke : flame, true);
    return true;
}

void World::chargeAt(int i) {
    Cell &c = m_cells[size_t(i)];
    const Element &e = (*m_table)[c.id];
    if (!c.id || c.charge)
        return;
    if (e.boom && e.triggers & OnCharge) {
        m_booms.push_back({i % m_w, i / m_w, e.boom, e.boomFill});
        set(i, kEmpty, false);
        return;
    }
    if (e.zapTo != kSame && m_rng.chance(0.3f)) {
        set(i, e.zapTo, true);
        return;
    }
    if (e.conducts <= 0)
        return;
    c.charge = kChargeHead;
    if (e.act == Act::Lamp || e.act == Act::Heat || e.act == Act::Gate || e.act == Act::Clone || e.act == Act::Push) {
        c.flags |= Lit;
        c.life = e.act == Act::Clone ? c.life : 24;
    }
    m_fronts.push_back(i);
    wake(i);
}

void World::spreadCharge() {
    if (m_fronts.empty())
        return;
    // Three cells a tick: quick to the eye, slow enough to follow.
    for (int round = 0; round < 3 && !m_fronts.empty(); ++round) {
        std::vector<int> fronts;
        fronts.swap(m_fronts);
        for (const int i : fronts) {
            if (m_cells[size_t(i)].charge != kChargeHead)
                continue; // it moved away with its charge, or was destroyed
            const int x = i % m_w, y = i / m_w;
            m_cells[size_t(i)].charge = kChargeHead - 1;
            noise.add(Noise::Zap, x);
            for (int d = 0; d < 4; ++d)
                if (const int j = index(x + kDx[d], y + kDy[d]); j >= 0) {
                    const Element &n = (*m_table)[m_cells[size_t(j)].id];
                    if (!m_cells[size_t(j)].charge && (m_rng.chance(n.conducts) || n.triggers & OnCharge || n.zapTo != kSame))
                        chargeAt(j);
                }
        }
    }
}

void World::explode(int cx, int cy, int radius, Id fill, float power) {
    noise.booms.push_back({float(cx) / float(m_w), radius});
    // A firework bursts in one colour, so it is picked once here.
    if (const Element &e = (*m_table)[fill]; e.act == Act::Any && e.arg)
        fill = Id(e.arg + m_rng.below(int(e.argN)));
    const int r2 = radius * radius;
    for (int y = std::max(0, cy - radius); y <= std::min(m_h - 1, cy + radius); ++y)
        for (int x = std::max(0, cx - radius); x <= std::min(m_w - 1, cx + radius); ++x) {
            const int dx = x - cx, dy = y - cy, d2 = dx * dx + dy * dy;
            if (d2 > r2)
                continue;
            const float distance = std::sqrt(float(d2)), force = (1 - distance / float(radius + 1)) * power;
            const int i = y * m_w + x;
            Cell &c = m_cells[size_t(i)];
            const Element &e = (*m_table)[c.id];
            if (!c.id) {
                if (fill && m_rng.chance(force * 0.7f)) {
                    set(i, fill, false);
                    if ((*m_table)[fill].phase == Phase::Energy && distance >= 1) {
                        // The burst keeps going outwards.
                        const float speed = 1.5f + force * 4 * m_rng.unit();
                        c.vx = int8_t(std::lround(float(dx) / distance * speed));
                        c.vy = int8_t(std::lround(float(dy) / distance * speed));
                    }
                }
                continue;
            }
            if (e.boom && e.triggers) {
                // Next tick, so a pile goes up as a ripple.
                m_booms.push_back({x, y, e.boom, e.boomFill});
                set(i, kEmpty, false);
                continue;
            }
            if (e.hardness >= 1 || m_rng.unit() * (0.4f + force * 1.3f) < e.hardness) {
                c.temp += force * 250;
                wake(i);
                continue;
            }
            const bool loose = e.phase == Phase::Powder || e.phase == Phase::Liquid;
            if ((loose || e.breakTo != kSame) && m_rng.chance(0.85f - force * 0.4f)) {
                if (e.breakTo != kSame)
                    set(i, e.breakTo, true);
                const float away = distance < 1 ? 1 : distance;
                push(x, y, int(float(dx) / away * (2 + force * 7)) + m_rng.between(-1, 1),
                     int(float(dy) / away * (2 + force * 7)) - m_rng.between(1, 4));
            } else {
                set(i, m_rng.chance(0.75f) ? fill : m_smoke, false);
            }
        }
}

// Something thrown: goes where its speed takes it until it hits something.
bool World::fly(int i, int x, int y) {
    Cell c = m_cells[size_t(i)];
    const int steps = std::max(std::abs(c.vx), std::abs(c.vy));
    int at = i;
    for (int s = 1; s <= steps; ++s) {
        const int nx = x + c.vx * s / steps, ny = y + c.vy * s / steps, to = index(nx, ny);
        if (to == at)
            continue;
        if (to == -2) {
            set(at, kEmpty, false);
            return true;
        }
        const Phase phase = to < 0 ? Phase::Solid : (*m_table)[m_cells[size_t(to)].id].phase;
        if (phase != Phase::Empty && phase != Phase::Gas && phase != Phase::Energy) {
            m_cells[size_t(at)].vx = m_cells[size_t(at)].vy = 0;
            wake(at);
            return at != i;
        }
        swap(at, to);
        at = to;
    }
    Cell &now = m_cells[size_t(at)];
    if (m_rng.chance(0.4f))
        now.vy = int8_t(std::clamp(now.vy + gravity, -12, 12));
    if (now.vx && m_rng.chance(0.12f))
        now.vx = int8_t(now.vx - (now.vx > 0 ? 1 : -1));
    if (!now.vx && now.vy * gravity > 0)
        now.vy = 0; // ordinary falling takes it from here
    wake(at);
    return true;
}

bool World::fall(int i, int x, int y) {
    if (!gravity)
        return false;
    const Element &e = (*m_table)[m_cells[size_t(i)].id];
    if (tryMove(i, x, y + gravity, true))
        return true;
    if (e.viscosity > 0 && m_rng.chance(e.viscosity)) {
        // Thick, but not stuck: look again if there is somewhere to slide.
        for (const int side : {-1, 1})
            if (const int j = index(x + side, y + gravity); j >= 0 && !m_cells[size_t(j)].id && e.viscosity < 1) {
                wake(i);
                break;
            }
        return false;
    }
    const int first = m_rng.next() & 0x8000 ? 1 : -1;
    for (const int side : {first, -first}) {
        // Around a corner, never through one.
        const int beside = index(x + side, y);
        if (beside == -1 || (beside >= 0 && (*m_table)[m_cells[size_t(beside)].id].phase == Phase::Solid))
            continue;
        if (tryMove(i, x + side, y + gravity, false))
            return true;
    }
    return false;
}

void World::moveByPhase(int i, int x, int y) {
    Cell &c = m_cells[size_t(i)];
    const Element &e = (*m_table)[c.id];
    switch (e.phase) {
    case Phase::Powder:
        if (fall(i, x, y))
            noise.add(Noise::Sand, x);
        break;
    case Phase::Liquid: {
        if (e.viscosity > 0 && m_rng.chance(e.viscosity * 0.8f)) {
            const int below = index(x, y + gravity);
            const bool resting = below < 0 || m_cells[size_t(below)].id;
            if (!resting || !m_cells[size_t(std::max(0, index(x - 1, y)))].id || !m_cells[size_t(std::max(0, index(x + 1, y)))].id)
                wake(i);
            break;
        }
        if (fall(i, x, y)) {
            noise.add(Noise::Water, x);
            break;
        }
        if (!gravity)
            break;
        // Nowhere down: look along the surface for somewhere lower, and
        // stay put when there is none, so a pool goes to sleep.
        const int above = index(x, y - gravity);
        const bool pressed = above >= 0 && m_cells[size_t(above)].id == c.id;
        const int speed = 1 + int((1 - e.viscosity) * 4);
        const int first = c.flags & Left ? -1 : 1;
        for (const int side : {first, -first}) {
            int open = 0;
            bool lower = false;
            for (int k = 1; k <= kReach; ++k) {
                const int j = index(x + side * k, y);
                if (j == -2) { lower = true; open = k; break; }
                if (j < 0 || m_cells[size_t(j)].id)
                    break;
                open = k;
                const int under = index(x + side * k, y + gravity);
                if (under == -2 || (under >= 0 && !m_cells[size_t(under)].id)) { lower = true; break; }
                if (pressed && k >= speed)
                    break;
            }
            if (open && (lower || pressed)) {
                m_cells[size_t(i)].flags = uint8_t(side < 0 ? c.flags | Left : c.flags & ~Left);
                tryMove(i, x + side * std::min(open, speed), y, false);
                noise.add(Noise::Water, x, 0.5f);
                break;
            }
        }
        break;
    }
    case Phase::Gas: {
        wake(i);
        // Lighter than air rises, heavier sinks, and everything wanders.
        const float lift = std::clamp((1.2f - e.density) / 1.2f, -1.0f, 1.0f);
        int dx = 0, dy = 0;
        if (gravity && m_rng.chance(std::abs(lift) * 0.55f + 0.08f)) {
            dy = lift > 0 ? -gravity : gravity;
            dx = m_rng.between(-1, 1);
        } else {
            const int d = m_rng.below(4);
            dx = kDx[d];
            dy = kDy[d];
        }
        if (!tryMove(i, x + dx, y + dy, dx == 0) && dx)
            tryMove(i, x + (m_rng.next() & 0x100 ? 1 : -1), y, false);
        break;
    }
    case Phase::Energy: {
        wake(i);
        const int up = gravity ? -gravity : (m_rng.next() & 0x100 ? 1 : -1);
        if (m_rng.chance(0.7f))
            tryMove(i, x + m_rng.between(-1, 1), y + up, true) || tryMove(i, x + m_rng.between(-1, 1), y, false);
        break;
    }
    default: break;
    }
}

void World::update(int x, int y) {
    const int i = y * m_w + x;
    Cell &c = m_cells[size_t(i)];
    if (!c.id || c.stamp == m_stamp)
        return;
    c.stamp = m_stamp;
    const Element &e = (*m_table)[c.id];

    // What burns is on its way to being ash, whatever its heat would make of it.
    if ((c.temp >= e.hotAt && !(c.flags & Burning)) || c.temp <= e.coldAt) {
        // Not all at once: a block melts from the edges, not like a switch.
        if (m_rng.chance(0.12f)) {
            const bool hot = c.temp >= e.hotAt;
            if (hot && e.phase == Phase::Liquid)
                noise.add(Noise::Fizz, x, 0.4f);
            if (e.boom && e.triggers & OnFire && hot)
                igniteAt(i);
            else
                set(i, hot ? e.hotTo : e.coldTo, true);
            return;
        }
        wake(i);
    }
    if (c.flags & Burning) {
        if (burnOn(i, x, y))
            return;
    } else if (c.temp > kIgnition && (e.burn > 0 || (e.boom && e.triggers & OnFire))) {
        igniteAt(i);
        if (!m_cells[size_t(i)].id)
            return;
    }
    // Touching magma or molten iron is enough to catch fire.
    if (c.temp > 700 && e.phase != Phase::Energy) {
        const int d = m_rng.below(4), j = index(x + kDx[d], y + kDy[d]);
        if (j >= 0 && !(m_cells[size_t(j)].flags & Burning) && m_rng.chance((*m_table)[m_cells[size_t(j)].id].burn))
            igniteAt(j);
    }
    if (e.lifeMax && !(c.flags & Burning) && Behaviour::countsDown(e)) {
        wake(i);
        if (--c.life <= 0) {
            if (e.boom && e.triggers & OnTimer)
                m_booms.push_back({x, y, e.boom, e.boomFill}), set(i, kEmpty, false);
            else
                set(i, e.lifeTo, true);
            return;
        }
    }
    if (reactAround(i, x, y))
        return;
    if (c.vx || c.vy) {
        if (e.act != Act::Ray && fly(i, x, y))
            return;
    }
    if (e.phase == Phase::Energy) {
        if (e.temp > 300) {
            noise.add(Noise::Fire, x, 0.25f);
            for (int d = 0; d < 4; ++d)
                if (const int j = index(x + kDx[d], y + kDy[d]); j >= 0) {
                    const Element &n = (*m_table)[m_cells[size_t(j)].id];
                    if (n.tags & m_wet && e.lifeMax && e.lifeMax < 200 && m_rng.chance(0.3f)) {
                        set(i, m_rng.chance(0.3f) ? m_steam : kEmpty, false);
                        return;
                    }
                    if (n.burn > 0 ? m_rng.chance(n.burn) : n.boom && n.triggers & OnFire)
                        igniteAt(j);
                }
        }
    }
    if (e.act != Act::None && Behaviour::run(*this, i, x, y))
        return;
    if (e.boom && e.triggers & OnTouch && e.act != Act::Rocket) {
        const int j = index(x, y + (gravity ? gravity : 1));
        if (j == -1 || (j >= 0 && m_cells[size_t(j)].id && m_cells[size_t(j)].id != c.id
                        && (*m_table)[m_cells[size_t(j)].id].phase != Phase::Gas
                        && (*m_table)[m_cells[size_t(j)].id].phase != Phase::Energy)) {
            m_booms.push_back({x, y, e.boom, e.boomFill});
            set(i, kEmpty, false);
            return;
        }
    }
    moveByPhase(i, x, y);
}

void World::spreadHeat() {
    const auto exchange = [&](int i, int j) {
        Cell &a = m_cells[size_t(i)], &b = m_cells[size_t(j)];
        if (!b.id)
            return;
        const float delta = a.temp - b.temp;
        if (std::abs(delta) < 0.5f)
            return;
        const float share = delta * 0.45f
            * std::min((*m_table)[a.id].heatFlow, (*m_table)[b.id].heatFlow);
        a.temp -= share;
        b.temp += share;
        if (std::abs(delta) > 1.5f && share != 0) {
            wake(i);
            wake(j);
        }
    };
    for (int cy = 0; cy < m_ch; ++cy)
        for (int cx = 0; cx < m_cw; ++cx) {
            if (!m_active[size_t(cy * m_cw + cx)])
                continue;
            const int x1 = std::min(m_w, (cx + 1) * kChunk), y1 = std::min(m_h, (cy + 1) * kChunk);
            for (int y = cy * kChunk; y < y1; ++y)
                for (int x = cx * kChunk; x < x1; ++x) {
                    const int i = y * m_w + x;
                    Cell &c = m_cells[size_t(i)];
                    if (!c.id)
                        continue;
                    // A head still waiting in the front keeps its charge; one that
                    // flowed away from it fades like the rest.
                    if (c.charge && (c.charge != kChargeHead || std::find(m_fronts.begin(), m_fronts.end(), i) == m_fronts.end())) {
                        --c.charge;
                        wake(i);
                    }
                    if (x + 1 < m_w)
                        exchange(i, i + 1);
                    if (y + 1 < m_h)
                        exchange(i, i + m_w);
                    // The air carries heat off anything it touches. It warms
                    // cold things far slower, or ice would never last.
                    const float away = c.temp - airTemp;
                    if (std::abs(away) > 1 && ((x > 0 && !m_cells[size_t(i - 1)].id) || (x + 1 < m_w && !m_cells[size_t(i + 1)].id)
                                               || (y > 0 && !m_cells[size_t(i - m_w)].id))) {
                        c.temp -= away * (away > 0 ? 0.004f : 0.0003f) * airShare((*m_table)[c.id].heatFlow);
                        if (away > 3)
                            wake(i);
                    }
                }
        }
}

// Conway's rules need every cell to be judged on the same generation, so they
// run over the whole grid at once rather than cell by cell.
void World::conway() {
    m_conway = false;
    const Id id = m_table->find("life_cell");
    std::vector<std::pair<int, bool>> changes;
    for (int y = 0; y < m_h; ++y)
        for (int x = 0; x < m_w; ++x) {
            const Cell &c = cell(x, y);
            if (c.id != id && c.id != kEmpty)
                continue;
            int around = 0;
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx)
                    if (dx || dy)
                        if (const int j = index(x + dx, y + dy); j >= 0)
                            around += m_cells[size_t(j)].id == id;
            if (c.id == id ? (around < 2 || around > 3) : around == 3)
                changes.emplace_back(y * m_w + x, c.id != id);
        }
    for (const auto &[i, alive] : changes)
        set(i, alive ? id : kEmpty, false);
}

void World::step() {
    ++m_ticks;
    // Never 0, which is what a cell that hasn't moved yet carries.
    m_stamp = uint8_t(m_stamp == 255 ? 1 : m_stamp + 1);
    m_active.swap(m_next);
    std::fill(m_next.begin(), m_next.end(), uint8_t(0));
    m_awake = false;

    const auto booms = std::exchange(m_booms, {});
    for (const auto &boom : booms)
        explode(boom.x, boom.y, boom.radius, boom.fill);

    const int rows = m_h;
    for (int n = 0; n < rows; ++n) {
        const int y = gravity >= 0 ? rows - 1 - n : n;
        const uint8_t *active = &m_active[size_t(y / kChunk * m_cw)];
        if (m_rng.next() & 0x4000) {
            for (int cx = 0; cx < m_cw; ++cx)
                if (active[cx])
                    for (int x = cx * kChunk, end = std::min(m_w, x + kChunk); x < end; ++x)
                        update(x, y);
        } else {
            for (int cx = m_cw - 1; cx >= 0; --cx)
                if (active[cx])
                    for (int x = std::min(m_w, (cx + 1) * kChunk) - 1; x >= cx * kChunk; --x)
                        update(x, y);
        }
    }
    spreadCharge();
    spreadHeat();
    if (m_conway && m_ticks % 8 == 0)
        conway();
    if (!m_booms.empty() || !m_fronts.empty())
        m_awake = true;
}
