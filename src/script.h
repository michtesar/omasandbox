#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "world.h"

// Scenes, tests and screenshots are written in one small language, a command
// a line (docs/scenes.md). It drives a World with no window and no clock, so
// the same script always gives the same picture.
class Script {
public:
    explicit Script(const ElementTable &table) : m_table(&table), m_world(new World(table, 240, 135)) {}

    // Runs to the end, or to the first line that can't be understood. A
    // failed `expect` is recorded and the script carries on.
    bool run(const std::string &text, const std::string &name);

    // Asks for a shape, width over height. A scene's `size` is then widened or
    // heightened to it, with its middle in the middle and its edges at the
    // edges, so it fills whatever window it is opened in.
    void setAspect(double aspect) { m_aspect = aspect; }

    World &world() { return *m_world; }
    const World &world() const { return *m_world; }
    const std::vector<std::string> &errors() const { return m_errors; }
    int expectations() const { return m_expectations; }

    // Set by whoever can: draw to a file, print a line, letters for `text`.
    std::function<bool(const World &, const std::string &file, int scale, const std::string &view)> onShot;
    std::function<void(const std::string &)> onPrint;
    std::function<std::vector<std::string>(const std::string &)> letters;

private:
    bool command(const std::vector<std::string> &words, const std::string &rest);
    bool expect(const std::vector<std::string> &words);
    // A coordinate: from the right or bottom when negative, a share of the
    // size with a % sign.
    int coordinate(const std::string &word, bool vertical) const;

    const ElementTable *m_table;
    std::unique_ptr<World> m_world;
    std::vector<std::string> m_errors;
    std::string m_problem;
    int m_expectations = 0;
    double m_aspect = 0;
    int m_width = 240, m_height = 135; // as the script knows them
};
