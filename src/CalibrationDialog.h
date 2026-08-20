#pragma once

#include <QDialog>
#include <QMap>
#include <QVector>

class QDoubleSpinBox;
class QSpinBox;
class QComboBox;
class QLabel;
class QPushButton;
class ToneGenerator;

class CalibrationDialog : public QDialog
{
    Q_OBJECT
public:
    explicit CalibrationDialog(ToneGenerator* generator, QWidget* parent = nullptr);

    static QMap<int, double> loadOffsets();
    static QMap<int, double> defaultOffsets();

protected:
    void accept() override;
    void reject() override;

private slots:
    void playFrequency(int freqHz);
    void toggleAutoCalibration();
    void heardCurrent();
    void resetToDefaults();

private:
    void startAutoCalibration();
    void stopAutoCalibration();
    void playNextBeep();
    void advanceToNextFrequency();
    int currentAutoFrequency() const;

    ToneGenerator* m_generator = nullptr;
    QMap<int, QDoubleSpinBox*> m_spins;
    QSpinBox* m_levelSpin = nullptr;
    QComboBox* m_earCombo = nullptr;
    QLabel* m_statusLabel = nullptr;
    QPushButton* m_autoBtn = nullptr;
    QPushButton* m_hearBtn = nullptr;
    QVector<QPushButton*> m_playButtons;

    // Auto calibration state
    bool m_autoRunning = false;
    int m_autoFreqIndex = 0;
    int m_autoLevel = -10;
    int m_runId = 0;          // invalidates pending timer callbacks after stop
    QVector<int> m_autoFreqs;
};
