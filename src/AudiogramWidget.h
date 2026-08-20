#pragma once

#include <QWidget>
#include <QMap>
#include <QSet>
#include <QVector>

class QPainter;

// Standard clinical audiogram: log frequency on X, dB HL inverted on Y,
// right ear = red circles, left ear = blue crosses.
class AudiogramWidget : public QWidget
{
    Q_OBJECT
public:
    explicit AudiogramWidget(QWidget* parent = nullptr);

    void clearResults();
    void setThreshold(int ear, int freqHz, int levelDb, bool noResponse);
    void renderTo(QPainter& p, const QRectF& target) const;

    QSize minimumSizeHint() const override { return QSize(480, 360); }

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    void draw(QPainter& p, const QRectF& r) const;
    double xForFreq(const QRectF& plot, double freqHz) const;
    double yForLevel(const QRectF& plot, double db) const;

    QMap<int, int> m_thr[2];  // 0 = right, 1 = left
    QSet<int> m_nr[2];
    QVector<int> m_freqs;
};
