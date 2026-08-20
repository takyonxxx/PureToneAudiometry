#include "AudiometryEngine.h"

#include <QRandomGenerator>
#include <QDebug>

AudiometryEngine::AudiometryEngine(ToneGenerator* generator, QObject* parent)
    : QObject(parent)
    , m_gen(generator)
{
    m_freqs = testFrequencies();
    m_gapTimer.setSingleShot(true);
    m_windowTimer.setSingleShot(true);

    connect(&m_gapTimer, &QTimer::timeout, this, &AudiometryEngine::presentTone);
    connect(&m_windowTimer, &QTimer::timeout, this, [this]() {
        if (m_running && m_awaiting) {
            registerOutcome(false);
        }
    });
    connect(m_gen, &ToneGenerator::toneFinished, this, [this]() {
        if (m_running && m_awaiting) {
            m_windowTimer.start(kResponseGraceMs);
        }
    });
}

QVector<int> AudiometryEngine::testFrequencies()
{
    // Clinical order: 1 kHz first, high frequencies, then low frequencies.
    return {1000, 2000, 4000, 8000, 500, 250, 125};
}

void AudiometryEngine::start()
{
    m_gapTimer.stop();
    m_windowTimer.stop();
    m_results[0] = EarResult();
    m_results[1] = EarResult();
    m_ascendHits.clear();
    m_falseAlarms = 0;
    m_earIndex = 0;
    m_freqIndex = 0;
    m_level = kStartLevel;
    m_lastThreshold = -1;
    m_ascending = false;
    m_awaiting = false;
    m_running = true;

    emit progressChanged(0);
    emit earStarted(0);
    emit statusChanged(tr("Testing right ear."));
    scheduleNext();
}

void AudiometryEngine::abort()
{
    m_gapTimer.stop();
    m_windowTimer.stop();
    m_gen->stop();
    m_running = false;
    m_awaiting = false;
    emit statusChanged(tr("Test aborted."));
}

void AudiometryEngine::patientResponded()
{
    if (!m_running) {
        return;
    }
    if (m_awaiting) {
        m_windowTimer.stop();
        m_gen->stop();
        registerOutcome(true);
    } else {
        ++m_falseAlarms;
        qDebug() << "AudiometryEngine: false alarm, total" << m_falseAlarms;
    }
}

void AudiometryEngine::scheduleNext()
{
    if (!m_running) {
        return;
    }
    const int gapMs = QRandomGenerator::global()->bounded(1200, 3001);
    m_gapTimer.start(gapMs);
}

void AudiometryEngine::presentTone()
{
    if (!m_running) {
        return;
    }
    const int freq = m_freqs[m_freqIndex];
    const ToneGenerator::Channel ch = (m_earIndex == 0) ? ToneGenerator::Channel::Right
                                                        : ToneGenerator::Channel::Left;
    m_awaiting = true;
    emit stimulusStarted(m_earIndex, freq, m_level);
    m_gen->playTone(freq, double(m_level), ch, kToneMs);
}

void AudiometryEngine::registerOutcome(bool heard)
{
    m_awaiting = false;
    emit stimulusEnded();

    if (heard) {
        if (m_ascending || m_level == kMinLevel) {
            const int hits = ++m_ascendHits[m_level];
            if (hits >= 2) {
                completeFrequency(m_level, false);
                return;
            }
        }
        m_level = qMax(kMinLevel, m_level - 10);
        m_ascending = false;
    } else {
        if (m_level >= kMaxLevel) {
            completeFrequency(kMaxLevel, true);
            return;
        }
        m_level = qMin(kMaxLevel, m_level + 5);
        m_ascending = true;
    }
    scheduleNext();
}

void AudiometryEngine::completeFrequency(int thresholdDb, bool noResponse)
{
    const int freq = m_freqs[m_freqIndex];
    EarResult& res = m_results[m_earIndex];
    if (noResponse) {
        res.noResponse.insert(freq);
    } else {
        res.thresholds[freq] = thresholdDb;
        m_lastThreshold = thresholdDb;
    }
    emit frequencyCompleted(m_earIndex, freq, thresholdDb, noResponse);

    const int total = 2 * m_freqs.size();
    const int done = m_earIndex * m_freqs.size() + m_freqIndex + 1;
    emit progressChanged(done * 100 / total);

    ++m_freqIndex;
    if (m_freqIndex >= m_freqs.size()) {
        ++m_earIndex;
        m_freqIndex = 0;
        m_lastThreshold = -1;
        if (m_earIndex >= 2) {
            m_running = false;
            emit statusChanged(tr("Test completed."));
            emit finished();
            return;
        }
        emit earStarted(m_earIndex);
        emit statusChanged(tr("Testing left ear."));
    }

    m_ascendHits.clear();
    m_ascending = false;
    m_level = (m_lastThreshold > kStartLevel) ? m_lastThreshold : kStartLevel;
    scheduleNext();
}
