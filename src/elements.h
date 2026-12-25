#pragma once

#include <bitset>
#include <cstdint>
#include <limits>
#include <string>
#include <unordered_map>
#include <vector>

// What every element is made of. The table itself is text, data/elements.txt,
// so a new element is a line there and rarely needs code.

using Id = uint16_t;
constexpr Id kEmpty = 0;
// "Leave it as it is", for the outcome of a reaction.
constexpr Id kSame = 0xffff;
constexpr int kMaxElements = 1024;

enum class Phase : uint8_t { Empty, Solid, Powder, Liquid, Gas, Energy, Tool };

// Behaviour that goes beyond falling, flowing, burning and reacting.
enum class Act : uint8_t {
    None, Ray, Acid, Seed, Stem, Tree, Spread, Hang, Kelp, Walk, Hop, Fly, Swim, Crawl, Body, Head,
    Clone, Battery, Heat, Sensor, Lamp, Fuse, Gate, PortalIn, PortalOut, Void, Emit, Cloud, Push, Mixer,
    Grinder, Goo, Snake, Conway, Hole, Midas, Tornado, Bolt, Balloon, Rocket, Eater, Sponge, Magnet,
    Filler, Quake, Wave, Filter, Pipe, Any, Rise, Mine,
};

enum class Pattern : uint8_t { Noise, Brick, Wood, Bands, Check, Dots, Age, Place };

enum Trigger : uint8_t { OnTouch = 1, OnFire = 2, OnCharge = 4, OnTimer = 8 };

struct Reaction {
    Id other = 0, selfTo = kSame, otherTo = kSame;
    float chance = 1;
    float minTemp = -std::numeric_limits<float>::infinity();
    float maxTemp = std::numeric_limits<float>::infinity();
    float heat = 0;
    bool charged = false;
};

struct Element {
    std::string key;
    // The English name. A generated state (molten, frozen, vapor) keeps the
    // name of what it came from here and says which state it is in `form`.
    std::string name;
    std::string form;
    std::string category;
    Phase phase = Phase::Empty;
    Act act = Act::None;
    Pattern pattern = Pattern::Noise;
    std::vector<uint32_t> colors;

    float density = 1000;
    float viscosity = 0;  // 0 runs like water, 1 doesn't move
    float conducts = 0;   // chance a charge jumps into it
    float heatFlow = 0.4f;
    float hardness = 0.1f; // 1 survives anything
    float temp = std::numeric_limits<float>::quiet_NaN(); // NaN: the air's
    float hotAt = std::numeric_limits<float>::infinity();
    float coldAt = -std::numeric_limits<float>::infinity();
    Id hotTo = kEmpty, coldTo = kEmpty;

    float burn = 0; // chance to catch fire from a flame, per tick
    int burnTime = 0;
    Id burnTo = kEmpty;
    Id flame = kEmpty;

    int lifeMin = 0, lifeMax = 0;
    Id lifeTo = kEmpty;

    float glow = 0;
    uint32_t glowColor = 0;
    float opacity = 1;

    int boom = 0;
    uint8_t triggers = 0;
    Id boomFill = kEmpty;

    Id breakTo = kSame;
    Id zapTo = kSame;
    Id arg = kEmpty;
    float argN = 0;
    uint32_t tags = 0;
    bool hidden = false;
    bool generated = false;

    std::vector<Reaction> reactions;
    std::bitset<kMaxElements> reactsWith;
};

class ElementTable {
public:
    // Reads element and reaction lines; may be called again to add more, such
    // as the user's own. Problems are collected rather than thrown, so one bad
    // line in a mod costs that line only.
    void parse(const std::string &text, const std::string &source);

    const std::vector<Element> &all() const { return m_all; }
    const Element &operator[](Id id) const { return m_all[id]; }
    Id find(const std::string &key) const; // kEmpty when there is none
    bool has(const std::string &key) const { return m_ids.count(key) != 0; }
    uint32_t tag(const std::string &name) const;
    const std::vector<std::string> &errors() const { return m_errors; }

private:
    Id add(Element element);
    std::vector<Element> m_all;
    std::unordered_map<std::string, Id> m_ids;
    std::unordered_map<std::string, uint32_t> m_tags;
    std::vector<std::string> m_errors;
};
