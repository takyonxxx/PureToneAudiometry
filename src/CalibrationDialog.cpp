#include "CalibrationDialog.h"
#include "AudiometryEngine.h"
#include "ToneGenerator.h"

#include <QDoubleSpinBox>
#include <QSpinBox>
#include <QComboBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QFormLayout>
#include <QLabel>
#include <QPushButton>
#include <QSettings>
#include <QShortcut>
#include <QTimer>
#include <algorithm>

namespace
{
constexpr int kBeepMs = 300;
constexpr int kBeepPeriodMs = 650;   // beep + gap
constexpr int kStepDb = 5;
constexpr int kStartDb = -10;
constexpr int kMaxDb = 100;
constexpr int kNextFreqPauseMs = 900;
} // namespace

CalibrationDialog::CalibrationDialog(ToneGenerator* generator, QWidget* parent)
    : QDialog(parent)
    , m_generator(generator)
{
    setWindowTitle(tr("Calibration"));
    setModal(true);

    auto* info = new QLabel(tr("Set your system and headphone volume to a fixed level and keep it "
                               "constant. These per-frequency offsets (dB) fine-tune the output so "
                               "that 0 dB HL roughly matches the normal hearing threshold. Use the "
                               "Play button to audition each frequency with the current offset "
                               "applied."),
                            this);
    info->setWordWrap(true);

    auto* levelForm = new QFormLayout;
    m_levelSpin = new QSpinBox(this);
    m_levelSpin->setRange(-10, 100);
    m_levelSpin->setSingleStep(5);
    m_levelSpin->setValue(30);
    m_levelSpin->setSuffix(QStringLiteral(" dB HL"));
    levelForm->addRow(tr("Test level:"), m_levelSpin);

    m_earCombo = new QComboBox(this);
    m_earCombo->addItem(tr("Both"));
    m_earCombo->addItem(tr("Right"));
    m_earCombo->addItem(tr("Left"));
    levelForm->addRow(tr("Ear:"), m_earCombo);

    QVector<int> freqs = AudiometryEngine::testFrequencies();
    std::sort(freqs.begin(), freqs.end());
    m_autoFreqs = freqs;

    const QMap<int, double> saved = loadOffsets();

    auto* grid = new QGridLayout;
    int row = 0;
    for (int freq : freqs) {
        auto* label = new QLabel(QStringLiteral("%1 Hz").arg(freq), this);

        auto* spin = new QDoubleSpinBox(this);
        spin->setRange(-40.0, 40.0);
        spin->setDecimals(1);
        spin->setSingleStep(1.0);
        spin->setSuffix(QStringLiteral(" dB"));
        spin->setValue(saved.value(freq, 0.0));
        m_spins[freq] = spin;

        auto* playBtn = new QPushButton(tr("Play"), this);
        playBtn->setEnabled(m_generator != nullptr);
        connect(playBtn, &QPushButton::clicked, this, [this, freq]() { playFrequency(freq); });
        m_playButtons.append(playBtn);

        grid->addWidget(label, row, 0);
        grid->addWidget(spin, row, 1);
        grid->addWidget(playBtn, row, 2);
        ++row;
    }

    // --- One-button automatic calibration ---
    auto* autoInfo = new QLabel(tr("Auto Calibrate requires a listener with known NORMAL hearing. "
                                   "Each frequency starts silent and rises step by step; press the "
                                   "button (or Space) the moment you hear the tone. The offsets are "
                                   "then set so that this level corresponds to 0 dB HL."),
                                this);
    autoInfo->setWordWrap(true);

    m_autoBtn = new QPushButton(tr("Auto Calibrate"), this);
    m_autoBtn->setEnabled(m_generator != nullptr);
    connect(m_autoBtn, &QPushButton::clicked, this, &CalibrationDialog::toggleAutoCalibration);

    m_hearBtn = new QPushButton(tr("I HEAR IT (Space)"), this);
    m_hearBtn->setEnabled(false);
    m_hearBtn->setMinimumHeight(48);
    m_hearBtn->setFocusPolicy(Qt::NoFocus);
    connect(m_hearBtn, &QPushButton::clicked, this, &CalibrationDialog::heardCurrent);

    auto* spaceShortcut = new QShortcut(QKeySequence(Qt::Key_Space), this);
    connect(spaceShortcut, &QShortcut::activated, this, &CalibrationDialog::heardCurrent);

    m_statusLabel = new QLabel(QString(), this);
    m_statusLabel->setWordWrap(true);

    auto* okBtn = new QPushButton(tr("OK"), this);
    auto* cancelBtn = new QPushButton(tr("Cancel"), this);
    auto* resetBtn = new QPushButton(tr("Reset to Defaults"), this);
    okBtn->setDefault(true);
    connect(okBtn, &QPushButton::clicked, this, &CalibrationDialog::accept);
    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);
    connect(resetBtn, &QPushButton::clicked, this, &CalibrationDialog::resetToDefaults);

    auto* buttons = new QHBoxLayout;
    buttons->addWidget(resetBtn);
    buttons->addStretch(1);
    buttons->addWidget(okBtn);
    buttons->addWidget(cancelBtn);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(info);
    layout->addLayout(levelForm);
    layout->addLayout(grid);
    layout->addWidget(autoInfo);
    layout->addWidget(m_autoBtn);
    layout->addWidget(m_hearBtn);
    layout->addWidget(m_statusLabel);
    layout->addLayout(buttons);

    resize(420, 640);
}

