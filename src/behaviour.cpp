#include "behaviour.h"

#include <cmath>

namespace {

constexpr int kDx[8] = {0, 1, 0, -1, 1, 1, -1, -1};
constexpr int kDy[8] = {-1, 0, 1, 0, -1, 1, 1, -1};

bool movable(Phase phase) {
    return phase == Phase::Powder || phase == Phase::Liquid || phase == Phase::Gas || phase == Phase::Energy;
}

bool open(Phase phase) { return phase == Phase::Empty || phase == Phase::Gas || phase == Phase::Energy; }

} // namespace

#define AT(j) w.m_cells[size_t(j)]
#define EL(j) (*w.m_table)[w.m_cells[size_t(j)].id]

bool Behaviour::countsDown(const Element &e) {
    switch (e.act) {
    case Act::Stem: case Act::Tree: case Act::Spread: case Act::Hang: case Act::Kelp: case Act::Clone:
    case Act::Lamp: case Act::Heat: case Act::Gate: case Act::Push: case Act::Filter: case Act::Pipe: case Act::Sponge:
        return false;
    default:
        return true;
    }
}

int Behaviour::emptyBeside(World &w, int x, int y) {
    const int start = w.m_rng.below(4);
    for (int k = 0; k < 4; ++k) {
        const int d = (start + k) & 3, j = w.index(x + kDx[d], y + kDy[d]);
        if (j >= 0 && !AT(j).id)
            return j;
    }
    return -1;
}

// The growing tip of a plant hands its remaining height to the cell it grows
// into and goes quiet, so a grown plant costs nothing.
bool Behaviour::grow(World &w, int i, int x, int y, const Element &e) {
    const int left = AT(i).life;
    if (left <= 0)
        return true;
    w.wake(i);
    if (!w.m_rng.chance(0.06f))
        return true;
    const bool hang = e.act == Act::Hang, wet = e.act == Act::Kelp;
    const int dy = hang ? 1 : -1;
    const int dx = w.m_rng.chance(e.argN) ? w.m_rng.between(-1, 1) : 0;
    const int j = w.index(x + dx, y + dy);
    if (j < 0 || (wet ? !(EL(j).tags & w.m_wet && EL(j).phase == Phase::Liquid) : AT(j).id != kEmpty)) {
        if (w.m_rng.chance(0.05f))
            AT(i).life = 0;
        return true;
    }
    const Id self = AT(i).id;
    if (left == 1 && e.arg) {
        w.set(j, e.arg, false);
    } else {
        w.set(j, self, false);
        AT(j).life = int16_t(left - 1);
    }
    AT(i).life = 0;
    w.noise.add(Noise::Life, x, 0.3f);
    return true;
}

// The sapling climbs, leaves trunk behind it, sprouts side branches near the
// top and ends in a crown. arg is the trunk, lifeTo the leaves; a negative
// argN makes a pine.
bool Behaviour::tree(World &w, int i, int x, int y, const Element &e) {
    const int below = w.index(x, y + 1);
    if (!(AT(i).flags & Lit)) {
        // Not planted yet: falls until it stands on soil.
        if (below >= 0 && open(EL(below).phase)) {
            w.tryMove(i, x, y + 1, true);
            return true;
        }
        if (below >= 0 && EL(below).tags & w.m_plant && EL(below).act != Act::Tree) {
            // Through the grass to the ground.
            w.set(below, kEmpty, false);
            w.swap(i, below);
            return true;
        }
        if (below < 0 || !(EL(below).tags & w.m_soil))
            return true;
        AT(i).flags |= Lit;
    }
    w.wake(i);
    if (!w.m_rng.chance(0.12f))
        return true;
    const auto leaves = [&](int cx, int cy, int rx, int ry) {
        for (int dy = -ry; dy <= ry; ++dy)
            for (int dx = -rx; dx <= rx; ++dx) {
                const float d = float(dx * dx) / float(rx * rx + 1) + float(dy * dy) / float(ry * ry + 1);
                const int j = w.index(cx + dx, cy + dy);
                if (d <= 1 && j >= 0 && !AT(j).id && (d < 0.6f || w.m_rng.chance(0.65f)))
                    w.set(j, e.lifeTo, false);
            }
    };
    const int left = AT(i).life, size = int(std::abs(e.argN)), j = w.index(x + (w.m_rng.chance(0.12f) && e.argN > 0 ? w.m_rng.between(-1, 1) : 0), y - 1);
    const Id self = AT(i).id;
    const bool blocked = j < 0 || (AT(j).id && AT(j).id != e.lifeTo);
    if (e.argN < 0 && left % 3 == 0 && left < e.lifeMax * 3 / 4)
        leaves(x, y, 1 + left * size / e.lifeMax, 1);
    else if (e.argN > 0 && left < e.lifeMax / 2 && w.m_rng.chance(0.3f))
        leaves(x + w.m_rng.between(-size, size), y, size / 2 + 1, size / 2);
    if (left <= 1 || blocked) {
        w.set(i, e.arg, false);
        leaves(x, y - 1, e.argN < 0 ? 1 : size, e.argN < 0 ? 2 : size * 2 / 3);
        return true;
    }
    w.set(i, e.arg, false);
    if (left > e.lifeMax / 2 && size > 3)
        if (const int beside = w.index(x + 1, y); beside >= 0 && !AT(beside).id)
            w.set(beside, e.arg, false);
    w.set(j, self, false);
    AT(j).life = int16_t(left - 1);
    AT(j).flags |= Lit;
    w.noise.add(Noise::Life, x, 0.5f);
    return true;
}

