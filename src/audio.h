#pragma once

#include <QObject>
#include <QTimer>

#include <memory>

#include "synth.h"

class QAudioSink;

// Connects the synthesizer to the speakers. The stream is opened by the first
// sound and closed again after a quiet spell, so a silent sandbox doesn't keep
// the sound card awake.
class Audio : public QObject {
    Q_OBJECT

public:
    explicit Audio(QObject *parent = nullptr);
    ~Audio() override;

    void play(const QString &name, float pan = 0.5f, float pitch = 1, float volume = 1);
    void listen(const Noise &noise, int width, int ticks);
    void hush() { m_synth.hush(); }
    void setVolume(float effects, float ambience);

private:
    void start();
    void stop();

    Synth m_synth;
    std::unique_ptr<QAudioSink> m_sink;
    QTimer m_idle;
    float m_effects = 0.8f, m_ambience = 0.6f;
};
