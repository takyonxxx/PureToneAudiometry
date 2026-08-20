#include "ReportGenerator.h"

#include <climits>
#include <cmath>
#include <limits>
#include "AudiogramWidget.h"

#include <QPdfWriter>
#include <QPainter>
#include <QPageSize>
#include <QPageLayout>
#include <QDate>
#include <QDateTime>
#include <algorithm>

double ReportGenerator::pta(const AudiometryEngine::EarResult& result)
{
    static const int kPtaFreqs[] = {500, 1000, 2000, 4000};
    double sum = 0.0;
    int n = 0;
    for (int freq : kPtaFreqs) {
        if (result.thresholds.contains(freq)) {
            sum += double(result.thresholds.value(freq));
            ++n;
        } else if (result.noResponse.contains(freq)) {
            sum += 105.0;  // no response counted as max + 5
            ++n;
        }
    }
    return (n > 0) ? (sum / n) : std::numeric_limits<double>::quiet_NaN();
}

QString ReportGenerator::classify(double ptaDb)
{
    if (std::isnan(ptaDb)) {
        return QString();
    }
    if (ptaDb <= 25.0) return tr("Normal hearing");
    if (ptaDb <= 40.0) return tr("Mild hearing loss");
    if (ptaDb <= 55.0) return tr("Moderate hearing loss");
    if (ptaDb <= 70.0) return tr("Moderately severe hearing loss");
    if (ptaDb <= 90.0) return tr("Severe hearing loss");
    return tr("Profound hearing loss");
}

