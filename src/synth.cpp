#include "synth.h"

#include <QFile>

#include <algorithm>
#include <cmath>
#include <cstring>

struct Synth::Patch {
    const char *name;
    std::vector<Voice> voices;
};

const std::vector<Synth::Patch> &Synth::patches() {
    using W = Wave;
    const auto v = [](W wave, float frequency, float slide, float duty, float hold, float decay, float volume, float step = 0,
                      float every = 0, float delay = 0, float attack = 0.002f) {
        Voice voice;
        voice.wave = wave; voice.frequency = frequency; voice.slide = slide; voice.duty = duty; voice.hold = hold;
        voice.decay = decay; voice.volume = volume; voice.step = step; voice.every = every; voice.delay = delay;
        voice.attack = attack;
        return voice;
    };
    static const std::vector<Patch> list{
        // the interface
        {"tap", {v(W::Square, 660, 0, 0.25f, 0.008f, 0.04f, 0.16f)}},
        {"select", {v(W::Triangle, 440, 0, 0.5f, 0.02f, 0.11f, 0.34f, 7, 0.04f), v(W::Square, 880, 0, 0.125f, 0.005f, 0.05f, 0.05f)}},
        {"open", {v(W::Square, 330, 0, 0.25f, 0.03f, 0.10f, 0.14f, 5, 0.045f)}},
        {"close", {v(W::Square, 587, 0, 0.25f, 0.03f, 0.08f, 0.14f, -5, 0.045f)}},
        {"on", {v(W::Square, 523, 0, 0.5f, 0.03f, 0.08f, 0.13f, 7, 0.05f)}},
        {"off", {v(W::Square, 523, 0, 0.5f, 0.03f, 0.08f, 0.13f, -7, 0.05f)}},
        {"pause", {v(W::Triangle, 392, 0, 0.5f, 0.05f, 0.12f, 0.36f, -5, 0.07f)}},
        {"resume", {v(W::Triangle, 294, 0, 0.5f, 0.05f, 0.12f, 0.36f, 5, 0.07f)}},
        {"undo", {v(W::Triangle, 520, -3, 0.5f, 0.03f, 0.12f, 0.34f)}},
        {"redo", {v(W::Triangle, 330, 3, 0.5f, 0.03f, 0.12f, 0.34f)}},
        {"clear", {v(W::Noise, 5200, -4, 0.5f, 0.10f, 0.35f, 0.22f), v(W::Square, 700, -4, 0.25f, 0.05f, 0.3f, 0.10f)}},
        {"save", {v(W::Square, 523, 0, 0.25f, 0.18f, 0.16f, 0.13f, 4, 0.07f), v(W::Triangle, 262, 0, 0.5f, 0.2f, 0.2f, 0.28f)}},
        {"shutter", {v(W::Noise, 9000, 0, 0.5f, 0.012f, 0.03f, 0.3f), v(W::Noise, 5000, 0, 0.5f, 0.015f, 0.05f, 0.3f, 0, 0, 0.08f)}},
        {"wrong", {v(W::Square, 155, -0.6f, 0.5f, 0.10f, 0.12f, 0.18f)}},
        {"hello", {v(W::Square, 262, 0, 0.25f, 0.32f, 0.3f, 0.12f, 5, 0.09f), v(W::Triangle, 131, 0, 0.5f, 0.35f, 0.4f, 0.32f),
                   v(W::Square, 1047, 0, 0.125f, 0.02f, 0.35f, 0.07f, 0, 0, 0.38f)}},
        // putting things down
        {"powder", {v(W::Noise, 3800, -1, 0.5f, 0.01f, 0.06f, 0.16f)}},
        {"solid", {v(W::Square, 150, -2, 0.5f, 0.01f, 0.06f, 0.16f), v(W::Noise, 1600, -2, 0.5f, 0.004f, 0.03f, 0.14f)}},
        {"liquid", {v(W::Sine, 420, 3.2f, 0.5f, 0.01f, 0.09f, 0.28f)}},
        {"gas", {v(W::Noise, 8000, 1, 0.5f, 0.03f, 0.13f, 0.07f, 0, 0, 0, 0.03f)}},
        {"energy", {v(W::Noise, 1500, 2, 0.5f, 0.02f, 0.10f, 0.20f), v(W::Square, 220, 2, 0.125f, 0.01f, 0.08f, 0.06f)}},
        {"creature", {v(W::Square, 740, 1.4f, 0.25f, 0.03f, 0.06f, 0.12f, 4, 0.05f)}},
        {"machine", {v(W::Square, 196, 0, 0.5f, 0.02f, 0.07f, 0.13f, 12, 0.03f)}},
        {"erase", {v(W::Noise, 6500, -3, 0.5f, 0.01f, 0.07f, 0.10f)}},
        // things that go off
        {"pop", {v(W::Noise, 2600, -5, 0.5f, 0.02f, 0.16f, 0.34f), v(W::Triangle, 170, -4, 0.5f, 0.02f, 0.14f, 0.4f)}},
        {"boom", {v(W::Noise, 1500, -3, 0.5f, 0.06f, 0.55f, 0.5f), v(W::Triangle, 110, -2.4f, 0.5f, 0.05f, 0.45f, 0.65f),
                  v(W::Square, 70, -2, 0.5f, 0.03f, 0.2f, 0.14f)}},
        {"nuke", {v(W::Noise, 900, -1.1f, 0.5f, 0.35f, 2.4f, 0.55f), v(W::Triangle, 74, -0.9f, 0.5f, 0.3f, 1.8f, 0.7f),
                  v(W::Noise, 5200, -2, 0.5f, 0.03f, 0.5f, 0.3f), v(W::Noise, 420, -0.4f, 0.5f, 0.6f, 2.6f, 0.4f, 0, 0, 0.35f, 0.3f)}},
        {"chirp", {v(W::Square, 1250, 2.4f, 0.25f, 0.015f, 0.05f, 0.07f, 3, 0.045f)}},
    };
    return list;
}