// Animals on foot. argN is how high a step they manage; at 10 and over they
// climb walls.
bool Behaviour::walk(World &w, int i, int x, int y, const Element &e) {
    w.wake(i);
    const bool climber = e.argN >= 10;
    const int below = w.index(x, y + 1);
    const bool wall = climber && ((w.index(x - 1, y) >= 0 && EL(w.index(x - 1, y)).phase == Phase::Solid)
                                  || (w.index(x + 1, y) >= 0 && EL(w.index(x + 1, y)).phase == Phase::Solid));
    if (!wall && (below == -2 || (below >= 0 && open(EL(below).phase)))) {
        w.tryMove(i, x, y + 1, true);
        return true;
    }
    if (!w.m_rng.chance(0.12f))
        return true;
    if (e.act == Act::Hop) {
        if (w.m_rng.chance(0.25f)) {
            AT(i).vx = AT(i).flags & Left ? -2 : 2;
            AT(i).vy = -3;
            if (w.m_rng.chance(0.3f))
                AT(i).flags ^= Left;
        }
        return true;
    }
    const int dir = AT(i).flags & Left ? -1 : 1;
    if (wall && w.m_rng.chance(0.6f)) {
        const int dy = w.m_rng.chance(0.7f) ? -1 : 1;
        if (const int j = w.index(x, y + dy); j >= 0 && open(EL(j).phase)) {
            w.swap(i, j);
            return true;
        }
    }
    for (int step = 0; step <= std::max(1, int(e.argN) % 10); ++step)
        if (const int j = w.index(x + dir, y - step); j >= 0 && open(EL(j).phase)) {
            w.swap(i, j);
            return true;
        }
    AT(i).flags ^= Left;
    return true;
}

// Flying in the air, swimming in water, or crawling through soil: a wander
// with a sense of direction through whatever counts as home.
bool Behaviour::roam(World &w, int i, int x, int y, const Element &e) {
    w.wake(i);
    const auto home = [&](int j) {
        if (j < 0)
            return false;
        const Element &t = EL(j);
        if (e.act == Act::Swim)
            return t.phase == Phase::Liquid && (t.tags & w.m_wet) != 0;
        if (e.act == Act::Crawl)
            return (t.tags & w.m_soil) != 0 && t.phase != Phase::Solid;
        return open(t.phase);
    };
    if (e.act != Act::Fly) {
        // Out of its element it can only fall.
        const int below = w.index(x, y + 1);
        if (below == -2 || (below >= 0 && !home(below) && open(EL(below).phase))) {
            w.tryMove(i, x, y + 1, true);
            return true;
        }
    }
    if (!w.m_rng.chance(e.argN > 0 ? e.argN : 0.3f))
        return true;
    int dx = AT(i).flags & Left ? -1 : 1, dy = w.m_rng.between(-1, 1);
    if (w.m_rng.chance(0.3f))
        dx = 0;
    if (const int j = w.index(x + dx, y + dy); home(j) && (dx || dy)) {
        std::swap(AT(i), AT(j));
        AT(i).stamp = AT(j).stamp = w.m_stamp;
        w.wake(i);
        w.wake(j);
        if (w.m_rng.chance(0.04f))
            AT(j).flags ^= Left;
    } else if (w.m_rng.chance(0.4f)) {
        AT(i).flags ^= Left;
    }
    return true;
}