bool ReportGenerator::writePdf(const QString& path,
                               const PatientInfo& patient,
                               const AudiometryEngine::EarResult& rightEar,
                               const AudiometryEngine::EarResult& leftEar,
                               const AudiogramWidget* audiogram,
                               int falseAlarms,
                               const QString& deviceName)
{
    QPdfWriter writer(path);
    writer.setPageSize(QPageSize(QPageSize::A4));
    writer.setResolution(300);
    writer.setPageMargins(QMarginsF(15.0, 12.0, 15.0, 12.0), QPageLayout::Millimeter);

    QPainter p;
    if (!p.begin(&writer)) {
        return false;
    }

    const double w = double(writer.width());
    double y = 0.0;

    QFont titleFont = p.font();
    titleFont.setPointSize(15);
    titleFont.setBold(true);
    QFont normalFont = p.font();
    normalFont.setPointSize(10);
    normalFont.setBold(false);
    QFont smallFont = p.font();
    smallFont.setPointSize(8);
    smallFont.setBold(false);

    p.setFont(titleFont);
    p.drawText(QRectF(0.0, y, w, 180.0), Qt::AlignHCenter | Qt::AlignVCenter,
               tr("PURE TONE AUDIOMETRY REPORT"));
    y += 200.0;

    p.setFont(normalFont);
    const double lh = 68.0;
    auto line = [&](const QString& label, const QString& value) {
        p.drawText(QRectF(0.0, y, w, lh), Qt::AlignLeft | Qt::AlignVCenter,
                   label.isEmpty() ? value : (label + QLatin1Char(' ') + value));
        y += lh;
    };

    line(tr("Patient name:"), patient.name);
    if (patient.birthDate.isValid()) {
        line(tr("Birth date:"), patient.birthDate.toString(QStringLiteral("dd.MM.yyyy")));
        int age = QDate::currentDate().year() - patient.birthDate.year();
        if (QDate::currentDate() < patient.birthDate.addYears(age)) {
            --age;
        }
        line(tr("Age:"), QString::number(age));
    }
    if (!patient.gender.isEmpty()) {
        line(tr("Gender:"), patient.gender);
    }
    line(tr("Test date:"), QDateTime::currentDateTime().toString(QStringLiteral("dd.MM.yyyy HH:mm")));
    line(tr("Output device:"), deviceName);
    line(QString(), tr("Method: Modified Hughson-Westlake (down 10 dB / up 5 dB)"));
    y += 30.0;

    // Audiogram
    const double agH = 930.0;
    if (audiogram) {
        audiogram->renderTo(p, QRectF(0.0, y, w, agH));
    }
    y += agH + 50.0;

    // Threshold table
    QVector<int> freqs = AudiometryEngine::testFrequencies();
    std::sort(freqs.begin(), freqs.end());
    const int cols = freqs.size() + 1;
    const double cw = w / double(cols);
    const double rh = 78.0;

    QFont tableFont = p.font();
    tableFont.setPointSize(9);
    p.setFont(tableFont);
    p.setPen(QPen(Qt::black, 2.0));
    p.setBrush(Qt::NoBrush);

    auto cellText = [&](int row, int col, const QString& text) {
        const QRectF rc(double(col) * cw, y + double(row) * rh, cw, rh);
        p.drawRect(rc);
        p.drawText(rc, Qt::AlignCenter, text);
    };
    auto valueFor = [&](const AudiometryEngine::EarResult& res, int freq) -> QString {
        if (res.thresholds.contains(freq)) return QString::number(res.thresholds.value(freq));
        if (res.noResponse.contains(freq)) return QStringLiteral("NR");
        return QStringLiteral("-");
    };

    cellText(0, 0, tr("Frequency (Hz)"));
    for (int i = 0; i < freqs.size(); ++i) {
        cellText(0, i + 1, QString::number(freqs[i]));
    }
    cellText(1, 0, tr("Right ear"));
    for (int i = 0; i < freqs.size(); ++i) {
        cellText(1, i + 1, valueFor(rightEar, freqs[i]));
    }
    cellText(2, 0, tr("Left ear"));
    for (int i = 0; i < freqs.size(); ++i) {
        cellText(2, i + 1, valueFor(leftEar, freqs[i]));
    }
    y += 3.0 * rh + 40.0;

    // PTA + classification
    p.setFont(normalFont);
    auto ptaLine = [&](const QString& earName, double value) {
        if (std::isnan(value)) {
            return;
        }
        const QString text = tr("Pure tone average (0.5-4 kHz):") + QLatin1Char(' ') + earName
                             + QStringLiteral(" %1 dB HL - ").arg(QString::number(value, 'f', 1))
                             + classify(value);
        p.drawText(QRectF(0.0, y, w, lh), Qt::AlignLeft | Qt::AlignVCenter, text);
        y += lh;
    };
    ptaLine(tr("Right ear"), pta(rightEar));
    ptaLine(tr("Left ear"), pta(leftEar));
    y += 10.0;

    // ---- Findings section (per-frequency detail, HFA, asymmetry, configuration) ----
    auto levelOf = [](const AudiometryEngine::EarResult& res, int freq) -> int {
        if (res.thresholds.contains(freq)) return res.thresholds.value(freq);
        if (res.noResponse.contains(freq)) return 105;   // NR counted as max + 5
        return INT_MIN;                                   // not tested
    };
    auto avgOf = [&](const AudiometryEngine::EarResult& res, std::initializer_list<int> fs) -> double {
        double sum = 0.0; int n = 0;
        for (int f : fs) {
            const int v = levelOf(res, f);
            if (v != INT_MIN) { sum += v; ++n; }
        }
        return n > 0 ? sum / n : std::numeric_limits<double>::quiet_NaN();
    };

    QFont findingsFont = p.font();
    findingsFont.setPointSize(9);
    findingsFont.setBold(false);
    QFont findingsHeader = findingsFont;
    findingsHeader.setBold(true);

    auto wrapLine = [&](const QString& text) {
        const QRectF br = p.boundingRect(QRectF(0.0, y, w, 400.0),
                                         Qt::AlignLeft | Qt::TextWordWrap, text);
        p.drawText(br, Qt::AlignLeft | Qt::TextWordWrap, text);
        y += br.height() + 10.0;
    };

    p.setFont(findingsHeader);
    p.drawText(QRectF(0.0, y, w, 60.0), Qt::AlignLeft | Qt::AlignVCenter, tr("FINDINGS"));
    y += 66.0;
    p.setFont(findingsFont);

    // Per-ear frequency detail
    auto earDetail = [&](const QString& earName, const AudiometryEngine::EarResult& res) {
        QStringList abnormal;
        bool anyNormal = false;
        for (int freq : freqs) {
            const int v = levelOf(res, freq);
            if (v == INT_MIN) continue;
            if (v <= 25) { anyNormal = true; continue; }
            if (res.noResponse.contains(freq)) {
                abnormal << tr("%1 Hz: no response at maximum level").arg(freq);
            } else {
                abnormal << tr("%1 Hz: %2 dB HL (%3)").arg(freq).arg(v)
                                .arg(classify(double(v)).toLower());
            }
        }
        if (abnormal.isEmpty()) {
            wrapLine(tr("%1: hearing within normal limits at all tested frequencies.").arg(earName));
        } else if (anyNormal) {
            wrapLine(tr("%1: %2. Other frequencies are within normal limits.")
                         .arg(earName, abnormal.join(QStringLiteral("; "))));
        } else {
            wrapLine(QStringLiteral("%1: %2.").arg(earName, abnormal.join(QStringLiteral("; "))));
        }
    };
    earDetail(tr("Right ear"), rightEar);
    earDetail(tr("Left ear"), leftEar);

    // High frequency average (4-8 kHz)
    auto hfaLine = [&](const QString& earName, const AudiometryEngine::EarResult& res) {
        const double v = avgOf(res, {4000, 8000});
        if (std::isnan(v)) return;
        wrapLine(tr("High frequency average (4-8 kHz):") + QLatin1Char(' ') + earName
                 + QStringLiteral(" %1 dB HL - ").arg(QString::number(v, 'f', 1)) + classify(v));
    };
    hfaLine(tr("Right ear"), rightEar);
    hfaLine(tr("Left ear"), leftEar);

    // Interaural asymmetry (>= 15 dB)
    QStringList asymParts;
    int maxAsym = 0;
    for (int freq : freqs) {
        const int r = levelOf(rightEar, freq);
        const int l = levelOf(leftEar, freq);
        if (r == INT_MIN || l == INT_MIN) continue;
        const int diff = qAbs(r - l);
        maxAsym = qMax(maxAsym, diff);
        if (diff >= 15) {
            asymParts << tr("%1 Hz: %2 dB (%3 weaker)")
                             .arg(freq).arg(diff)
                             .arg(r > l ? tr("right") : tr("left"));
        }
    }
    if (!asymParts.isEmpty()) {
        wrapLine(tr("Interaural asymmetry (>= 15 dB):") + QLatin1Char(' ')
                 + asymParts.join(QStringLiteral("; ")));
    } else {
        wrapLine(tr("No significant interaural asymmetry (all differences < 15 dB)."));
    }

    // Audiogram configuration (high-frequency sloping)
    const double rSlope = avgOf(rightEar, {4000, 8000}) - avgOf(rightEar, {125, 250, 500});
    const double lSlope = avgOf(leftEar, {4000, 8000}) - avgOf(leftEar, {125, 250, 500});
    const bool rSloping = !std::isnan(rSlope) && rSlope >= 20.0;
    const bool lSloping = !std::isnan(lSlope) && lSlope >= 20.0;
    if (rSloping && lSloping) {
        wrapLine(tr("Audiogram configuration: high-frequency sloping loss (both ears)."));
    } else if (rSloping) {
        wrapLine(tr("Audiogram configuration: high-frequency sloping loss (right ear)."));
    } else if (lSloping) {
        wrapLine(tr("Audiogram configuration: high-frequency sloping loss (left ear)."));
    }

    // Recommendation
    bool anyLoss = false;
    for (int freq : freqs) {
        const int r = levelOf(rightEar, freq);
        const int l = levelOf(leftEar, freq);
        if ((r != INT_MIN && r > 25) || (l != INT_MIN && l > 25)) {
            anyLoss = true;
            break;
        }
    }
    if (anyLoss || maxAsym >= 20) {
        wrapLine(tr("Recommendation: evaluation with a calibrated clinical audiometer and an "
                    "ENT/audiology consultation is advised."));
    } else {
        wrapLine(tr("Recommendation: no clinically significant hearing loss detected in this "
                    "screening."));
    }
    y += 10.0;

    p.setFont(smallFont);
    p.drawText(QRectF(0.0, y, w, 55.0), Qt::AlignLeft | Qt::AlignVCenter,
               tr("NR = no response at maximum level (100 dB HL)"));
    y += 55.0;
    p.drawText(QRectF(0.0, y, w, 55.0), Qt::AlignLeft | Qt::AlignVCenter,
               tr("False alarms: %1").arg(falseAlarms));
    y += 65.0;

    if (!patient.notes.trimmed().isEmpty()) {
        p.drawText(QRectF(0.0, y, w, 55.0), Qt::AlignLeft | Qt::AlignVCenter, tr("Notes:"));
        y += 55.0;
        p.drawText(QRectF(0.0, y, w, 170.0), Qt::AlignLeft | Qt::TextWordWrap, patient.notes);
        y += 180.0;
    }

    p.drawText(QRectF(0.0, y, w, 170.0), Qt::AlignLeft | Qt::TextWordWrap,
               tr("Disclaimer: This report was produced by a computer-based screening application "
                  "using consumer headphones. It is not a calibrated clinical audiometer and does "
                  "not replace a medical examination."));
    y += 185.0;

    p.setFont(normalFont);
    p.drawText(QRectF(w * 0.5, y, w * 0.5, lh), Qt::AlignLeft | Qt::AlignVCenter,
               tr("Signature:") + QStringLiteral(" ______________________"));

    p.end();
    return true;
}
