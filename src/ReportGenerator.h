#pragma once

#include <QString>
#include <QCoreApplication>

#include "AudiometryEngine.h"
#include "PatientDialog.h"

class AudiogramWidget;

class ReportGenerator
{
    Q_DECLARE_TR_FUNCTIONS(ReportGenerator)
public:
    static bool writePdf(const QString& path,
                         const PatientInfo& patient,
                         const AudiometryEngine::EarResult& rightEar,
                         const AudiometryEngine::EarResult& leftEar,
                         const AudiogramWidget* audiogram,
                         int falseAlarms,
                         const QString& deviceName);

    static double pta(const AudiometryEngine::EarResult& result);
    static QString classify(double ptaDb);
};
