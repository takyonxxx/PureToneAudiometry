#include "AudiogramWidget.h"

#include <QPainter>
#include <QPaintEvent>
#include <QtMath>
#include <cmath>

AudiogramWidget::AudiogramWidget(QWidget* parent)
    : QWidget(parent)
{
    m_freqs = {125, 250, 500, 1000, 2000, 4000, 8000};
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void AudiogramWidget::clearResults()
{
    for (int i = 0; i < 2; ++i) {
        m_thr[i].clear();
        m_nr[i].clear();
    }
    update();
}

void AudiogramWidget::setThreshold(int ear, int freqHz, int levelDb, bool noResponse)
{
    const int e = qBound(0, ear, 1);
    if (noResponse) {
        m_nr[e].insert(freqHz);
        m_thr[e].remove(freqHz);
    } else {
        m_thr[e][freqHz] = levelDb;
        m_nr[e].remove(freqHz);
    }
    update();
}

void AudiogramWidget::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event)
    QPainter p(this);
    draw(p, rect());
}

void AudiogramWidget::renderTo(QPainter& p, const QRectF& target) const
{
    p.save();
    draw(p, target);
    p.restore();
}

double AudiogramWidget::xForFreq(const QRectF& plot, double freqHz) const
{
    const double t = std::log2(freqHz / 125.0) / std::log2(8000.0 / 125.0);
    return plot.left() + t * plot.width();
}

double AudiogramWidget::yForLevel(const QRectF& plot, double db) const
{
    const double t = (db + 10.0) / 130.0;  // -10 .. 120 dB HL
    return plot.top() + t * plot.height();
}

void AudiogramWidget::draw(QPainter& p, const QRectF& r) const
{
    const double s = r.width() / 640.0;

    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    p.fillRect(r, Qt::white);

    QFont f = p.font();
    f.setPointSizeF(9.0);
    f.setBold(false);
    p.setFont(f);

    const QRectF plot(QPointF(r.left() + 62.0 * s, r.top() + 28.0 * s),
                      QPointF(r.right() - 18.0 * s, r.bottom() - 48.0 * s));

    // Normal hearing zone (-10..25 dB HL)
    p.fillRect(QRectF(QPointF(plot.left(), yForLevel(plot, -10.0)),
                      QPointF(plot.right(), yForLevel(plot, 25.0))),
               QColor(232, 244, 233));

    const QPen gridPen(QColor(190, 190, 190), qMax(1.0, 1.0 * s));
    const QPen textPen(Qt::black, qMax(1.0, 1.0 * s));

    // Horizontal dB lines + labels
    for (int db = -10; db <= 120; db += 10) {
        const double y = yForLevel(plot, double(db));
        p.setPen(gridPen);
        p.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
        p.setPen(textPen);
        p.drawText(QRectF(r.left(), y - 10.0 * s, 54.0 * s, 20.0 * s),
                   Qt::AlignRight | Qt::AlignVCenter, QString::number(db));
    }

    // Vertical frequency lines + labels
    for (int freq : m_freqs) {
        const double x = xForFreq(plot, double(freq));
        p.setPen(gridPen);
        p.drawLine(QPointF(x, plot.top()), QPointF(x, plot.bottom()));
        p.setPen(textPen);
        const QString label = (freq >= 1000) ? QStringLiteral("%1k").arg(freq / 1000)
                                             : QString::number(freq);
        p.drawText(QRectF(x - 30.0 * s, plot.bottom() + 4.0 * s, 60.0 * s, 18.0 * s),
                   Qt::AlignHCenter | Qt::AlignTop, label);
    }

    p.setPen(QPen(Qt::black, qMax(1.0, 1.5 * s)));
    p.setBrush(Qt::NoBrush);
    p.drawRect(plot);

    // Axis titles
    p.drawText(QRectF(plot.left(), r.bottom() - 24.0 * s, plot.width(), 20.0 * s),
               Qt::AlignCenter, tr("Frequency (Hz)"));
    p.save();
    p.translate(r.left() + 14.0 * s, plot.center().y());
    p.rotate(-90.0);
    p.drawText(QRectF(-120.0 * s, -10.0 * s, 240.0 * s, 20.0 * s),
               Qt::AlignCenter, tr("Hearing Level (dB HL)"));
    p.restore();

    // Legend
    p.setPen(QPen(QColor(0xe8, 0x4c, 0x3c), qMax(1.0, 1.5 * s)));
    p.drawText(QRectF(plot.left() + 6.0 * s, r.top() + 4.0 * s, 140.0 * s, 20.0 * s),
               Qt::AlignLeft | Qt::AlignVCenter, tr("Right (O)"));
    p.setPen(QPen(QColor(0x00, 0x3b, 0xa0), qMax(1.0, 1.5 * s)));
    p.drawText(QRectF(plot.left() + 150.0 * s, r.top() + 4.0 * s, 140.0 * s, 20.0 * s),
               Qt::AlignLeft | Qt::AlignVCenter, tr("Left (X)"));

    // Data series
    for (int ear = 0; ear < 2; ++ear) {
        const QColor color = (ear == 0) ? QColor(0xe8, 0x4c, 0x3c) : QColor(0x00, 0x3b, 0xa0);
        QPen linePen(color, qMax(1.5, 2.0 * s));
        if (ear == 1) {
            linePen.setStyle(Qt::DashLine);
        }

        QVector<QPointF> pts;
        for (int freq : m_freqs) {
            if (m_thr[ear].contains(freq)) {
                pts.append(QPointF(xForFreq(plot, double(freq)),
                                   yForLevel(plot, double(m_thr[ear].value(freq)))));
            }
        }
        p.setPen(linePen);
        for (int i = 1; i < pts.size(); ++i) {
            p.drawLine(pts[i - 1], pts[i]);
        }

        QPen symPen(color, qMax(1.5, 2.2 * s));
        symPen.setStyle(Qt::SolidLine);
        p.setPen(symPen);
        p.setBrush(Qt::NoBrush);
        const double rad = 7.0 * s;

        for (int freq : m_freqs) {
            const bool nr = m_nr[ear].contains(freq);
            if (!m_thr[ear].contains(freq) && !nr) {
                continue;
            }
            const double lv = nr ? 100.0 : double(m_thr[ear].value(freq));
            const QPointF c(xForFreq(plot, double(freq)), yForLevel(plot, lv));
            if (ear == 0) {
                p.drawEllipse(c, rad, rad);
            } else {
                p.drawLine(c + QPointF(-rad, -rad), c + QPointF(rad, rad));
                p.drawLine(c + QPointF(-rad, rad), c + QPointF(rad, -rad));
            }
            if (nr) {
                const double dx = (ear == 0) ? -1.0 : 1.0;
                const QPointF a0 = c + QPointF(0.0, rad + 2.0 * s);
                const QPointF a1 = a0 + QPointF(dx * 8.0 * s, 10.0 * s);
                p.drawLine(a0, a1);
                p.drawLine(a1, a1 + QPointF(-dx * 6.0 * s, -1.0 * s));
                p.drawLine(a1, a1 + QPointF(-dx * 1.0 * s, -6.0 * s));
            }
        }
    }

    p.restore();
}
