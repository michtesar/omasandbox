#include "script.h"

#include <cmath>
#include <cstdlib>
#include <map>
#include <sstream>

#include "brush.h"
#include "numbers.h"

namespace {

bool compare(double a, const std::string &op, double b) {
    if (op == "=") return a == b;
    if (op == "!=") return a != b;
    if (op == "<") return a < b;
    if (op == "<=") return a <= b;
    if (op == ">") return a > b;
    return op == ">=" && a >= b;
}

std::string number(double value) {
    std::ostringstream out;
    out << std::round(value * 10) / 10;
    return out.str();
}

} // namespace

int Script::coordinate(const std::string &word, bool vertical) const {
    const int size = vertical ? m_height : m_width, actual = vertical ? m_world->height() : m_world->width();
    const double value = parseNumber(word);
    int at = !word.empty() && word.back() == '%' ? int(std::lround(value * (size - 1) / 100))
        : value < 0 ? size + int(value) : int(value);
    if (actual == size)
        return at;
    if (at == 0)
        return 0;
    return at == size - 1 ? actual - 1 : at + (vertical ? actual - size : (actual - size) / 2);
}

bool Script::run(const std::string &text, const std::string &name) {
    std::stringstream stream(text);
    int line = 0;
    for (std::string raw; std::getline(stream, raw);) {
        ++line;
        if (const auto hash = raw.find('#'); hash != std::string::npos)
            raw.resize(hash);
        std::vector<std::string> words;
        std::stringstream parts(raw);
        for (std::string word; parts >> word;)
            words.push_back(word);
        if (words.empty())
            continue;
        m_problem.clear();
        const bool ok = command(words, raw);
        if (!m_problem.empty())
            m_errors.push_back(name + ":" + std::to_string(line) + ": " + m_problem);
        if (!ok) {
            if (m_problem.empty())
                m_errors.push_back(name + ":" + std::to_string(line) + ": can't understand: " + raw);
            return false;
        }
    }
    return m_errors.empty();
}

