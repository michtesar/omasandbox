#pragma once

#include "world.h"

// What the pointer does to the world: placing elements and the tools that
// aren't elements at all.
struct Brush {
    Id element = kEmpty;
    int size = 5;           // the side of a square
    bool intense = false;   // Shift: hotter, colder, harder
    bool replace = false;   // place over what is already there
    uint16_t color = 0;     // for the paint tool, RGB565

    // One dab. `first` is the start of a stroke, which is when things that
    // come one at a time, like animals and bombs, are placed.
    void dab(World &world, int x, int y, bool first = true) const;
    void line(World &world, int x0, int y0, int x1, int y1, bool first = false) const;
};

uint16_t toRgb565(uint32_t rgb);
uint32_t fromRgb565(uint16_t color);
