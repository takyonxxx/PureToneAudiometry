#include "MainWindow.h"
#include "ToneGenerator.h"
#include "AudiometryEngine.h"
#include "AudiogramWidget.h"
#include "CalibrationDialog.h"
#include "ReportGenerator.h"

#include <QApplication>
#include <QMenuBar>
#include <QMenu>
#include <QMediaDevices>
#include <QComboBox>
#include <QLabel>
#include <QPushButton>
#include <QProgressBar>
#include <QCheckBox>
#include <QGroupBox>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QMessageBox>
#include <QFileDialog>
#include <QShortcut>
#include <QSettings>
#include <QActionGroup>
#include <QStandardPaths>
#include <QDateTime>
#include <QProcess>
#include <QDebug>

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
{
    m_generator = new ToneGenerator(this);
    m_engine = new AudiometryEngine(m_generator, this);

    buildUi();
    buildMenus();
    loadCalibration();
    refreshDevices();

    connect(m_engine, &AudiometryEngine::stimulusStarted, this, &MainWindow::onStimulusStarted);
    connect(m_engine, &AudiometryEngine::frequencyCompleted, this, &MainWindow::onFrequencyCompleted);
    connect(m_engine, &AudiometryEngine::finished, this, &MainWindow::onTestFinished);
    connect(m_engine, &AudiometryEngine::progressChanged, m_progress, &QProgressBar::setValue);
    connect(m_engine, &AudiometryEngine::statusChanged, m_statusLabel, &QLabel::setText);
    connect(m_engine, &AudiometryEngine::stimulusEnded, this, [this]() {
        m_falseLabel->setText(tr("False alarms: %1").arg(m_engine->falseAlarmCount()));
    });

    auto* spaceShortcut = new QShortcut(QKeySequence(Qt::Key_Space), this);
    connect(spaceShortcut, &QShortcut::activated, m_engine, &AudiometryEngine::patientResponded);

    setWindowTitle(tr("Pure Tone Audiometry"));
    resize(1100, 720);
}