QStringList Synth::names() {
    QStringList names;
    for (const Patch &patch : patches())
        names << patch.name;
    return names << "fire" << "water" << "sand" << "fizz" << "zap";
}

bool Synth::play(const QString &name, float pan, float pitch, float volume) {
    for (const Patch &patch : patches()) {
        if (name != QLatin1String(patch.name))
            continue;
        const std::lock_guard lock(m_mutex);
        if (m_incoming.size() > 24)
            return true;
        for (Voice voice : patch.voices) {
            voice.pan = std::clamp(pan, 0.0f, 1.0f);
            voice.frequency *= pitch;
            voice.volume *= volume;
            m_incoming.push_back(voice);
        }
        m_quiet = 0;
        return true;
    }
    return false;
}

void Synth::listen(const Noise &noise, int width, int ticks) {
    // How much is a lot, for each kind; loudness grows with its square root.
    static constexpr float kFull[Noise::Count] = {260, 700, 900, 40, 120, 8};
    for (int kind = 0; kind < Noise::Count; ++kind) {
        const float amount = noise.level[kind] / float(std::max(1, ticks));
        m_target[kind] = amount > 0.05f ? std::min(1.0f, std::sqrt(amount / kFull[kind])) : 0.0f;
        if (noise.level[kind] > 0)
            m_panTarget[kind] = std::clamp(noise.across[kind] / noise.level[kind] / float(width), 0.0f, 1.0f);
        if (m_target[kind] > 0)
            m_quiet = 0;
    }
    int loudest = 0;
    float x = 0.5f;
    for (const auto &boom : noise.booms)
        if (boom.radius > loudest) {
            loudest = boom.radius;
            x = boom.x;
        }
    if (loudest)
        play(loudest >= 28 ? "nuke" : loudest >= 7 ? "boom" : "pop", 0.25f + x * 0.5f,
             std::clamp(12.0f / float(loudest + 2), 0.6f, 1.6f) * (0.9f + m_rng.unit() * 0.2f), std::min(1.0f, 0.4f + float(loudest) / 18));
}

