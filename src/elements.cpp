#include "elements.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <sstream>

#include "numbers.h"

namespace {

std::string trim(const std::string &text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos)
        return {};
    return text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}

std::vector<std::string> split(const std::string &text, char separator) {
    std::vector<std::string> parts;
    std::stringstream stream(text);
    for (std::string part; std::getline(stream, part, separator);)
        parts.push_back(trim(part));
    return parts;
}

std::vector<std::string> words(const std::string &text) {
    std::vector<std::string> parts;
    std::stringstream stream(text);
    for (std::string part; stream >> part;)
        parts.push_back(part);
    return parts;
}

uint32_t mix(uint32_t a, uint32_t b, float t) {
    uint32_t out = 0;
    for (int shift = 0; shift < 24; shift += 8) {
        const float x = float(a >> shift & 255), y = float(b >> shift & 255);
        out |= uint32_t(std::lround(x + (y - x) * t)) << shift;
    }
    return out;
}

const std::unordered_map<std::string, Phase> kPhases{
    {"solid", Phase::Solid}, {"powder", Phase::Powder}, {"liquid", Phase::Liquid},
    {"gas", Phase::Gas},     {"energy", Phase::Energy}, {"tool", Phase::Tool},
};

const std::unordered_map<std::string, Pattern> kPatterns{
    {"noise", Pattern::Noise}, {"brick", Pattern::Brick}, {"wood", Pattern::Wood}, {"bands", Pattern::Bands},
    {"check", Pattern::Check}, {"dots", Pattern::Dots},   {"age", Pattern::Age},   {"place", Pattern::Place},
};

const std::unordered_map<std::string, Act> kActs{
    {"ray", Act::Ray}, {"acid", Act::Acid}, {"seed", Act::Seed}, {"stem", Act::Stem}, {"tree", Act::Tree},
    {"spread", Act::Spread}, {"hang", Act::Hang}, {"kelp", Act::Kelp}, {"walk", Act::Walk}, {"hop", Act::Hop},
    {"fly", Act::Fly}, {"swim", Act::Swim}, {"crawl", Act::Crawl}, {"body", Act::Body}, {"head", Act::Head},
    {"clone", Act::Clone}, {"battery", Act::Battery}, {"heat", Act::Heat}, {"sensor", Act::Sensor},
    {"lamp", Act::Lamp}, {"fuse", Act::Fuse}, {"gate", Act::Gate}, {"portal_in", Act::PortalIn},
    {"portal_out", Act::PortalOut}, {"void", Act::Void}, {"emit", Act::Emit}, {"cloud", Act::Cloud},
    {"push", Act::Push}, {"mixer", Act::Mixer}, {"grinder", Act::Grinder}, {"goo", Act::Goo},
    {"snake", Act::Snake}, {"conway", Act::Conway}, {"hole", Act::Hole}, {"midas", Act::Midas},
    {"tornado", Act::Tornado}, {"bolt", Act::Bolt}, {"balloon", Act::Balloon}, {"rocket", Act::Rocket},
    {"eater", Act::Eater}, {"sponge", Act::Sponge}, {"magnet", Act::Magnet}, {"filler", Act::Filler},
    {"quake", Act::Quake}, {"wave", Act::Wave}, {"filter", Act::Filter}, {"pipe", Act::Pipe}, {"any", Act::Any},
    {"rise", Act::Rise}, {"mine", Act::Mine},
};

} // namespace

Id ElementTable::find(const std::string &key) const {
    const auto it = m_ids.find(key);
    return it == m_ids.end() ? kEmpty : it->second;
}

uint32_t ElementTable::tag(const std::string &name) const {
    const auto it = m_tags.find(name);
    return it == m_tags.end() ? 0 : it->second;
}

Id ElementTable::add(Element element) {
    const Id id = Id(m_all.size());
    m_ids[element.key] = id;
    m_all.push_back(std::move(element));
    return id;
}

