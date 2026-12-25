#pragma once

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "elements.h"

// One pixel. Kept to sixteen bytes, because a tick is mostly reading and
// swapping these.
struct Cell {
    Id id = kEmpty;
    uint8_t shade = 0;   // picks the colour among the element's
    uint8_t charge = 0;  // kChargeHead when it just arrived, then counts down
    float temp = 20;
    int16_t life = 0;    // a countdown, a height left to grow, or a held id
    uint16_t paint = 0;  // RGB565 over the element's own colour; 0 is none
    int8_t vx = 0, vy = 0;
    uint8_t stamp = 0;   // the tick it last moved in, so it moves once
    uint8_t flags = 0;
};
static_assert(sizeof(Cell) == 16);

enum CellFlag : uint8_t { Burning = 1, Lit = 2, Left = 4 };
constexpr uint8_t kChargeHead = 9;

struct Rng {
    uint32_t state = 0x9e3779b9;
    uint32_t next() {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return state;
    }
    float unit() { return float(next() >> 8) * (1.0f / 16777216.0f); }
    bool chance(float p) { return p >= 1 || (p > 0 && unit() < p); }
    int below(int n) { return int((uint64_t(next()) * uint64_t(n)) >> 32); }
    int between(int low, int high) { return low + below(high - low + 1); }
};

enum class Edge : uint8_t { Wall, Void, Loop };

// What a tick sounded like, for the synthesizer: how much of each thing
// happened and where, left to right.
struct Noise {
    enum Kind { Fire, Water, Sand, Fizz, Zap, Life, Count };
    float level[Count] = {};
    float across[Count] = {};
    struct Boom {
        float x;
        int radius;
    };
    std::vector<Boom> booms;

    void add(Kind kind, int x, float amount = 1) {
        level[kind] += amount;
        across[kind] += amount * float(x);
    }
    void clear() { *this = Noise(); }
};

class World {
public:
    static constexpr int kChunk = 16;

    World(const ElementTable &table, int width, int height, uint32_t seed = 1);

    int width() const { return m_w; }
    int height() const { return m_h; }
    const ElementTable &table() const { return *m_table; }
    const Cell &cell(int x, int y) const { return m_cells[size_t(y * m_w + x)]; }
    const std::vector<Cell> &cells() const { return m_cells; }
    void setCells(int width, int height, std::vector<Cell> cells);
    bool inside(int x, int y) const { return x >= 0 && y >= 0 && x < m_w && y < m_h; }

    void clear();
    // Grows or crops around the bottom middle, where things rest.
    void resize(int width, int height);
    // How far the content reaches: columns from the middle, rows from the floor.
    void extent(int *halfWidth, int *rows) const;

    void step();
    bool awake() const { return m_awake; }
    int count() const;
    int count(Id id) const;
    uint64_t ticks() const { return m_ticks; }

    void put(int x, int y, Id id);
    void setTemp(int x, int y, float temp);
    void setPaint(int x, int y, uint16_t color);
    void charge(int x, int y);
    void ignite(int x, int y);
    void smash(int x, int y);
    void swapCells(int ax, int ay, int bx, int by);
    void push(int x, int y, int vx, int vy);
    void explode(int x, int y, int radius, Id fill, float power = 1);
    void wakeAll();

    // The renderer's side: which chunks changed since it last asked.
    const std::vector<uint8_t> &dirtyChunks() const { return m_dirty; }
    void markDirty(const std::vector<uint8_t> &chunks) { m_dirty = chunks; }
    void clearDirty() { std::fill(m_dirty.begin(), m_dirty.end(), uint8_t(0)); }
    int chunkColumns() const { return m_cw; }
    int chunkRows() const { return m_ch; }

    // Which of its colours an element shows at a place.
    static uint8_t shade(const Element &e, int x, int y, Rng &rng);

    Rng &rng() { return m_rng; }
    Noise noise;

    float airTemp = 20;
    int gravity = 1; // 1 down, -1 up, 0 none
    Edge edge = Edge::Wall;

private:
    friend struct Behaviour;

    int index(int x, int y) const; // -1 outside a wall, -2 outside into the void
    void wake(int i) { wakeAt(i % m_w, i / m_w); }
    void wakeAt(int x, int y);
    void set(int i, Id id, bool keepTemp);
    void swap(int a, int b);
    bool canEnter(const Element &mover, int to, bool vertical);
    bool tryMove(int from, int toX, int toY, bool vertical);
    void update(int x, int y);
    bool react(int i, int j);
    bool reactAround(int i, int x, int y);
    bool burnOn(int i, int x, int y);
    void igniteAt(int i);
    void chargeAt(int i);
    bool fly(int i, int x, int y);
    bool fall(int i, int x, int y);
    void moveByPhase(int i, int x, int y);
    void spreadHeat();
    void spreadCharge();
    void conway();

    const ElementTable *m_table;
    int m_w = 0, m_h = 0, m_cw = 0, m_ch = 0;
    std::vector<Cell> m_cells;
    std::vector<uint8_t> m_active, m_next, m_dirty;
    std::vector<int> m_fronts, m_portals;
    struct Pending {
        int x, y, radius;
        Id fill;
    };
    std::vector<Pending> m_booms;
    Rng m_rng;
    uint64_t m_ticks = 0, m_portalsAt = 0;
    uint8_t m_stamp = 0;
    bool m_awake = false, m_conway = false;
    Id m_fire, m_smoke, m_steam;
    uint32_t m_wet, m_soil, m_clear, m_shiny, m_machine, m_magnetic, m_plant;
};
