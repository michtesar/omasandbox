#include "audio.h"

#include <QAudioDevice>
#include <QAudioSink>
#include <QMediaDevices>

Audio::Audio(QObject *parent) : QObject(parent) {
    m_idle.setInterval(1500);
    connect(&m_idle, &QTimer::timeout, this, [this] {
        if (m_synth.silent())
            stop();
    });
}

Audio::~Audio() { stop(); }

void Audio::start() {
    if (m_sink || (m_effects <= 0 && m_ambience <= 0) || qEnvironmentVariableIsSet("OMASANDBOX_SILENT"))
        return;
    const QAudioDevice device = QMediaDevices::defaultAudioOutput();
    if (device.isNull())
        return;
    QAudioFormat format;
    format.setSampleRate(Synth::kRate);
    format.setChannelCount(2);
    format.setSampleFormat(QAudioFormat::Float);
    m_sink = std::make_unique<QAudioSink>(device, format);
    m_sink->setBufferFrameCount(Synth::kRate / 25); // 40 ms
    m_sink->start([this](QSpan<float> samples) { m_synth.render(samples.data(), int(samples.size() / 2)); });
    m_idle.start();
}

void Audio::stop() {
    m_idle.stop();
    if (m_sink)
        m_sink->stop();
    m_sink.reset();
}

void Audio::play(const QString &name, float pan, float pitch, float volume) {
    if (m_effects <= 0)
        return;
    m_synth.play(name, pan, pitch, volume);
    start();
}

void Audio::listen(const Noise &noise, int width, int ticks) {
    m_synth.listen(noise, width, ticks);
    if (!m_sink && !m_synth.silent())
        start();
}

void Audio::setVolume(float effects, float ambience) {
    m_effects = effects;
    m_ambience = ambience;
    m_synth.setVolume(effects, ambience);
    if (effects <= 0 && ambience <= 0)
        stop();
}