// Light and particles: straight ahead until something is in the way. argN is
// the heat it leaves in what it hits.
bool Behaviour::ray(World &w, int i, int x, int y, const Element &e) {
    w.wake(i);
    Cell &c = AT(i);
    if (!c.vx && !c.vy) {
        const int d = w.m_rng.below(8);
        c.vx = int8_t(kDx[d]);
        c.vy = int8_t(kDy[d]);
    }
    int at = i, ax = x, ay = y;
    for (int step = 0; step < 3; ++step) {
        const int dx = AT(at).vx, dy = AT(at).vy;
        int nx = ax + dx, ny = ay + dy, to = w.index(nx, ny);
        // Glass and water let it through to the far side.
        for (int k = 0; k < 30 && to >= 0 && EL(to).tags & w.m_clear; ++k) {
            nx += dx;
            ny += dy;
            to = w.index(nx, ny);
        }
        if (to == -2) {
            w.set(at, kEmpty, false);
            return true;
        }
        if (to >= 0 && open(EL(to).phase)) {
            if (AT(to).id == AT(at).id)
                return true;
            w.swap(at, to);
            at = to;
            ax = nx;
            ay = ny;
            continue;
        }
        if (to >= 0 && w.m_rng.chance(0.9f)) {
            AT(to).temp += e.argN;
            w.wake(to);
            if (EL(at).reactsWith[AT(to).id] && w.react(at, to))
                return true;
        }
        const bool shiny = to >= 0 && EL(to).tags & w.m_shiny;
        if (to >= 0 && !shiny && w.m_rng.chance(0.5f)) {
            w.set(at, kEmpty, false);
            return true;
        }
        // Bounce off whichever side is blocked.
        const int side = w.index(ax + dx, ay), over = w.index(ax, ay + dy);
        const bool sideways = side < 0 || !open(EL(side).phase), upright = over < 0 || !open(EL(over).phase);
        if (sideways || !upright)
            AT(at).vx = int8_t(-dx);
        if (upright || !sideways)
            AT(at).vy = int8_t(-dy);
    }
    return true;
}

// A person is two cells that keep together, the body moving for both.
bool Behaviour::body(World &w, int i, int x, int y, const Element &e) {
    w.wake(i);
    const int above = w.index(x, y - 1);
    if (above < 0 || AT(above).id != e.arg) {
        if (w.m_rng.chance(0.02f))
            w.set(i, e.lifeTo, true);
        return false;
    }
    const auto moveTo = [&](int nx, int ny) {
        const int feet = w.index(nx, ny), head = w.index(nx, ny - 1);
        if (feet < 0 || head < 0 || !(open(EL(feet).phase) || feet == above)
            || !(open(EL(head).phase) || head == i || head == above))
            return false;
        const Cell b = AT(i), h = AT(above);
        w.set(i, kEmpty, false);
        w.set(above, kEmpty, false);
        AT(feet) = b;
        AT(head) = h;
        AT(feet).stamp = AT(head).stamp = w.m_stamp;
        w.wake(feet);
        w.wake(head);
        return true;
    };
    if (const int below = w.index(x, y + 1); below == -2 || (below >= 0 && open(EL(below).phase))) {
        moveTo(x, y + 1);
        return true;
    }
    if (!w.m_rng.chance(0.07f))
        return true;
    const int dir = AT(i).flags & Left ? -1 : 1;
    if (!moveTo(x + dir, y) && !moveTo(x + dir, y - 1))
        AT(i).flags ^= Left;
    else if (w.m_rng.chance(0.01f))
        w.noise.add(Noise::Life, x, 2);
    return true;
}

// Carries one thing along. `life` is what it holds, `paint` where it came from.
bool Behaviour::pipe(World &w, int i, int x, int y) {
    Cell &c = AT(i);
    int pipes = 0, next = -1, from = -1;
    const int start = w.m_rng.below(4);
    for (int k = 0; k < 4; ++k) {
        const int d = (start + k) & 3, j = w.index(x + kDx[d], y + kDy[d]);
        if (j < 0 || AT(j).id != c.id)
            continue;
        ++pipes;
        if (c.vx == d + 1) from = j;
        else if (!AT(j).life) next = d;
    }
    if (c.life) {
        w.wake(i);
        if (next >= 0) {
            const int j = w.index(x + kDx[next], y + kDy[next]);
            AT(j).life = c.life;
            AT(j).vx = int8_t(((next + 2) & 3) + 1);
            AT(j).stamp = w.m_stamp;
            w.wake(j);
            c.life = 0;
        } else if (pipes - (from >= 0) == 0) {
            if (const int j = emptyBeside(w, x, y); j >= 0) {
                w.set(j, Id(c.life), false);
                c.life = 0;
                c.flags |= Lit; // this end lets things out from now on
            }
        }
        return true;
    }
    if (pipes > 1 || c.flags & Lit)
        return true;
    for (int d = 0; d < 4; ++d)
        if (const int j = w.index(x + kDx[d], y + kDy[d]); j >= 0 && movable(EL(j).phase)) {
            w.wake(i);
            if (w.m_rng.chance(0.4f)) {
                c.life = int16_t(AT(j).id);
                c.vx = 0;
                w.set(j, kEmpty, false);
            }
            break;
        }
    return true;
}