void MainWindow::buildUi()
{
    auto* central = new QWidget(this);
    auto* mainLayout = new QHBoxLayout(central);

    // Left control panel
    auto* leftPanel = new QWidget(central);
    leftPanel->setFixedWidth(340);
    auto* leftLayout = new QVBoxLayout(leftPanel);
    leftLayout->setContentsMargins(0, 0, 0, 0);

    auto* patientGroup = new QGroupBox(tr("Patient"), leftPanel);
    auto* pl = new QHBoxLayout(patientGroup);
    m_patientLabel = new QLabel(tr("No patient selected"), patientGroup);
    m_patientLabel->setWordWrap(true);
    auto* editBtn = new QPushButton(tr("Edit..."), patientGroup);
    connect(editBtn, &QPushButton::clicked, this, &MainWindow::editPatient);
    pl->addWidget(m_patientLabel, 1);
    pl->addWidget(editBtn);
    leftLayout->addWidget(patientGroup);

    auto* devGroup = new QGroupBox(tr("Output Device"), leftPanel);
    auto* dl = new QVBoxLayout(devGroup);
    m_deviceCombo = new QComboBox(devGroup);
    auto* refreshBtn = new QPushButton(tr("Refresh"), devGroup);
    connect(refreshBtn, &QPushButton::clicked, this, &MainWindow::refreshDevices);
    connect(m_deviceCombo, &QComboBox::currentIndexChanged, this, &MainWindow::deviceChanged);
    auto* hint = new QLabel(tr("Select your Bluetooth headphones from the list."), devGroup);
    hint->setWordWrap(true);
    dl->addWidget(m_deviceCombo);
    dl->addWidget(refreshBtn);
    dl->addWidget(hint);
    leftLayout->addWidget(devGroup);

    auto* testGroup = new QGroupBox(tr("Test Control"), leftPanel);
    auto* tl = new QVBoxLayout(testGroup);
    m_startBtn = new QPushButton(tr("Start Test"), testGroup);
    m_stopBtn = new QPushButton(tr("Stop"), testGroup);
    m_stopBtn->setEnabled(false);
    m_progress = new QProgressBar(testGroup);
    m_progress->setRange(0, 100);
    m_statusLabel = new QLabel(QString(), testGroup);
    m_statusLabel->setWordWrap(true);
    m_hideCheck = new QCheckBox(tr("Hide stimulus details"), testGroup);
    m_hideCheck->setChecked(true);

    m_stimGroup = new QGroupBox(testGroup);
    auto* sf = new QFormLayout(m_stimGroup);
    m_earLabel = new QLabel(QStringLiteral("-"), m_stimGroup);
    m_freqLabel = new QLabel(QStringLiteral("-"), m_stimGroup);
    m_levelLabel = new QLabel(QStringLiteral("-"), m_stimGroup);
    sf->addRow(tr("Ear:"), m_earLabel);
    sf->addRow(tr("Frequency:"), m_freqLabel);
    sf->addRow(tr("Level:"), m_levelLabel);
    m_stimGroup->setVisible(false);
    connect(m_hideCheck, &QCheckBox::toggled, this, [this](bool hidden) {
        m_stimGroup->setVisible(!hidden && m_engine->isRunning());
    });

    m_falseLabel = new QLabel(tr("False alarms: %1").arg(0), testGroup);

    connect(m_startBtn, &QPushButton::clicked, this, &MainWindow::startTest);
    connect(m_stopBtn, &QPushButton::clicked, this, &MainWindow::stopTest);

    tl->addWidget(m_startBtn);
    tl->addWidget(m_stopBtn);
    tl->addWidget(m_progress);
    tl->addWidget(m_statusLabel);
    tl->addWidget(m_hideCheck);
    tl->addWidget(m_stimGroup);
    tl->addWidget(m_falseLabel);
    leftLayout->addWidget(testGroup);

    m_exportBtn = new QPushButton(tr("Export PDF Report"), leftPanel);
    m_exportBtn->setEnabled(false);
    connect(m_exportBtn, &QPushButton::clicked, this, &MainWindow::exportReport);
    leftLayout->addWidget(m_exportBtn);
    leftLayout->addStretch(1);

    // Right side: audiogram + big response button
    auto* rightPanel = new QWidget(central);
    auto* rl = new QVBoxLayout(rightPanel);
    rl->setContentsMargins(0, 0, 0, 0);
    m_audiogram = new AudiogramWidget(rightPanel);

    m_responseBtn = new QPushButton(tr("I HEARD THE TONE\n(Space / Left Click)"), rightPanel);
    m_responseBtn->setObjectName(QStringLiteral("responseButton"));
    m_responseBtn->setMinimumHeight(90);
    QFont bf = m_responseBtn->font();
    bf.setPointSize(14);
    bf.setBold(true);
    m_responseBtn->setFont(bf);
    m_responseBtn->setFocusPolicy(Qt::NoFocus);
    connect(m_responseBtn, &QPushButton::clicked, m_engine, &AudiometryEngine::patientResponded);

    rl->addWidget(m_audiogram, 1);
    rl->addWidget(m_responseBtn);

    mainLayout->addWidget(leftPanel);
    mainLayout->addWidget(rightPanel, 1);
    setCentralWidget(central);
}

void MainWindow::buildMenus()
{
    QMenu* fileMenu = menuBar()->addMenu(tr("&File"));
    fileMenu->addAction(tr("&New Test"), this, &MainWindow::newTest);
    fileMenu->addAction(tr("Export &PDF Report..."), this, &MainWindow::exportReport);
    fileMenu->addSeparator();
    fileMenu->addAction(tr("E&xit"), qApp, &QApplication::quit);

    QMenu* settingsMenu = menuBar()->addMenu(tr("&Settings"));
    settingsMenu->addAction(tr("&Calibration..."), this, &MainWindow::openCalibration);

    QMenu* langMenu = settingsMenu->addMenu(tr("&Language"));
    auto* group = new QActionGroup(this);
    QAction* trAct = langMenu->addAction(QStringLiteral("Türkçe"));
    QAction* enAct = langMenu->addAction(QStringLiteral("English"));
    trAct->setCheckable(true);
    enAct->setCheckable(true);
    group->addAction(trAct);
    group->addAction(enAct);

    QSettings settings;
    const QString lang = settings.value(QStringLiteral("ui/language"), QStringLiteral("tr")).toString();
    if (lang == QLatin1String("tr")) {
        trAct->setChecked(true);
    } else {
        enAct->setChecked(true);
    }
    connect(trAct, &QAction::triggered, this, [this]() { setLanguage(QStringLiteral("tr")); });
    connect(enAct, &QAction::triggered, this, [this]() { setLanguage(QStringLiteral("en")); });

    QMenu* helpMenu = menuBar()->addMenu(tr("&Help"));
    helpMenu->addAction(tr("&About..."), this, &MainWindow::showAbout);
    helpMenu->addAction(tr("&Safety Information..."), this, &MainWindow::showSafety);
}