bool Script::command(const std::vector<std::string> &words, const std::string &rest) {
    World &w = *m_world;
    const std::string &what = words[0];
    const size_t n = words.size();
    const auto num = [&](size_t i, double fallback) { return i < n ? parseNumber(words[i]) : fallback; };
    const auto x = [&](size_t i) { return coordinate(words[i], false); };
    const auto y = [&](size_t i) { return coordinate(words[i], true); };
    const auto element = [&](const std::string &key, Id *id) {
        *id = key == "empty" || key == "." ? kEmpty : m_table->find(key);
        if (*id == kEmpty && key != "empty" && key != ".") {
            m_problem = "no element called " + key;
            return false;
        }
        return true;
    };

    if (what == "size" && n == 3) {
        m_width = std::clamp(int(num(1, 0)), 8, 4096);
        m_height = std::clamp(int(num(2, 0)), 8, 4096);
        int width = m_width, height = m_height;
        if (m_aspect > 0) {
            width = std::max(width, int(std::lround(height * m_aspect)));
            height = std::max(height, int(std::lround(width / m_aspect)));
        }
        w.resize(width, height);
        return true;
    }
    if (what == "clear") { w.clear(); return true; }
    if (what == "seed" && n == 2) { w.rng().state = std::max(1u, uint32_t(num(1, 1))); return true; }
    if (what == "air" && n == 2) { w.airTemp = float(num(1, 20)); return true; }
    if (what == "gravity" && n == 2) { w.gravity = int(num(1, 1)); return true; }
    if (what == "edge" && n == 2) {
        w.edge = words[1] == "void" ? Edge::Void : words[1] == "loop" ? Edge::Loop : Edge::Wall;
        return true;
    }
    if (what == "ticks" && n == 2) {
        for (int i = int(num(1, 0)); i > 0; --i)
            w.step();
        return true;
    }
    if (what == "settle") {
        // Until nothing moves, but not forever.
        for (int i = int(num(1, 5000)); i > 0 && w.awake(); --i)
            w.step();
        return true;
    }
    if (what == "fill" && n == 6) {
        Id id;
        if (!element(words[1], &id))
            return false;
        const int x0 = x(2), y0 = y(3), x1 = x(4), y1 = y(5);
        for (int py = std::min(y0, y1); py <= std::max(y0, y1); ++py)
            for (int px = std::min(x0, x1); px <= std::max(x0, x1); ++px)
                w.put(px, py, id);
        return true;
    }
    if (what == "scatter" && n == 7) {
        Id id;
        if (!element(words[1], &id))
            return false;
        for (int py = y(3); py <= y(5); ++py)
            for (int px = x(2); px <= x(4); ++px)
                if (w.inside(px, py) && !w.cell(px, py).id && w.rng().chance(float(num(6, 0.1))))
                    w.put(px, py, id);
        return true;
    }
    if (what == "circle" && n == 5) {
        Id id;
        if (!element(words[1], &id))
            return false;
        const int cx = x(2), cy = y(3);
        const double r = num(4, 1);
        for (int py = int(cy - r); py <= int(cy + r); ++py)
            for (int px = int(cx - r); px <= int(cx + r); ++px)
                if ((px - cx) * (px - cx) + (py - cy) * (py - cy) <= r * r)
                    w.put(px, py, id);
        return true;
    }
    if (what == "line" && (n == 6 || n == 7)) {
        Brush brush;
        if (!element(words[1], &brush.element))
            return false;
        brush.size = int(num(6, 1));
        brush.replace = true;
        brush.line(w, x(2), y(3), x(4), y(5), true);
        return true;
    }
    if (what == "dot" && n == 4) {
        Id id;
        if (!element(words[1], &id))
            return false;
        w.put(x(2), y(3), id);
        return true;
    }
    if (what == "hills" && n == 5) {
        // hills <element> <mean height> <swing> <length>: rolling ground.
        Id id;
        if (!element(words[1], &id))
            return false;
        const double mean = num(2, 20), swing = num(3, 6), length = std::max(1.0, num(4, 60));
        const double phase = w.rng().unit() * 6.283;
        for (int px = 0; px < w.width(); ++px) {
            const double t = px * 6.283 / length + phase;
            const int height = int(mean + swing * (std::sin(t) * 0.6 + std::sin(t * 2.3 + 1.7) * 0.3 + std::sin(t * 5.1) * 0.1));
            for (int py = w.height() - height; py < w.height(); ++py)
                w.put(px, py, id);
        }
        return true;
    }
    if (what == "mound" && n == 6) {
        // mound <element> <middle> <half width at the floor> <height> <half width on top>
        Id id;
        if (!element(words[1], &id))
            return false;
        const int cx = x(2), height = std::max(1, int(num(4, 20)));
        const double base = num(3, 20), top = num(5, 0);
        for (int row = 0; row < height; ++row) {
            // Steeper the higher it gets, the way mountains are.
            const double t = double(row) / height, half = top + (base - top) * std::pow(1 - t, 1.5) + w.rng().unit() * 1.5;
            for (int px = int(cx - half); px <= int(cx + half); ++px)
                w.put(px, w.height() - 1 - row, id);
        }
        return true;
    }
    if (what == "text" && n >= 6) {
        Id id;
        if (!element(words[1], &id))
            return false;
        // text <element> <x> <y> <scale> <letters...>, x may be "center"
        const int scale = std::max(1, int(num(4, 1)));
        std::string message = words[5];
        for (size_t i = 6; i < n; ++i)
            message += " " + words[i];
        const auto rows = letters ? letters(message) : std::vector<std::string>();
        const int width = rows.empty() ? 0 : int(rows[0].size());
        const int left = words[2] == "center" ? (w.width() - width * scale) / 2 : x(2), top = y(3);
        for (int py = 0; py < int(rows.size()) * scale; ++py)
            for (int px = 0; px < width * scale; ++px)
                if (rows[size_t(py / scale)][size_t(px / scale)] != ' ')
                    w.put(left + px, top + py, id);
        return true;
    }
    if (what == "temp" && n == 6) {
        for (int py = y(2); py <= y(4); ++py)
            for (int px = x(1); px <= x(3); ++px)
                w.setTemp(px, py, float(num(5, 20)));
        return true;
    }
    if (what == "charge" && n == 3) { w.charge(x(1), y(2)); return true; }
    if (what == "ignite" && n == 3) { w.ignite(x(1), y(2)); return true; }
    if (what == "explode" && n == 4) { w.explode(x(1), y(2), int(num(3, 5)), m_table->find("fire")); return true; }
    if (what == "tool" && n >= 5) {
        // tool <tool> <x> <y> <size> [times] [intense]
        Brush brush;
        if (!element(words[1], &brush.element))
            return false;
        brush.size = std::max(1, int(num(4, 5)));
        brush.intense = words.back() == "intense";
        brush.color = toRgb565(0x40a0ff);
        for (int i = std::max(1, int(num(5, 1))); i > 0; --i)
            brush.dab(w, x(2), y(3));
        return true;
    }
    if (what == "shot" && n >= 2) {
        if (!onShot || !onShot(w, words[1], int(num(2, 4)), n > 3 ? words[3] : "normal"))
            m_problem = "couldn't draw " + words[1];
        return m_problem.empty();
    }
    if (what == "print") {
        if (onPrint)
            onPrint(rest.substr(std::min(rest.size(), rest.find("print") + 6)));
        return true;
    }
    if (what == "count" || what == "ascii" || what == "probe") {
        if (!onPrint)
            return true;
        if (what == "probe" && n == 3) {
            const int px = x(1), py = y(2);
            if (!w.inside(px, py))
                return false;
            const Cell &c = w.cell(px, py);
            onPrint((*m_table)[c.id].key + " temp=" + number(c.temp) + " life=" + std::to_string(c.life) + " charge="
                    + std::to_string(c.charge) + (c.flags & Burning ? " burning" : ""));
        } else if (what == "count") {
            std::map<std::string, int> counts;
            for (const Cell &c : w.cells())
                if (c.id)
                    ++counts[(*m_table)[c.id].key];
            for (const auto &[key, amount] : counts)
                onPrint(key + " " + std::to_string(amount));
        } else {
            // One letter a cell, or a block of cells with `ascii 4`.
            const int block = std::max(1, int(num(1, 1)));
            for (int py = 0; py < w.height(); py += block) {
                std::string row;
                for (int px = 0; px < w.width(); px += block) {
                    const Element &e = (*m_table)[w.cell(px, py).id];
                    row += e.phase == Phase::Empty ? '.' : e.phase == Phase::Gas ? '~' : e.key[0];
                }
                onPrint(row);
            }
        }
        return true;
    }
    if (what == "expect")
        return expect(words);
    return false;
}