// Lets things through a solid cell, straight across. `only` limits it to one
// element.
bool Behaviour::passThrough(World &w, int i, int x, int y, Id only) {
    for (int d = 0; d < 4; ++d) {
        // Never upwards for what falls, or it would juggle.
        const int j = w.index(x + kDx[d], y + kDy[d]);
        if (j < 0 || !movable(EL(j).phase) || (only && AT(j).id != only))
            continue;
        if (d == 2 && EL(j).phase != Phase::Gas && EL(j).phase != Phase::Energy)
            continue;
        for (int k = 1; k < 8; ++k) {
            const int to = w.index(x - kDx[d] * k, y - kDy[d] * k);
            if (to < 0 || (AT(to).id && AT(to).id != AT(i).id))
                break;
            if (!AT(to).id) {
                w.swap(j, to);
                w.wake(i);
                return true;
            }
        }
    }
    return true;
}

void Behaviour::bolt(World &w, int x, int y, Id spark) {
    // Jagged on the way down, with the odd side branch that goes nowhere.
    w.noise.booms.push_back({float(x) / float(w.m_w), 7});
    for (int steps = 0; steps < w.m_h * 2; ++steps) {
        const int j = w.index(x, y);
        if (j < 0)
            return;
        if (!open(EL(j).phase)) {
            w.chargeAt(j);
            if (AT(j).id)
                AT(j).temp += 900;
            w.wake(j);
            w.explode(x, y, 2, w.m_fire, 0.7f);
            return;
        }
        w.set(j, spark, false);
        if (w.m_rng.chance(0.05f)) {
            int bx = x, by = y;
            const int dir = w.m_rng.next() & 64 ? 1 : -1;
            for (int k = w.m_rng.between(3, 10); k > 0; --k) {
                bx += w.m_rng.chance(0.7f) ? dir : 0;
                by += w.m_rng.chance(0.6f);
                if (const int b = w.index(bx, by); b >= 0 && !AT(b).id)
                    w.set(b, spark, false);
            }
        }
        if (w.m_rng.chance(0.45f))
            x += w.m_rng.between(-1, 1);
        else
            ++y;
    }
}

void Behaviour::pull(World &w, int x, int y, int radius, uint32_t tags, bool swallow) {
    for (int n = 0; n < radius * 5; ++n) {
        const int dx = w.m_rng.between(-radius, radius), dy = w.m_rng.between(-radius, radius);
        const int d2 = dx * dx + dy * dy, j = w.index(x + dx, y + dy);
        if (!d2 || d2 > radius * radius || j < 0 || !AT(j).id || (tags && !(EL(j).tags & tags)))
            continue;
        if (swallow && d2 <= 8) {
            if (EL(j).act != Act::Hole)
                w.set(j, kEmpty, false);
            continue;
        }
        if (swallow && EL(j).phase == Phase::Solid && EL(j).hardness < 1 && w.m_rng.chance(0.05f)) {
            if (EL(j).breakTo != kSame)
                w.set(j, EL(j).breakTo, true);
            else if (d2 < radius * radius / 3)
                w.set(j, kEmpty, false);
        }
        if (!movable(EL(j).phase))
            continue;
        const float distance = std::sqrt(float(d2));
        AT(j).vx = int8_t(std::lround(float(-dx) / distance * 3));
        AT(j).vy = int8_t(std::lround(float(-dy) / distance * 3));
        w.wake(j);
    }
}