void Synth::hush() {
    for (auto &target : m_target)
        target = 0;
}

void Synth::setVolume(float effects, float ambience) {
    m_effects = effects;
    m_ambience = ambience;
}

// One sample of a bed: something steady, and little events on top that come
// more often the more there is of it.
float Synth::bed(int kind, float level) {
    float &low = m_low[kind], &band = m_band[kind], &phase = m_phase[kind], &spark = m_spark[kind], &pitch = m_sparkPitch[kind];
    const auto event = [&](float perSecond) { return m_rng.unit() < perSecond / kRate; };
    switch (kind) {
    case Noise::Fire: {
        low += (noise() - low) * 0.012f;
        if (event(6 + level * 34)) spark = 0.3f + m_rng.unit() * 0.7f;
        spark *= 0.9955f;
        return low * 2.6f * level + noise() * spark * spark * 0.42f * std::min(1.0f, level * 2);
    }
    case Noise::Water: {
        band += (noise() - band) * 0.09f;
        low += (band - low) * 0.02f;
        if (event(3 + level * 16)) { spark = 1; pitch = 300 + m_rng.unit() * 620; }
        spark *= 0.9988f;
        phase += pitch * (1.6f - spark * 0.6f) / kRate;
        return (band - low) * 0.8f * level + std::sin(phase * 6.2832f) * spark * spark * 0.12f * std::min(1.0f, level * 2);
    }
    case Noise::Sand: {
        const float hiss = noise();
        low += (hiss - low) * 0.35f;
        return (hiss - low) * 0.17f * level;
    }
    case Noise::Fizz: {
        if (event(20 + level * 120)) { spark = 1; pitch = 1800 + m_rng.unit() * 3200; }
        spark *= 0.994f;
        phase += pitch / kRate;
        return (phase - std::floor(phase) < 0.5f ? 1.0f : -1.0f) * spark * 0.07f * level + noise() * 0.05f * level;
    }
    case Noise::Zap: {
        phase += (92 + 5 * noise()) / kRate;
        const float buzz = phase - std::floor(phase) < 0.18f ? 1.0f : -0.22f;
        if (event(8 + level * 30)) spark = 1;
        spark *= 0.993f;
        return (buzz * 0.10f + noise() * spark * 0.16f) * level;
    }
    default:
        if (event(level * 1.4f)) { spark = 1; pitch = 900 + m_rng.unit() * 1300; }
        spark *= 0.9992f;
        phase += pitch * (1 + (1 - spark) * 0.4f) / kRate;
        return (phase - std::floor(phase) < 0.25f ? 1.0f : -1.0f) * spark * spark * 0.05f;
    }
}