void ElementTable::parse(const std::string &text, const std::string &source) {
    if (m_all.empty()) {
        Element empty;
        empty.key = "empty";
        empty.name = "Empty";
        empty.colors = {0};
        empty.density = 1.2f;
        add(empty);
    }

    struct Pending {
        Id id;
        int line;
        std::vector<std::string> props;
    };
    std::vector<Pending> pending;
    std::vector<std::pair<int, std::string>> reactionLines;
    int number = 0;
    auto fail = [&](int line, const std::string &message) {
        m_errors.push_back(source + ":" + std::to_string(line) + ": " + message);
    };

    std::stringstream stream(text);
    for (std::string line; std::getline(stream, line);) {
        ++number;
        // A comment starts the line, since colours have no '#' but tags do.
        line = trim(line);
        if (line.empty() || (line[0] == '#' && (line.size() == 1 || line[1] == ' ' || line[1] == '#')))
            continue;
        if (line.find(" = ") != std::string::npos && line.find('|') == std::string::npos) {
            reactionLines.emplace_back(number, line);
            continue;
        }
        const auto colon = line.find(':');
        const auto fields = colon == std::string::npos ? std::vector<std::string>()
                                                       : split(line.substr(colon + 1), '|');
        if (fields.size() < 4) {
            fail(number, "expected \"key: Name | category | phase | colours | properties\"");
            continue;
        }
        Element e;
        e.key = trim(line.substr(0, colon));
        e.name = fields[0];
        e.category = fields[1];
        const auto phase = kPhases.find(fields[2]);
        if (phase == kPhases.end()) {
            fail(number, "unknown phase " + fields[2]);
            continue;
        }
        e.phase = phase->second;
        for (const auto &color : words(fields[3]))
            e.colors.push_back(uint32_t(std::strtoul(color.c_str(), nullptr, 16)));
        if (e.colors.empty())
            e.colors.push_back(0xffffff);
        if (m_ids.count(e.key)) {
            fail(number, "there is already an element called " + e.key);
            continue;
        }
        // Room for the states each element may generate.
        if (m_all.size() + 4 >= size_t(kMaxElements)) {
            fail(number, "too many elements");
            break;
        }
        switch (e.phase) {
        case Phase::Gas: e.density = 1; e.opacity = 0.6f; e.hardness = 0; e.heatFlow = 0.2f; break;
        case Phase::Energy: e.density = 0.5f; e.hardness = 0; e.glow = 1; break;
        case Phase::Solid: e.density = 2500; e.hardness = 0.3f; break;
        case Phase::Powder: e.density = 1500; break;
        default: break;
        }

        const auto props = fields.size() > 4 ? words(fields[4]) : std::vector<std::string>();
        const Id id = add(e);
        pending.push_back({id, number, props});

        // States that weren't spelled out are generated beside the original,
        // so a metal only has to say where it melts.
        for (const auto &prop : props) {
            const auto equals = prop.find('=');
            const std::string name = prop.substr(0, equals);
            if (equals == std::string::npos || prop.find('>') != std::string::npos
                || (name != "melt" && name != "freeze" && name != "boil"))
                continue;
            Element state = m_all[id];
            const float at = float(parseNumber(prop.substr(equals + 1)));
            state.generated = true;
            state.pattern = Pattern::Noise;
            state.category = "states";
            if (name == "melt") {
                state.key = "molten_" + e.key;
                state.form = "molten";
                state.phase = Phase::Liquid;
                state.viscosity = 0.55f;
                state.hardness = 0.1f;
                state.temp = at + 120;
                state.coldAt = at - 10;
                state.coldTo = id;
                for (auto &color : state.colors)
                    color = mix(color, at > 500 ? 0xff6a1a : 0xffffff, at > 500 ? 0.55f : 0.12f);
            } else if (name == "freeze") {
                state.key = "frozen_" + e.key;
                state.form = "frozen";
                state.phase = Phase::Solid;
                state.density = 920;
                state.hardness = 0.15f;
                state.temp = at - 10;
                state.hotAt = at + 3;
                state.hotTo = id;
                for (auto &color : state.colors)
                    color = mix(color, 0xd8f0ff, 0.45f);
                state.colors.push_back(mix(state.colors[0], 0xffffff, 0.35f));
            } else {
                state.key = e.key + "_vapor";
                state.form = "vapor";
                state.phase = Phase::Gas;
                state.density = 0.9f;
                state.opacity = 0.5f;
                state.hardness = 0;
                state.temp = at + 20;
                state.coldAt = at - 8;
                state.coldTo = id;
                for (auto &color : state.colors)
                    color = mix(color, 0xffffff, 0.4f);
            }
            if (!m_ids.count(state.key))
                add(state);
        }
    }

    auto resolve = [&](const std::string &key, int line) -> Id {
        if (key == "." || key == "empty")
            return kEmpty;
        if (key == "_")
            return kSame;
        const auto it = m_ids.find(key);
        if (it == m_ids.end()) {
            fail(line, "unknown element " + key);
            return kEmpty;
        }
        return it->second;
    };

    for (const auto &[id, line, props] : pending) {
        Element e = m_all[id];
        for (const auto &prop : props) {
            const auto equals = prop.find('=');
            const std::string name = prop.substr(0, equals);
            std::string value = equals == std::string::npos ? "" : prop.substr(equals + 1), to;
            if (const auto arrow = value.find('>'); arrow != std::string::npos) {
                to = value.substr(arrow + 1);
                value = value.substr(0, arrow);
            }
            const float n = float(parseNumber(value));
            const auto list = split(value, ',');
            auto second = [&](float fallback) {
                return list.size() > 1 ? float(parseNumber(list[1])) : fallback;
            };
            if (name == "dens") e.density = n;
            else if (name == "visc") e.viscosity = n;
            else if (name == "cond") e.conducts = n;
            else if (name == "flow") e.heatFlow = n;
            else if (name == "hard") e.hardness = n;
            else if (name == "temp") e.temp = n;
            else if (name == "alpha") e.opacity = n;
            else if (name == "melt") { e.hotAt = n; e.hotTo = resolve(to.empty() ? "molten_" + e.key : to, line); }
            else if (name == "boil" || name == "hot") { e.hotAt = n; e.hotTo = resolve(to.empty() ? e.key + "_vapor" : to, line); }
            else if (name == "freeze" || name == "cold") { e.coldAt = n; e.coldTo = resolve(to.empty() ? "frozen_" + e.key : to, line); }
            else if (name == "burn") { e.burn = n; e.burnTime = int(second(120)); e.burnTo = to.empty() ? kEmpty : resolve(to, line); }
            else if (name == "flame") e.flame = resolve(value, line);
            else if (name == "life") { e.lifeMin = int(n); e.lifeMax = int(second(n)); e.lifeTo = to.empty() ? kEmpty : resolve(to, line); }
            else if (name == "glow") { e.glow = n; e.glowColor = list.size() > 1 ? uint32_t(std::strtoul(list[1].c_str(), nullptr, 16)) : 0; }
            else if (name == "boom") {
                e.boom = int(n);
                for (char c : list.size() > 1 ? list[1] : std::string("f"))
                    e.triggers |= c == 't' ? OnTouch : c == 'c' ? OnCharge : c == 'l' ? OnTimer : OnFire;
                e.boomFill = to.empty() ? m_ids.count("fire") ? m_ids["fire"] : kEmpty : resolve(to, line);
            }
            else if (name == "break") e.breakTo = resolve(value, line);
            else if (name == "zap") e.zapTo = resolve(value, line);
            else if (name == "pat") {
                const auto it = kPatterns.find(value);
                if (it == kPatterns.end()) fail(line, "unknown pattern " + value);
                else e.pattern = it->second;
            }
            else if (name == "act") {
                const auto parts = split(value, ',');
                const auto it = kActs.find(parts.empty() ? "" : parts[0]);
                if (it == kActs.end()) { fail(line, "unknown act " + value); continue; }
                e.act = it->second;
                for (size_t i = 1; i < parts.size(); ++i) {
                    std::string rest;
                    const float number = float(parseNumber(parts[i], &rest));
                    if (!rest.empty()) e.arg = resolve(parts[i], line);
                    else e.argN = number;
                }
            }
            else if (name == "tags") {
                for (const auto &tag : list) {
                    if (!m_tags.count(tag)) {
                        if (m_tags.size() >= 32) { fail(line, "too many tags"); break; }
                        m_tags[tag] = 1u << m_tags.size();
                    }
                    e.tags |= m_tags[tag];
                }
            }
            else if (name == "hidden") e.hidden = true;
            else fail(line, "unknown property " + name);
        }
        m_all[id] = e;
        // What an element is good at carries over into its generated states.
        for (const auto &key : {"molten_" + e.key, "frozen_" + e.key, e.key + "_vapor"}) {
            const auto it = m_ids.find(key);
            if (it == m_ids.end() || !m_all[it->second].generated)
                continue;
            Element &state = m_all[it->second];
            if (state.form == "molten") {
                state.density = e.density * 0.95f;
                state.conducts = e.conducts;
            } else if (state.form == "vapor") {
                state.burn = e.burn * 1.5f;
                state.burnTime = std::min(e.burnTime, 30);
            }
            state.heatFlow = e.heatFlow;
        }
    }

    // a + b = c + d : 0.2 >100 +50 charged
    for (const auto &[line, reaction] : reactionLines) {
        const auto equals = reaction.find(" = ");
        std::string right = reaction.substr(equals + 3), rules;
        if (const auto colon = right.find(':'); colon != std::string::npos) {
            rules = right.substr(colon + 1);
            right = right.substr(0, colon);
        }
        const auto from = split(reaction.substr(0, equals), '+'), to = split(right, '+');
        if (from.size() != 2 || to.size() != 2) {
            fail(line, "expected \"a + b = c + d : chance\"");
            continue;
        }
        Reaction r;
        bool bad = false;
        for (const auto &rule : words(rules)) {
            if (rule == "charged") r.charged = true;
            else if (rule[0] == '>') r.minTemp = float(parseNumber(rule.substr(1)));
            else if (rule[0] == '<') r.maxTemp = float(parseNumber(rule.substr(1)));
            else if (rule[0] == '+' || rule[0] == '-') r.heat = float(parseNumber(rule));
            else if (std::isdigit(static_cast<unsigned char>(rule[0]))) r.chance = float(parseNumber(rule));
            else { fail(line, "unknown rule " + rule); bad = true; }
        }
        auto side = [&](const std::string &name) {
            std::vector<Id> ids;
            if (name[0] == '#') {
                const uint32_t bit = tag(name.substr(1));
                if (!bit)
                    fail(line, "unknown tag " + name);
                for (size_t i = 1; i < m_all.size(); ++i)
                    if (m_all[i].tags & bit)
                        ids.push_back(Id(i));
            } else if (const Id id = resolve(name, line); id != kEmpty && id != kSame) {
                ids.push_back(id);
            }
            return ids;
        };
        if (bad || from[0].empty() || from[1].empty())
            continue;
        const Id first = resolve(to[0], line), second = resolve(to[1], line);
        for (const Id a : side(from[0])) {
            for (const Id b : side(from[1])) {
                if (a == b && from[0] != from[1])
                    continue;
                // Kept on the first element only: a pair is looked at from
                // both ends every tick, and both would double its speed.
                r.other = b;
                r.selfTo = first;
                r.otherTo = second;
                m_all[a].reactions.push_back(r);
                m_all[a].reactsWith.set(b);
            }
        }
    }
}
