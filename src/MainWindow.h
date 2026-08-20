#pragma once

#include <QMainWindow>
#include <QAudioDevice>
#include <QList>

#include "PatientDialog.h"

class QComboBox;
class QLabel;
class QPushButton;
class QProgressBar;
class QCheckBox;
class QGroupBox;
class ToneGenerator;
class AudiometryEngine;
class AudiogramWidget;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);

private slots:
    void newTest();
    void editPatient();
    void refreshDevices();
    void deviceChanged(int index);
    void startTest();
    void stopTest();
    void exportReport();
    void openCalibration();
    void setLanguage(const QString& code);
    void showAbout();
    void showSafety();
    void onStimulusStarted(int ear, int freqHz, int levelDb);
    void onFrequencyCompleted(int ear, int freqHz, int thresholdDb, bool noResponse);
    void onTestFinished();

private:
    void buildUi();
    void buildMenus();
    void loadCalibration();
    void updatePatientLabel();

    ToneGenerator* m_generator = nullptr;
    AudiometryEngine* m_engine = nullptr;
    AudiogramWidget* m_audiogram = nullptr;
    PatientInfo m_patient;
    bool m_hasPatient = false;
    bool m_hasResults = false;
    QList<QAudioDevice> m_devices;

    QLabel* m_patientLabel = nullptr;
    QComboBox* m_deviceCombo = nullptr;
    QPushButton* m_startBtn = nullptr;
    QPushButton* m_stopBtn = nullptr;
    QPushButton* m_exportBtn = nullptr;
    QProgressBar* m_progress = nullptr;
    QLabel* m_statusLabel = nullptr;
    QCheckBox* m_hideCheck = nullptr;
    QGroupBox* m_stimGroup = nullptr;
    QLabel* m_earLabel = nullptr;
    QLabel* m_freqLabel = nullptr;
    QLabel* m_levelLabel = nullptr;
    QLabel* m_falseLabel = nullptr;
    QPushButton* m_responseBtn = nullptr;
};