void Synth::render(float *samples, int frames) {
    // Never waits: if the app is adding a sound right now, it starts with the
    // next block.
    if (std::unique_lock lock(m_mutex, std::try_to_lock); lock) {
        for (const Voice &voice : m_incoming)
            if (m_voices.size() < 32)
                m_voices.push_back(voice);
        m_incoming.clear();
    }
    const float effects = m_effects, ambience = m_ambience;
    bool heard = !m_voices.empty();
    for (int frame = 0; frame < frames; ++frame) {
        float left = 0, right = 0;
        const auto add = [&](float sample, float pan) {
            left += sample * std::sqrt(1 - pan * 0.8f);
            right += sample * std::sqrt(0.2f + pan * 0.8f);
        };
        for (Voice &voice : m_voices) {
            if (voice.delay > 0) { voice.delay -= 1.0f / kRate; continue; }
            const float t = voice.time;
            voice.time += 1.0f / kRate;
            float envelope = t < voice.attack ? t / voice.attack
                : t < voice.attack + voice.hold ? 1 : 1 - (t - voice.attack - voice.hold) / voice.decay;
            if (envelope <= 0 && t > 0) { voice.volume = 0; continue; }
            envelope *= envelope;
            if (voice.every > 0 && voice.notes < 4 && t > voice.every * float(voice.notes + 1)) {
                // Up the steps, then an octave: the oldest trick in the cartridge.
                voice.frequency *= std::exp2((voice.notes % 2 ? 12 - voice.step : voice.step) / 12 * (voice.notes < 2 ? 1.0f : 0.0f));
                ++voice.notes;
            }
            voice.frequency *= std::exp2(voice.slide / kRate);
            const float before = voice.phase;
            voice.phase += voice.frequency / kRate;
            const float at = voice.phase - std::floor(voice.phase);
            float sample = 0;
            switch (voice.wave) {
            case Wave::Square: sample = at < voice.duty ? 1 : -1; break;
            case Wave::Triangle: sample = std::abs(at * 4 - 2) - 1; break;
            case Wave::Sine: sample = std::sin(at * 6.2832f); break;
            case Wave::Noise:
                if (std::floor(before) != std::floor(voice.phase))
                    voice.held = noise();
                sample = voice.held;
                break;
            }
            add(sample * envelope * voice.volume * effects, voice.pan);
        }
        for (int kind = 0; kind < Noise::Count; ++kind) {
            m_level[kind] += (m_target[kind].load(std::memory_order_relaxed) - m_level[kind]) * 0.0002f;
            m_pan[kind] += (m_panTarget[kind].load(std::memory_order_relaxed) - m_pan[kind]) * 0.0001f;
            if (m_level[kind] < 0.002f)
                continue;
            heard = true;
            add(bed(kind, m_level[kind]) * ambience, 0.25f + m_pan[kind] * 0.5f);
        }
        // Half the rate and 7 bits.
        if (m_hold++ % 2 == 0) {
            m_holdLeft = std::round(std::tanh(left) * 64) / 64;
            m_holdRight = std::round(std::tanh(right) * 64) / 64;
        }
        float &echoLeft = m_echo[m_echoAt], &echoRight = m_echo[m_echoAt + 1];
        const float outLeft = m_holdLeft + echoRight * 0.22f, outRight = m_holdRight + echoLeft * 0.22f;
        echoLeft = outLeft;
        echoRight = outRight;
        m_echoAt = (m_echoAt + 2) % m_echo.size();
        samples[frame * 2] = std::clamp(outLeft * 0.8f, -1.0f, 1.0f);
        samples[frame * 2 + 1] = std::clamp(outRight * 0.8f, -1.0f, 1.0f);
    }
    m_voices.erase(std::remove_if(m_voices.begin(), m_voices.end(), [](const Voice &voice) { return voice.volume <= 0; }), m_voices.end());
    if (heard)
        m_quiet = 0;
    else
        m_quiet += frames;
}

bool Synth::writeWav(const QString &name, const QString &path, QString *error) {
    static const QStringList beds{"fire", "water", "sand", "fizz", "zap"};
    Synth synth;
    const qsizetype kind = beds.indexOf(name);
    if (kind >= 0) {
        synth.m_target[kind] = 0.7f;
        synth.m_panTarget[kind] = 0.5f;
    } else if (!synth.play(name)) {
        *error = "no sound called " + name;
        return false;
    }
    std::vector<float> samples;
    while (samples.size() < size_t(kRate) * 2 * 3 && !(kind < 0 && synth.silent())) {
        samples.resize(samples.size() + 1024);
        synth.render(&samples[samples.size() - 1024], 512);
    }
    QByteArray data;
    const auto put = [&](quint32 value, int bytes) {
        for (int i = 0; i < bytes; ++i)
            data.append(char(value >> (8 * i) & 255));
    };
    const quint32 size = quint32(samples.size() * 2);
    data += "RIFF"; put(36 + size, 4); data += "WAVEfmt "; put(16, 4); put(1, 2); put(2, 2);
    put(kRate, 4); put(kRate * 4, 4); put(4, 2); put(16, 2); data += "data"; put(size, 4);
    for (const float sample : samples)
        put(quint32(qint16(sample * 32767)) & 0xffff, 2);
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size()) {
        *error = file.errorString();
        return false;
    }
    return true;
}
