#include "ToneGenerator.h"

#include <QAudioFormat>
#include <QMediaDevices>
#include <QtMath>
#include <QDebug>

ToneGenerator::ToneGenerator(QObject* parent)
    : QObject(parent)
{
    m_device = QMediaDevices::defaultAudioOutput();
}

ToneGenerator::~ToneGenerator()
{
    stop();
}

void ToneGenerator::setOutputDevice(const QAudioDevice& device)
{
    stop();
    m_sink.reset();
    m_device = device;
    qDebug() << "ToneGenerator: output device set to" << device.description();
}

void ToneGenerator::setCalibrationOffset(int freqHz, double offsetDb)
{
    m_calibration[freqHz] = offsetDb;
}

double ToneGenerator::calibrationOffset(int freqHz) const
{
    return m_calibration.value(freqHz, 0.0);
}

double ToneGenerator::levelToAmplitude(int freqHz, double levelDbHl) const
{
    // 100 dB HL maps to digital full scale. Real SPL depends on the headphone
    // and the system volume; per-frequency calibration offsets refine this.
    const double db = levelDbHl + calibrationOffset(freqHz);
    const double amp = qPow(10.0, (db - 100.0) / 20.0);
    return qBound(0.0, amp, 1.0);
}

QByteArray ToneGenerator::generateSamples(int freqHz, double amplitude, Channel channel, int durationMs) const
{
    const int frames = kSampleRate * durationMs / 1000;
    const int rampFrames = qMax(1, kSampleRate * kRampMs / 1000);

    QByteArray out;
    out.resize(frames * 2 * int(sizeof(qint16)));
    qint16* p = reinterpret_cast<qint16*>(out.data());

    for (int i = 0; i < frames; ++i) {
        const double t = double(i) / double(kSampleRate);
        double env = 1.0;
        if (i < rampFrames) {
            env = 0.5 * (1.0 - qCos(M_PI * double(i) / double(rampFrames)));
        } else if (i >= frames - rampFrames) {
            env = 0.5 * (1.0 - qCos(M_PI * double(frames - 1 - i) / double(rampFrames)));
        }
        const double s = amplitude * env * qSin(2.0 * M_PI * double(freqHz) * t);
        const qint16 v = qint16(qBound(-1.0, s, 1.0) * 32767.0);
        p[2 * i]     = (channel == Channel::Right) ? qint16(0) : v; // left channel
        p[2 * i + 1] = (channel == Channel::Left)  ? qint16(0) : v; // right channel
    }
    return out;
}

void ToneGenerator::playTone(int freqHz, double levelDbHl, Channel channel, int durationMs)
{
    stop();
    m_sink.reset();

    QAudioFormat fmt;
    fmt.setSampleRate(kSampleRate);
    fmt.setChannelCount(2);
    fmt.setSampleFormat(QAudioFormat::Int16);

    if (!m_device.isFormatSupported(fmt)) {
        qDebug() << "ToneGenerator: Int16 stereo 48k not supported by device, trying anyway";
    }

    m_data = generateSamples(freqHz, levelToAmplitude(freqHz, levelDbHl), channel, durationMs);
    m_buffer.setData(m_data);
    m_buffer.open(QIODevice::ReadOnly);

    m_sink = std::make_unique<QAudioSink>(m_device, fmt);
    connect(m_sink.get(), &QAudioSink::stateChanged, this, [this](QAudio::State state) {
        if (state == QAudio::IdleState) {
            if (m_sink) {
                m_sink->stop();
            }
            if (m_buffer.isOpen()) {
                m_buffer.close();
            }
            emit toneFinished();
        }
    });

    m_sink->start(&m_buffer);
    emit toneStarted();
}

void ToneGenerator::stop()
{
    if (m_sink) {
        m_sink->stop();
    }
    if (m_buffer.isOpen()) {
        m_buffer.close();
    }
}

bool ToneGenerator::isPlaying() const
{
    return m_sink && m_sink->state() == QAudio::ActiveState;
}