void CalibrationDialog::playFrequency(int freqHz)
{
    if (!m_generator || m_autoRunning) {
        return;
    }
    // Apply the offset currently shown in the dialog so the audition
    // reflects exactly what the test would play.
    m_generator->stop();
    m_generator->setCalibrationOffset(freqHz, m_spins.value(freqHz)->value());

    ToneGenerator::Channel channel = ToneGenerator::Channel::Both;
    if (m_earCombo->currentIndex() == 1) {
        channel = ToneGenerator::Channel::Right;
    } else if (m_earCombo->currentIndex() == 2) {
        channel = ToneGenerator::Channel::Left;
    }
    m_generator->playTone(freqHz, m_levelSpin->value(), channel, 1000);
}

int CalibrationDialog::currentAutoFrequency() const
{
    if (m_autoFreqIndex < 0 || m_autoFreqIndex >= m_autoFreqs.size()) {
        return 0;
    }
    return m_autoFreqs[m_autoFreqIndex];
}

void CalibrationDialog::toggleAutoCalibration()
{
    if (m_autoRunning) {
        stopAutoCalibration();
        m_statusLabel->setText(tr("Auto calibration stopped."));
    } else {
        startAutoCalibration();
    }
}

void CalibrationDialog::startAutoCalibration()
{
    if (!m_generator) {
        return;
    }
    m_autoRunning = true;
    ++m_runId;
    m_autoFreqIndex = 0;
    m_autoLevel = kStartDb;

    m_autoBtn->setText(tr("Stop"));
    m_hearBtn->setEnabled(true);
    for (QPushButton* btn : m_playButtons) {
        btn->setEnabled(false);
    }
    m_statusLabel->setText(tr("Listen: %1 Hz - press the button as soon as you hear the tone.")
                               .arg(currentAutoFrequency()));
    playNextBeep();
}

void CalibrationDialog::stopAutoCalibration()
{
    m_autoRunning = false;
    ++m_runId;   // invalidate pending singleShot callbacks
    if (m_generator) {
        m_generator->stop();
    }
    m_autoBtn->setText(tr("Auto Calibrate"));
    m_hearBtn->setEnabled(false);
    for (QPushButton* btn : m_playButtons) {
        btn->setEnabled(m_generator != nullptr);
    }
}

