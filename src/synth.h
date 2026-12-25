#pragma once

#include <QString>
#include <QStringList>

#include <atomic>
#include <cstdint>
#include <mutex>
#include <vector>

#include "world.h"

// Every sound, made up as it plays: square, triangle and noise voices for what
// happens once, and beds of crackle, trickle and hiss that follow how much
// fire, water and sand is moving. It is all run through a few bits and half
// the sample rate, which is where the console sound comes from.
class Synth {
public:
    static constexpr int kRate = 48000;

    static QStringList names();
    static bool writeWav(const QString &name, const QString &path, QString *error);

    // Called from the app's thread. Pan is 0 left to 1 right; pitch multiplies.
    bool play(const QString &name, float pan = 0.5f, float pitch = 1, float volume = 1);
    void listen(const Noise &noise, int width, int ticks);
    void hush(); // lets the beds fade out, for a pause
    void setVolume(float effects, float ambience);

    // Called from the audio thread: interleaved stereo.
    void render(float *samples, int frames);
    // Whether there has been nothing to hear for a while.
    bool silent() const { return m_quiet.load() > kRate / 2; }

private:
    enum class Wave : uint8_t { Square, Triangle, Sine, Noise };
    struct Voice {
        Wave wave = Wave::Square;
        float frequency = 440, slide = 0;   // octaves a second
        float duty = 0.5f;
        float attack = 0.002f, hold = 0.02f, decay = 0.1f;
        float volume = 0.3f;
        float step = 0, every = 0;          // an arpeggio: semitones, seconds
        float delay = 0;
        // as it plays
        float pan = 0.5f, phase = 0, time = 0, held = 0;
        int notes = 0;
    };
    struct Patch;
    static const std::vector<Patch> &patches();

    float noise() { return float(int32_t(m_rng.next())) / 2147483648.0f; }
    float bed(int kind, float level);

    std::mutex m_mutex;
    std::vector<Voice> m_incoming; // guarded by the mutex
    std::vector<Voice> m_voices;   // the audio thread's own
    std::atomic<float> m_target[Noise::Count] = {}, m_panTarget[Noise::Count] = {};
    std::atomic<float> m_effects{0.8f}, m_ambience{0.6f};
    std::atomic<int> m_quiet{kRate};
    float m_level[Noise::Count] = {}, m_pan[Noise::Count] = {0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f};
    float m_low[Noise::Count] = {}, m_band[Noise::Count] = {}, m_phase[Noise::Count] = {}, m_spark[Noise::Count] = {}, m_sparkPitch[Noise::Count] = {};
    float m_holdLeft = 0, m_holdRight = 0;
    int m_hold = 0;
    std::vector<float> m_echo = std::vector<float>(size_t(kRate) * 13 / 100 * 2, 0.0f);
    size_t m_echoAt = 0;
    Rng m_rng;
};
