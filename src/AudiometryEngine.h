#pragma once

#include <QObject>
#include <QMap>
#include <QSet>
#include <QTimer>
#include <QVector>

#include "ToneGenerator.h"

// Modified Hughson-Westlake pure tone threshold search:
// heard -> level - 10 dB, not heard -> level + 5 dB.
// Threshold = lowest level answered on 2 ascending presentations.
class AudiometryEngine : public QObject
{
    Q_OBJECT
public:
    struct EarResult {
        QMap<int, int> thresholds;  // freqHz -> threshold dB HL
        QSet<int> noResponse;       // freqs with no response at max level
    };

    static constexpr int kMinLevel = -10;
    static constexpr int kMaxLevel = 100;
    static constexpr int kStartLevel = 40;
    static constexpr int kToneMs = 1500;
    static constexpr int kResponseGraceMs = 1200;

    explicit AudiometryEngine(ToneGenerator* generator, QObject* parent = nullptr);

    bool isRunning() const { return m_running; }
    EarResult result(int ear) const { return m_results[qBound(0, ear, 1)]; }
    int falseAlarmCount() const { return m_falseAlarms; }
    static QVector<int> testFrequencies();

public slots:
    void start();
    void abort();
    void patientResponded();

signals:
    void stimulusStarted(int ear, int freqHz, int levelDb);
    void stimulusEnded();
    void frequencyCompleted(int ear, int freqHz, int thresholdDb, bool noResponse);
    void earStarted(int ear);
    void progressChanged(int percent);
    void statusChanged(const QString& text);
    void finished();

private slots:
    void presentTone();

private:
    void scheduleNext();
    void registerOutcome(bool heard);
    void completeFrequency(int thresholdDb, bool noResponse);

    ToneGenerator* m_gen = nullptr;
    QTimer m_gapTimer;
    QTimer m_windowTimer;
    QVector<int> m_freqs;
    EarResult m_results[2];       // 0 = right, 1 = left
    QMap<int, int> m_ascendHits;  // level -> ascending responses at that level
    bool m_running = false;
    bool m_awaiting = false;
    bool m_ascending = false;
    int m_earIndex = 0;
    int m_freqIndex = 0;
    int m_level = kStartLevel;
    int m_lastThreshold = -1;
    int m_falseAlarms = 0;
};