void CalibrationDialog::playNextBeep()
{
    if (!m_autoRunning) {
        return;
    }
    const int freq = currentAutoFrequency();
    if (freq <= 0) {
        stopAutoCalibration();
        return;
    }
    if (m_autoLevel > kMaxDb) {
        // Never heard: keep the existing offset for this frequency.
        m_statusLabel->setText(tr("No response at %1 Hz - offset unchanged.").arg(freq));
        advanceToNextFrequency();
        return;
    }

    m_generator->stop();
    m_generator->setCalibrationOffset(freq, m_spins.value(freq)->value());

    ToneGenerator::Channel channel = ToneGenerator::Channel::Both;
    if (m_earCombo->currentIndex() == 1) {
        channel = ToneGenerator::Channel::Right;
    } else if (m_earCombo->currentIndex() == 2) {
        channel = ToneGenerator::Channel::Left;
    }
    m_generator->playTone(freq, m_autoLevel, channel, kBeepMs);

    const int runId = m_runId;
    QTimer::singleShot(kBeepPeriodMs, this, [this, runId]() {
        if (runId != m_runId || !m_autoRunning) {
            return;
        }
        m_autoLevel += kStepDb;
        playNextBeep();
    });
}

void CalibrationDialog::heardCurrent()
{
    if (!m_autoRunning) {
        return;
    }
    const int freq = currentAutoFrequency();
    if (freq <= 0) {
        return;
    }
    ++m_runId;   // cancel the pending next-beep callback
    m_generator->stop();

    // The listener first heard the tone at m_autoLevel (with the current
    // offset already applied). Shift the offset so that this perceived
    // threshold becomes 0 dB HL.
    QDoubleSpinBox* spin = m_spins.value(freq);
    const double newOffset = qBound(-40.0, spin->value() + double(m_autoLevel), 40.0);
    spin->setValue(newOffset);

    advanceToNextFrequency();
}

void CalibrationDialog::advanceToNextFrequency()
{
    ++m_autoFreqIndex;
    if (m_autoFreqIndex >= m_autoFreqs.size()) {
        stopAutoCalibration();
        m_statusLabel->setText(tr("Auto calibration finished. Check the offsets and press OK to save."));
        return;
    }
    m_autoLevel = kStartDb;
    m_statusLabel->setText(tr("Listen: %1 Hz - press the button as soon as you hear the tone.")
                               .arg(currentAutoFrequency()));
    const int runId = ++m_runId;
    QTimer::singleShot(kNextFreqPauseMs, this, [this, runId]() {
        if (runId != m_runId || !m_autoRunning) {
            return;
        }
        playNextBeep();
    });
}

// Factory defaults measured with JBL TUNE510BT headphones and a
// normal-hearing listener (ascending sweep, then corrected against a
// full Hughson-Westlake self test).
QMap<int, double> CalibrationDialog::defaultOffsets()
{
    return {
        {125, 30.0}, {250, 30.0}, {500, 10.0}, {1000, 15.0},
        {2000, 10.0}, {4000, 10.0}, {8000, 15.0},
    };
}

QMap<int, double> CalibrationDialog::loadOffsets()
{
    QMap<int, double> out;
    QSettings settings;
    const QMap<int, double> defaults = defaultOffsets();
    const QVector<int> freqs = AudiometryEngine::testFrequencies();
    for (int freq : freqs) {
        out[freq] = settings.value(QStringLiteral("calibration/offset_%1").arg(freq),
                                   defaults.value(freq, 0.0)).toDouble();
    }
    return out;
}

void CalibrationDialog::resetToDefaults()
{
    if (m_autoRunning) {
        stopAutoCalibration();
    }
    const QMap<int, double> defaults = defaultOffsets();
    for (auto it = m_spins.constBegin(); it != m_spins.constEnd(); ++it) {
        it.value()->setValue(defaults.value(it.key(), 0.0));
    }
    m_statusLabel->setText(tr("Offsets reset to factory defaults. Press OK to save."));
}

void CalibrationDialog::accept()
{
    stopAutoCalibration();
    QSettings settings;
    for (auto it = m_spins.constBegin(); it != m_spins.constEnd(); ++it) {
        settings.setValue(QStringLiteral("calibration/offset_%1").arg(it.key()),
                          it.value()->value());
    }
    QDialog::accept();
}

void CalibrationDialog::reject()
{
    stopAutoCalibration();
    QDialog::reject();
}