void MainWindow::newTest()
{
    if (m_engine->isRunning()) {
        stopTest();
    }
    m_audiogram->clearResults();
    m_hasResults = false;
    m_exportBtn->setEnabled(false);
    m_progress->setValue(0);
    m_statusLabel->clear();
    m_falseLabel->setText(tr("False alarms: %1").arg(0));
    editPatient();
}

void MainWindow::editPatient()
{
    PatientDialog dlg(this);
    if (m_hasPatient) {
        dlg.setInfo(m_patient);
    }
    if (dlg.exec() == QDialog::Accepted) {
        m_patient = dlg.info();
        m_hasPatient = !m_patient.name.trimmed().isEmpty();
        updatePatientLabel();
    }
}

void MainWindow::updatePatientLabel()
{
    if (!m_hasPatient) {
        m_patientLabel->setText(tr("No patient selected"));
        return;
    }
    QString text = m_patient.name;
    if (m_patient.birthDate.isValid()) {
        text += QLatin1Char('\n') + m_patient.birthDate.toString(QStringLiteral("dd.MM.yyyy"));
    }
    m_patientLabel->setText(text);
}

void MainWindow::refreshDevices()
{
    m_deviceCombo->blockSignals(true);
    m_deviceCombo->clear();
    m_devices = QMediaDevices::audioOutputs();
    const QAudioDevice def = QMediaDevices::defaultAudioOutput();
    int defIndex = 0;
    for (int i = 0; i < m_devices.size(); ++i) {
        m_deviceCombo->addItem(m_devices[i].description());
        if (m_devices[i].id() == def.id()) {
            defIndex = i;
        }
    }
    m_deviceCombo->setCurrentIndex(defIndex);
    m_deviceCombo->blockSignals(false);
    deviceChanged(defIndex);
}

void MainWindow::deviceChanged(int index)
{
    if (index < 0 || index >= m_devices.size()) {
        return;
    }
    if (!m_engine->isRunning()) {
        m_generator->setOutputDevice(m_devices[index]);
    }
}

void MainWindow::startTest()
{
    if (m_engine->isRunning()) {
        return;
    }
    if (!m_hasPatient) {
        editPatient();
        if (!m_hasPatient) {
            return;
        }
    }
    const auto answer = QMessageBox::question(
        this, tr("Instructions"),
        tr("1. Put on your headphones in a quiet room.\n"
           "2. Set the system volume to a comfortable fixed level and do not change it during the test.\n"
           "3. Press the big button or the Space key whenever you hear a tone, even a very faint one.\n"
           "4. Each ear is tested separately; the test takes about 5-10 minutes.\n\n"
           "Start the test now?"),
        QMessageBox::Yes | QMessageBox::No);
    if (answer != QMessageBox::Yes) {
        return;
    }

    m_audiogram->clearResults();
    m_hasResults = false;
    m_exportBtn->setEnabled(false);
    m_falseLabel->setText(tr("False alarms: %1").arg(0));
    m_startBtn->setEnabled(false);
    m_stopBtn->setEnabled(true);
    m_deviceCombo->setEnabled(false);
    m_stimGroup->setVisible(!m_hideCheck->isChecked());
    m_engine->start();
}

void MainWindow::stopTest()
{
    m_engine->abort();
    m_startBtn->setEnabled(true);
    m_stopBtn->setEnabled(false);
    m_deviceCombo->setEnabled(true);
    m_stimGroup->setVisible(false);
}

void MainWindow::onStimulusStarted(int ear, int freqHz, int levelDb)
{
    m_earLabel->setText(ear == 0 ? tr("Right") : tr("Left"));
    m_freqLabel->setText(QStringLiteral("%1 Hz").arg(freqHz));
    m_levelLabel->setText(QStringLiteral("%1 dB HL").arg(levelDb));
}

