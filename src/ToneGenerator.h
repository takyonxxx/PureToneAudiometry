#pragma once

#include <QObject>
#include <QAudioDevice>
#include <QAudioSink>
#include <QBuffer>
#include <QByteArray>
#include <QMap>
#include <memory>

class ToneGenerator : public QObject
{
    Q_OBJECT
public:
    enum class Channel { Left, Right, Both };

    explicit ToneGenerator(QObject* parent = nullptr);
    ~ToneGenerator() override;

    void setOutputDevice(const QAudioDevice& device);
    QAudioDevice outputDevice() const { return m_device; }

    void setCalibrationOffset(int freqHz, double offsetDb);
    double calibrationOffset(int freqHz) const;

    void playTone(int freqHz, double levelDbHl, Channel channel, int durationMs);
    void stop();
    bool isPlaying() const;

signals:
    void toneStarted();
    void toneFinished();

private:
    QByteArray generateSamples(int freqHz, double amplitude, Channel channel, int durationMs) const;
    double levelToAmplitude(int freqHz, double levelDbHl) const;

    QAudioDevice m_device;
    std::unique_ptr<QAudioSink> m_sink;
    QBuffer m_buffer;
    QByteArray m_data;
    QMap<int, double> m_calibration;

    static constexpr int kSampleRate = 48000;
    static constexpr int kRampMs = 25;
};