bool Script::expect(const std::vector<std::string> &words) {
    World &w = *m_world;
    const size_t n = words.size();
    ++m_expectations;
    // expect count <element|all> <op> <n>
    if (n == 5 && words[1] == "count") {
        const Id id = m_table->find(words[2]);
        if (!id && words[2] != "all") {
            m_problem = "no element called " + words[2];
            return false;
        }
        const int count = id ? w.count(id) : w.count();
        if (!compare(count, words[3], parseNumber(words[4])))
            m_problem = "expected " + words[2] + " " + words[3] + " " + words[4] + ", there are " + std::to_string(count);
        return true;
    }
    // expect at <x> <y> <element>
    if (n == 5 && words[1] == "at") {
        const int x = coordinate(words[2], false), y = coordinate(words[3], true);
        const std::string key = w.inside(x, y) ? (*m_table)[w.cell(x, y).id].key : "outside";
        if (key != words[4])
            m_problem = "expected " + words[4] + " at " + words[2] + " " + words[3] + ", found " + key;
        return true;
    }
    // expect temp <x> <y> <op> <degrees>
    if (n == 6 && words[1] == "temp") {
        const int x = coordinate(words[2], false), y = coordinate(words[3], true);
        if (!w.inside(x, y))
            return false;
        if (!compare(w.cell(x, y).temp, words[4], parseNumber(words[5])))
            m_problem = "expected temp " + words[4] + " " + words[5] + ", it is " + number(w.cell(x, y).temp);
        return true;
    }
    if (n == 4 && (words[1] == "lit" || words[1] == "dark")) {
        const int x = coordinate(words[2], false), y = coordinate(words[3], true);
        if (!w.inside(x, y))
            return false;
        if (bool(w.cell(x, y).flags & Lit) != (words[1] == "lit"))
            m_problem = "expected " + (*m_table)[w.cell(x, y).id].key + " at " + words[2] + " " + words[3] + " to be " + words[1];
        return true;
    }
    if (n == 2 && (words[1] == "awake" || words[1] == "asleep")) {
        if (w.awake() != (words[1] == "awake"))
            m_problem = "expected it to be " + words[1];
        return true;
    }
    return false;
}