bool Behaviour::run(World &w, int i, int x, int y) {
    const Element &e = EL(i);
    Rng &rng = w.m_rng;
    const int d = rng.below(4), j = w.index(x + kDx[d], y + kDy[d]);

    switch (e.act) {
    case Act::Ray: return ray(w, i, x, y, e);
    case Act::Stem: case Act::Hang: case Act::Kelp: return grow(w, i, x, y, e);
    case Act::Tree: return tree(w, i, x, y, e);
    case Act::Walk: case Act::Hop: return walk(w, i, x, y, e);
    case Act::Fly: case Act::Swim: case Act::Crawl: return roam(w, i, x, y, e);
    case Act::Body: return body(w, i, x, y, e);
    case Act::Pipe: return pipe(w, i, x, y);

    case Act::Head: {
        const int below = w.index(x, y + 1);
        if (below >= 0 && EL(below).act == Act::Body)
            return true;
        w.wake(i);
        if (rng.chance(0.02f)) {
            w.set(i, e.lifeTo, true);
            return true;
        }
        return w.fall(i, x, y);
    }

    case Act::Acid: {
        bool food = false;
        for (int k = 0; k < 4; ++k)
            if (const int n = w.index(x + kDx[k], y + kDy[k]); n >= 0 && AT(n).id && EL(n).act != Act::Acid
                && EL(n).hardness < 0.9f && !open(EL(n).phase))
                food = true;
        if (food)
            w.wake(i);
        if (j < 0 || !AT(j).id || EL(j).act == Act::Acid || EL(j).hardness >= 0.9f || open(EL(j).phase))
            return false;
        if (!rng.chance((1 - EL(j).hardness) * 0.12f))
            return false;
        w.noise.add(Noise::Fizz, x);
        w.set(j, rng.chance(0.15f) ? e.arg : kEmpty, false);
        if (rng.chance(0.4f)) {
            w.set(i, kEmpty, false);
            return true;
        }
        return false;
    }

    case Act::Seed: {
        const int below = w.index(x, y + 1);
        if (below >= 0 && EL(below).tags & w.m_soil) {
            w.wake(i);
            if (rng.chance(0.01f)) {
                w.set(i, e.arg, false);
                return true;
            }
        } else if (below >= 0 && EL(below).act == Act::Stem && AT(below).id != e.arg) {
            // Works its way down through grass, but not through its own kind.
            w.wake(i);
            if (rng.chance(0.05f)) {
                w.set(below, kEmpty, false);
                w.swap(i, below);
                return true;
            }
        }
        return false;
    }

    case Act::Spread: {
        // Creeps over surfaces for as long as its life lasts.
        if (AT(i).life <= 0)
            return e.phase == Phase::Solid;
        w.wake(i);
        if (!rng.chance(e.argN))
            return e.phase == Phase::Solid;
        --AT(i).life;
        const int k = rng.below(8), n = w.index(x + kDx[k], y + kDy[k]);
        if (n < 0 || AT(n).id)
            return true;
        const int nx = n % w.m_w, ny = n / w.m_w;
        for (int s = 0; s < 4; ++s)
            if (const int touching = w.index(nx + kDx[s], ny + kDy[s]); touching >= 0 && AT(touching).id
                && AT(touching).id != AT(i).id && !open(EL(touching).phase) && EL(touching).phase != Phase::Liquid) {
                const int16_t left = AT(i).life;
                w.set(n, AT(i).id, false);
                AT(n).life = left;
                break;
            }
        return true;
    }

    case Act::Clone: {
        const bool powered = e.conducts > 0;
        if (powered && !(AT(i).flags & Lit)) {
            if (!AT(i).life && j >= 0 && AT(j).id && !(EL(j).tags & w.m_machine))
                AT(i).life = int16_t(AT(j).id);
            return e.phase == Phase::Solid;
        }
        if (powered && rng.chance(0.05f))
            AT(i).flags &= uint8_t(~Lit);
        if (!AT(i).life) {
            for (int k = 0; k < 4; ++k)
                if (const int n = w.index(x + kDx[k], y + kDy[k]); n >= 0 && AT(n).id && !(EL(n).tags & w.m_machine)
                    && EL(n).hardness < 1) {
                    AT(i).life = int16_t(AT(n).id);
                    break;
                }
            return e.phase == Phase::Solid;
        }
        w.wake(i);
        if (rng.chance(e.argN))
            if (const int n = emptyBeside(w, x, y); n >= 0)
                w.put(n % w.m_w, n / w.m_w, Id(AT(i).life));
        return e.phase == Phase::Solid;
    }

    case Act::Battery:
        w.wake(i);
        if (w.m_ticks % 12 == 0)
            for (int k = 0; k < 4; ++k)
                if (const int n = w.index(x + kDx[k], y + kDy[k]); n >= 0 && EL(n).act != Act::Battery)
                    w.chargeAt(n);
        return true;

    case Act::Heat: {
        if (e.conducts > 0) {
            if (AT(i).life <= 0) {
                AT(i).flags &= uint8_t(~Lit);
                return true;
            }
            --AT(i).life;
            w.wake(i);
        }
        const bool hot = e.argN > w.airTemp;
        for (int k = 0; k < 4; ++k)
            if (const int n = w.index(x + kDx[k], y + kDy[k]); n >= 0 && AT(n).id && EL(n).act != Act::Heat
                && (hot ? AT(n).temp < e.argN - 5 : AT(n).temp > e.argN + 5)) {
                AT(n).temp += (e.argN - AT(n).temp) * 0.06f;
                w.wake(n);
            }
        return true;
    }

    case Act::Lamp:
        if (AT(i).life > 0 && --AT(i).life == 0)
            AT(i).flags &= uint8_t(~Lit);
        if (AT(i).flags & Lit)
            w.wake(i);
        return true;

    case Act::Gate:
        if (AT(i).life > 0) {
            --AT(i).life;
            w.wake(i);
            return passThrough(w, i, x, y, kEmpty);
        }
        AT(i).flags &= uint8_t(~Lit);
        return true;

    case Act::Filter:
        if (!AT(i).life) {
            for (int k = 0; k < 4; ++k)
                if (const int n = w.index(x + kDx[k], y + kDy[k]); n >= 0) {
                    if (AT(n).id == AT(i).id && AT(n).life)
                        AT(i).life = AT(n).life;
                    else if (movable(EL(n).phase))
                        AT(i).life = int16_t(AT(n).id);
                }
            if (AT(i).life)
                w.wake(i);
            return true;
        }
        return passThrough(w, i, x, y, Id(AT(i).life));

    case Act::Sensor: {
        bool touched = false;
        for (int k = 0; k < 4; ++k)
            if (const int n = w.index(x + kDx[k], y + kDy[k]); n >= 0 && AT(n).id && EL(n).conducts <= 0
                && EL(n).act != Act::Sensor && EL(n).hardness < 1 && (e.argN <= 0 || (k == 0 && movable(EL(n).phase))))
                touched = true;
        if (!touched)
            return true;
        w.wake(i);
        if (w.m_ticks % 12 == 0)
            for (int k = 0; k < 4; ++k)
                if (const int n = w.index(x + kDx[k], y + kDy[k]); n >= 0 && EL(n).act != Act::Sensor)
                    w.chargeAt(n);
        return true;
    }

    case Act::PortalIn: {
        if (j < 0 || !movable(EL(j).phase)) {
            for (int k = 0; k < 4; ++k)
                if (const int n = w.index(x + kDx[k], y + kDy[k]); n >= 0 && movable(EL(n).phase))
                    w.wake(i);
            return true;
        }
        w.wake(i);
        if (w.m_portals.empty() || w.m_ticks - w.m_portalsAt > 30) {
            w.m_portalsAt = w.m_ticks;
            w.m_portals.clear();
            for (size_t n = 0; n < w.m_cells.size(); ++n)
                if (EL(n).act == Act::PortalOut)
                    w.m_portals.push_back(int(n));
        }
        if (w.m_portals.empty())
            return true;
        const int out = w.m_portals[size_t(rng.below(int(w.m_portals.size())))];
        if (EL(out).act != Act::PortalOut)
            return true;
        if (const int to = emptyBeside(w, out % w.m_w, out / w.m_w); to >= 0)
            w.swap(j, to);
        return true;
    }

    case Act::Void: {
        for (int k = 0; k < 4; ++k)
            if (const int n = w.index(x + kDx[k], y + kDy[k]); n >= 0 && movable(EL(n).phase) && EL(n).hardness < 1)
                w.set(n, kEmpty, false);
        return true;
    }

    case Act::Emit: {
        w.wake(i);
        if (rng.chance(e.argN)) {
            // Flames leave a torch upwards; everything else, wherever it can.
            const Phase phase = (*w.m_table)[e.arg].phase;
            int n = phase == Phase::Energy ? w.index(x, y - 1) : emptyBeside(w, x, y);
            if (n < 0 && phase == Phase::Liquid) {
                // Buried under its own liquid, a spring still has pressure:
                // follow the liquid up to where it can come out. What wells up
                // is fresh, so the way there stays as warm as the spring.
                // A crust that has closed over it is melted through again.
                const Element &fluid = (*w.m_table)[e.arg];
                int px = x, py = y;
                for (int k = 0; k < 200; ++k) {
                    const int up = w.index(px, py - 1), side = rng.next() & 128 ? 1 : -1;
                    if (up >= 0 && (!AT(up).id || AT(up).id == e.arg)) --py;
                    else if (up >= 0 && fluid.coldTo && AT(up).id == fluid.coldTo) {
                        AT(up).temp += (fluid.temp - AT(up).temp) * 0.15f;
                        w.wake(up);
                        break;
                    } else if (const int beside = w.index(px + side, py); beside >= 0 && (!AT(beside).id || AT(beside).id == e.arg)) px += side;
                    if (const int at = w.index(px, py); at >= 0 && !AT(at).id) { n = at; break; }
                    else if (at >= 0 && AT(at).id == e.arg) AT(at).temp += (fluid.temp - AT(at).temp) * 0.15f;
                }
            }
            if (n >= 0 && !AT(n).id)
                w.set(n, e.arg, false);
        }
        return e.phase == Phase::Solid;
    }

    case Act::Cloud: {
        w.wake(i);
        if (e.arg && rng.chance(e.argN)) {
            const int below = w.index(x, y + 1);
            if ((*w.m_table)[e.arg].act == Act::Bolt) {
                if (below >= 0 && !AT(below).id)
                    bolt(w, x, y + 1, (*w.m_table)[e.arg].arg);
            } else if (below >= 0 && !AT(below).id) {
                w.set(below, e.arg, false);
            }
        }
        if (rng.chance(0.07f)) {
            const int side = AT(i).flags & Left ? -1 : 1;
            if (!w.tryMove(i, x + side, y + (rng.chance(0.15f) ? rng.between(-1, 1) : 0), false) && rng.chance(0.2f))
                AT(i).flags ^= Left;
        }
        return true;
    }

    case Act::Push: {
        if (e.conducts > 0) {
            if (AT(i).life <= 0) {
                AT(i).flags &= uint8_t(~Lit);
                return true;
            }
            --AT(i).life;
        }
        w.wake(i);
        const int dir = int(e.argN); // 0 right, 1 left, 2 up
        const int dx = dir == 0 ? 1 : dir == 1 ? -1 : 0, dy = dir == 2 ? -1 : 0;
        for (int k = 1; k <= 24; ++k) {
            const int n = w.index(x + dx * k, y + dy * k);
            if (n < 0 || (EL(n).phase == Phase::Solid && AT(n).id != AT(i).id))
                break;
            if (movable(EL(n).phase) && rng.chance(0.6f)) {
                if (dx) AT(n).vx = int8_t(dx * (3 - k / 12));
                AT(n).vy = int8_t(dy ? -3 : -(rng.next() & 1));
                w.wake(n);
            }
        }
        return true;
    }

    case Act::Mixer: {
        const int k = rng.below(4), n = w.index(x + kDx[k], y + kDy[k]);
        const auto mixable = [&](int c) { return c >= 0 && AT(c).id && movable(EL(c).phase); };
        for (int s = 0; s < 4; ++s)
            if (mixable(w.index(x + kDx[s], y + kDy[s])))
                w.wake(i);
        if (mixable(j) && mixable(n) && n != j)
            w.swap(j, n);
        return true;
    }

    case Act::Grinder:
        for (int k = 0; k < 4; ++k)
            if (const int n = w.index(x + kDx[k], y + kDy[k]); n >= 0 && EL(n).breakTo != kSame && EL(n).hardness < 1) {
                w.wake(i);
                if (rng.chance(0.15f))
                    w.set(n, EL(n).breakTo, true);
            }
        return true;

    case Act::Goo:
        w.wake(i);
        if (j >= 0 && AT(j).id && AT(j).id != AT(i).id && EL(j).hardness < 0.95f && rng.chance(e.argN)) {
            const Id self = AT(i).id;
            w.set(j, self, true);
        }
        return false;

    case Act::Snake: {
        w.wake(i);
        if (!rng.chance(0.25f))
            return true;
        if ((!AT(i).vx && !AT(i).vy) || rng.chance(0.15f)) {
            AT(i).vx = 0;
            AT(i).vy = 0;
        }
        int heading = AT(i).paint & 3;
        if (rng.chance(0.2f))
            heading = (heading + (rng.next() & 32 ? 1 : 3)) & 3;
        for (int k = 0; k < 4; ++k, heading = (heading + 1) & 3) {
            const int n = w.index(x + kDx[heading], y + kDy[heading]);
            if (n < 0 || AT(n).id == e.arg || EL(n).hardness > 0.5f || AT(n).id == AT(i).id)
                continue;
            const Id self = AT(i).id;
            w.set(n, self, false);
            // The heading rides in the paint's lowest bits, too dim to see.
            AT(n).paint = uint16_t(heading);
            w.set(i, e.arg, false);
            return true;
        }
        return true;
    }

    case Act::Conway:
        w.m_conway = true;
        w.wake(i);
        return true;

    case Act::Hole: w.wake(i); pull(w, x, y, int(e.argN), 0, true); return true;
    case Act::Magnet: {
        const uint32_t tags = w.m_magnetic;
        if ((w.m_ticks + uint64_t(x)) % 3 == 0)
            pull(w, x, y, int(e.argN), tags, false);
        return true;
    }

    case Act::Midas:
        if (j >= 0 && AT(j).id && AT(j).id != AT(i).id && AT(j).id != e.arg && EL(j).hardness < 1 && !open(EL(j).phase)) {
            w.wake(i);
            if (rng.chance(0.3f))
                w.set(j, e.arg, true);
        }
        return false;

    case Act::Tornado: {
        w.wake(i);
        const int radius = int(e.argN);
        for (int n = 0; n < 60; ++n) {
            const int dy = rng.between(-radius * 3, radius), reach = std::max(2, radius - dy / 3 - radius / 3);
            const int dx = rng.between(-reach, reach), t = w.index(x + dx, y + dy);
            if (t < 0 || t == i || !AT(t).id)
                continue;
            if (EL(t).phase == Phase::Solid) {
                if (EL(t).breakTo != kSame && EL(t).hardness < 0.8f && rng.chance(0.03f))
                    w.set(t, EL(t).breakTo, true);
                continue;
            }
            AT(t).vx = int8_t(dx > 0 ? -4 : 4);
            AT(t).vy = int8_t(-rng.between(1, 4));
            w.wake(t);
        }
        if (const int n = emptyBeside(w, x, y); n >= 0 && rng.chance(0.5f))
            w.set(n, e.arg, false);
        const int side = AT(i).flags & Left ? -1 : 1;
        if (rng.chance(0.3f) && !w.tryMove(i, x + side, y, false))
            AT(i).flags ^= Left;
        w.tryMove(i, x, y + 1, true);
        return true;
    }

    case Act::Bolt:
        bolt(w, x, y, e.arg);
        if (AT(i).id && EL(i).act == Act::Bolt)
            w.set(i, kEmpty, false);
        return true;

    case Act::Balloon:
        w.wake(i);
        if (rng.chance(0.25f))
            w.tryMove(i, x + (rng.chance(0.3f) ? rng.between(-1, 1) : 0), y - 1, true);
        return true;

    case Act::Rocket: {
        w.wake(i);
        const int up = w.index(x, y - 1), below = w.index(x, y + 1);
        if (up < 0 || !open(EL(up).phase)) {
            if (up >= 0 && AT(up).id == AT(i).id)
                return true;
            w.m_booms.push_back({x, y, e.boom, e.boomFill});
            w.set(i, kEmpty, false);
            return true;
        }
        w.swap(i, up);
        if (below >= 0 && !AT(i).id && rng.chance(0.7f))
            w.set(i, e.arg, false);
        return true;
    }

    case Act::Eater:
        w.wake(i);
        if (j >= 0 && AT(j).id && AT(j).id != AT(i).id && EL(j).hardness < 1 && EL(j).phase != Phase::Energy) {
            w.set(j, kEmpty, false);
            w.set(i, kEmpty, false);
            w.m_booms.push_back({x, y, int(e.argN), e.arg});
            return true;
        }
        return false;

    case Act::Sponge:
        if (AT(i).life < e.argN)
            for (int k = 0; k < 4; ++k)
                if (const int n = w.index(x + kDx[k], y + kDy[k]); n >= 0) {
                    if (EL(n).tags & w.m_wet && EL(n).phase == Phase::Liquid) {
                        w.set(n, kEmpty, false);
                        ++AT(i).life;
                        w.wake(i);
                        break;
                    }
                    // Soaks deeper, so the whole sponge fills up.
                    if (AT(n).id == AT(i).id && AT(n).life + 1 < AT(i).life) {
                        ++AT(n).life;
                        --AT(i).life;
                        w.wake(n);
                        w.wake(i);
                    }
                }
        return true;

    case Act::Filler:
        w.wake(i);
        if (const int n = emptyBeside(w, x, y); n >= 0) {
            if (rng.chance(0.4f)) {
                const Id self = AT(i).id;
                w.set(n, self, false);
            }
        } else if (rng.chance(0.1f)) {
            w.set(i, e.arg, false);
        }
        return true;

    case Act::Quake: {
        w.wake(i);
        const int radius = int(e.argN);
        for (int n = 0; n < 40; ++n) {
            const int t = w.index(x + rng.between(-radius, radius), y + rng.between(-radius / 2, radius / 2));
            if (t < 0 || !AT(t).id || t == i || EL(t).hardness >= 1)
                continue;
            if (EL(t).phase == Phase::Solid && EL(t).breakTo != kSame && rng.chance(0.15f))
                w.set(t, EL(t).breakTo, true);
            w.push(t % w.m_w, t / w.m_w, rng.between(-2, 2), -rng.between(1, 3));
        }
        if (w.m_ticks % 10 == 0)
            w.noise.booms.push_back({float(x) / float(w.m_w), 4});
        return false;
    }

    case Act::Wave: {
        // The whole wave at once, on the side it was put, heading for the other.
        const bool left = x < w.m_w / 2;
        const int height = w.m_h / 2, width = w.m_w / 6;
        const Id water = e.arg;
        w.set(i, kEmpty, false);
        for (int wy = w.m_h - height; wy < w.m_h; ++wy)
            for (int wx = 0; wx < width; ++wx)
                if (const int n = wy * w.m_w + (left ? wx : w.m_w - 1 - wx); !AT(n).id) {
                    w.set(n, water, false);
                    AT(n).vx = int8_t(left ? 7 : -7);
                }
        w.noise.booms.push_back({left ? 0.0f : 1.0f, 12});
        return true;
    }

    case Act::Rise:
        // Falls the wrong way, by the same rules as everything else.
        w.gravity = -w.gravity;
        w.moveByPhase(i, x, y);
        w.gravity = -w.gravity;
        return true;

    case Act::Mine:
        if (const int above = w.index(x, y - 1); above >= 0 && AT(above).id != AT(i).id && movable(EL(above).phase)
            && !open(EL(above).phase)) {
            w.m_booms.push_back({x, y, e.boom, e.boomFill});
            w.set(i, kEmpty, false);
            return true;
        }
        return false;

    case Act::Any: {
        if (e.arg) { // one of a few in a row, such as a firework's colours
            w.set(i, Id(e.arg + rng.below(int(e.argN))), false);
            return true;
        }
        for (int tries = 0; tries < 30; ++tries) {
            const Id id = Id(1 + rng.below(int(w.m_table->all().size()) - 1));
            const Element &pick = (*w.m_table)[id];
            if (!pick.hidden && !pick.generated && pick.phase != Phase::Tool && pick.boom < 30 && pick.act != Act::Any
                && pick.act != Act::Wave && pick.act != Act::Hole && pick.act != Act::Filler) {
                w.put(x, y, id);
                break;
            }
        }
        return true;
    }

    default: return false;
    }
}