void MainWindow::onFrequencyCompleted(int ear, int freqHz, int thresholdDb, bool noResponse)
{
    m_audiogram->setThreshold(ear, freqHz, thresholdDb, noResponse);
    m_falseLabel->setText(tr("False alarms: %1").arg(m_engine->falseAlarmCount()));
}

void MainWindow::onTestFinished()
{
    m_hasResults = true;
    m_startBtn->setEnabled(true);
    m_stopBtn->setEnabled(false);
    m_deviceCombo->setEnabled(true);
    m_exportBtn->setEnabled(true);
    m_stimGroup->setVisible(false);
    m_falseLabel->setText(tr("False alarms: %1").arg(m_engine->falseAlarmCount()));
    QMessageBox::information(this, tr("Test Finished"),
                             tr("Test completed. You can now export the PDF report."));
}

void MainWindow::exportReport()
{
    if (!m_hasResults) {
        QMessageBox::information(this, tr("Export PDF Report"), tr("No test results to export yet."));
        return;
    }
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    QString base = m_patient.name.simplified().replace(QLatin1Char(' '), QLatin1Char('_'));
    if (base.isEmpty()) {
        base = QStringLiteral("audiometry");
    }
    const QString suggested = dir + QLatin1Char('/') + base + QLatin1Char('_')
                              + QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmm"))
                              + QStringLiteral(".pdf");
    const QString path = QFileDialog::getSaveFileName(this, tr("Save Report"), suggested,
                                                      tr("PDF files (*.pdf)"));
    if (path.isEmpty()) {
        return;
    }
    const bool ok = ReportGenerator::writePdf(path, m_patient, m_engine->result(0),
                                              m_engine->result(1), m_audiogram,
                                              m_engine->falseAlarmCount(),
                                              m_deviceCombo->currentText());
    if (ok) {
        QMessageBox::information(this, tr("Export PDF Report"), tr("Report saved:\n%1").arg(path));
    } else {
        QMessageBox::warning(this, tr("Export PDF Report"), tr("Failed to write the report file."));
    }
}

void MainWindow::openCalibration()
{
    if (m_engine->isRunning()) {
        QMessageBox::information(this, tr("Calibration"),
                                 tr("Stop the current test before opening calibration."));
        return;
    }
    CalibrationDialog dlg(m_generator, this);
    dlg.exec();
    // Reload saved offsets in all cases: auditioning inside the dialog
    // applies temporary values to the generator, and on Cancel these
    // must be rolled back to the persisted ones.
    loadCalibration();
}

void MainWindow::loadCalibration()
{
    const QMap<int, double> offsets = CalibrationDialog::loadOffsets();
    for (auto it = offsets.constBegin(); it != offsets.constEnd(); ++it) {
        m_generator->setCalibrationOffset(it.key(), it.value());
    }
}

void MainWindow::setLanguage(const QString& code)
{
    QSettings settings;
    settings.setValue(QStringLiteral("ui/language"), code);
    settings.sync();

    const auto answer = QMessageBox::question(
        this, tr("Language Changed"),
        tr("The application must restart to apply the language change. Restart now?"),
        QMessageBox::Yes | QMessageBox::No);
    if (answer == QMessageBox::Yes) {
        if (m_engine->isRunning()) {
            m_engine->abort();
        }
        QProcess::startDetached(QCoreApplication::applicationFilePath(),
                                QCoreApplication::arguments().mid(1));
        qApp->quit();
    }
}

void MainWindow::showAbout()
{
    QMessageBox::about(this, tr("About"),
                       tr("PureToneAudiometry v1.0\n\n"
                          "Pure tone audiometry screening application using the modified "
                          "Hughson-Westlake procedure (down 10 dB / up 5 dB).\n\n"
                          "This is a screening tool, not a certified medical device."));
}

void MainWindow::showSafety()
{
    QMessageBox::information(this, tr("Safety Information"),
                             tr("- Maximum output is limited to 100 dB HL, but the actual sound "
                                "pressure depends on your headphones and system volume.\n"
                                "- Do not run the test at maximum system volume.\n"
                                "- Bluetooth adds latency (typically 100-300 ms); the response "
                                "window accounts for this.\n"
                                "- Some Bluetooth codecs attenuate very low and very high "
                                "frequencies, so 125 Hz and 8000 Hz results may be less reliable.\n"
                                "- For a medical diagnosis, consult an audiologist with calibrated "
                                "equipment."));
}
