#pragma once

#include "world.h"

// The acts: what an element does besides moving by its phase. Each returns
// whether it dealt with the cell for this tick, so nothing else moves it.
struct Behaviour {
    static bool run(World &w, int i, int x, int y);

    // Whether `life` is a plain countdown. For the rest it means something
    // else: a height left to grow, a direction, or the element being held.
    static bool countsDown(const Element &e);

private:
    static int emptyBeside(World &w, int x, int y);
    static bool grow(World &w, int i, int x, int y, const Element &e);
    static bool tree(World &w, int i, int x, int y, const Element &e);
    static bool walk(World &w, int i, int x, int y, const Element &e);
    static bool roam(World &w, int i, int x, int y, const Element &e);
    static bool ray(World &w, int i, int x, int y, const Element &e);
    static bool body(World &w, int i, int x, int y, const Element &e);
    static bool pipe(World &w, int i, int x, int y);
    static bool passThrough(World &w, int i, int x, int y, Id only);
    static void bolt(World &w, int x, int y, Id spark);
    static void pull(World &w, int x, int y, int radius, uint32_t tags, bool swallow);
};
