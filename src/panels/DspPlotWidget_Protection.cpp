#include "stdafx.h"
#include "DspPlotWidget.h"
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <QtCore/QtMath>
#include <cmath>
#include <algorithm>

namespace LogicElements {

void DspPlotWidget::setOvercurrentData(double pickup, double timeDial, const QString& curveType, double a, double b, double p)
{
    m_mode = DspPlotMode::OvercurrentTcc;
    m_ocPickup = (pickup > 0.001) ? pickup : 1.0;
    m_ocTimeDial = (timeDial > 0.001) ? timeDial : 1.0;
    m_ocCurveType = curveType;

    // Standard curve parameter mappings
    const bool definite = curveType.compare("Definite Time", Qt::CaseInsensitive) == 0;
    if (definite) {
        m_ocTimeDial = qMax(0.0, timeDial);
        m_ocA = 0.0; m_ocB = 1.0; m_ocP = 1.0;
    } else if (curveType.compare("IEC Standard Inverse", Qt::CaseInsensitive) == 0) {
        m_ocA = 0.14; m_ocB = 0.0; m_ocP = 0.02;
    } else if (curveType.compare("IEC Very Inverse", Qt::CaseInsensitive) == 0) {
        m_ocA = 13.5; m_ocB = 0.0; m_ocP = 1.0;
    } else if (curveType.compare("IEC Extremely Inverse", Qt::CaseInsensitive) == 0) {
        m_ocA = 80.0; m_ocB = 0.0; m_ocP = 2.0;
    } else if (curveType.compare("IEEE Moderately Inverse", Qt::CaseInsensitive) == 0) {
        m_ocA = 0.0515; m_ocB = 0.114; m_ocP = 0.02;
    } else if (curveType.compare("IEEE Very Inverse", Qt::CaseInsensitive) == 0) {
        m_ocA = 19.61; m_ocB = 0.491; m_ocP = 2.0;
    } else if (curveType.compare("IEEE Extremely Inverse", Qt::CaseInsensitive) == 0) {
        m_ocA = 28.2; m_ocB = 0.1217; m_ocP = 2.0;
    } else if (curveType.compare("IEEE Short-Time Inverse", Qt::CaseInsensitive) == 0) {
        m_ocA = 0.00342; m_ocB = 0.00262; m_ocP = 0.02;
    } else if (curveType.compare("IEEE Long-Time Inverse", Qt::CaseInsensitive) == 0) {
        m_ocA = 26.13; m_ocB = 0.349; m_ocP = 2.0;
    } else {
        m_ocA = (a > 0.0) ? a : 0.14;
        m_ocB = (b >= 0.0) ? b : 0.0;
        m_ocP = (p > 0.0) ? p : 0.02;
    }

    m_curvePoints.clear();
    int numPts = 100;
    double logMMin = std::log10(1.05);
    double logMMax = std::log10(30.0);
    for (int i = 0; i < numPts; ++i) {
        double logM = logMMin + (logMMax - logMMin) * (double)i / (numPts - 1);
        double M = std::pow(10.0, logM);
        double denom = std::pow(M, m_ocP) - 1.0;
        if (denom > 1e-6) {
            double t = m_ocTimeDial * ((m_ocA / denom) + m_ocB);
            t = qBound(0.001, t, 1000.0);
            m_curvePoints.append(QPointF(M, t));
        }
    }

    m_infoText = QString(definite ? "51 TCC | %1 | Delay: %2 s | Ip: %3 A" : "51 TCC | %1 | TD: %2 | Ip: %3 A")
        .arg(m_ocCurveType)
        .arg(m_ocTimeDial, 0, 'g', 3)
        .arg(m_ocPickup, 0, 'g', 4);
    update();
}

void DspPlotWidget::setDiff87Data(double o87p, double slp1, double slp2, double irs1)
{
    m_mode = DspPlotMode::Diff87Restraint;
    m_diffO87p = qMax(0.01, o87p);
    m_diffSlp1 = qMax(0.0, slp1);
    m_diffSlp2 = qMax(0.0, slp2);
    m_diffIrs1 = qMax(0.1, irs1);

    m_infoText = QString("87 Restraint | O87P: %1 pu | SLP1: %2% | SLP2: %3% | Knee: %4 pu")
        .arg(m_diffO87p, 0, 'g', 3)
        .arg(m_diffSlp1 * 100.0, 0, 'f', 0)
        .arg(m_diffSlp2 * 100.0, 0, 'f', 0)
        .arg(m_diffIrs1, 0, 'g', 3);
    update();
}

void DspPlotWidget::setDist21Data(double reach, double lineAngleDeg, double offset, double offsetAngleDeg)
{
    m_mode = DspPlotMode::Dist21Mho;
    m_distReach = qMax(0.1, reach);
    m_distLineAngle = lineAngleDeg;
    m_distOffset = offset;
    m_distOffsetAngle = offsetAngleDeg;

    m_infoText = QString("21 Distance | Reach: %1 Ohm | Ang: %2 deg | Off: %3 Ohm")
        .arg(m_distReach, 0, 'g', 4)
        .arg(m_distLineAngle, 0, 'f', 1)
        .arg(m_distOffset, 0, 'g', 3);
    update();
}

void DspPlotWidget::paintOvercurrentTcc(QPainter& p, const QRect& r)
{
    if (m_curvePoints.isEmpty()) return;

    p.setFont(QFont("Segoe UI", 7));

    double logXMin = std::log10(1.0);
    double logXMax = std::log10(30.0);
    double logYMin = -2.0; // 0.01 s
    double logYMax = 2.0;  // 100.0 s

    auto toX = [&](double M) -> double {
        double lm = std::log10(qMax(1.0, M));
        return r.left() + (lm - logXMin) / (logXMax - logXMin) * r.width();
    };
    auto toY = [&](double t) -> double {
        double lt = std::log10(qBound(0.01, t, 100.0));
        return r.bottom() - (lt - logYMin) / (logYMax - logYMin) * r.height();
    };

    // Horizontal decade grid lines
    struct TLine { double t; const char* lbl; };
    TLine tLines[] = {
        {0.01, "0.01s"},
        {0.1,  "0.1s"},
        {1.0,  "1s"},
        {10.0, "10s"},
        {100.0,"100s"}
    };

    p.setPen(QPen(QColor(45, 45, 45), 1, Qt::DashLine));
    for (const auto& tl : tLines) {
        double py = toY(tl.t);
        if (py >= r.top() && py <= r.bottom()) {
            p.drawLine(QPointF(r.left(), py), QPointF(r.right(), py));
            p.setPen(QColor(110, 110, 110));
            p.drawText(QRect(2, (int)py - 7, 24, 14), Qt::AlignRight | Qt::AlignVCenter, tl.lbl);
            p.setPen(QPen(QColor(45, 45, 45), 1, Qt::DashLine));
        }
    }

    // Vertical grid lines
    struct MLine { double m; const char* lbl; };
    MLine mLines[] = {
        {1.0, "1x"},
        {2.0, "2x"},
        {5.0, "5x"},
        {10.0, "10x"},
        {20.0, "20x"},
        {30.0, "30x"}
    };

    for (const auto& ml : mLines) {
        double px = toX(ml.m);
        if (px >= r.left() && px <= r.right()) {
            p.drawLine(QPointF(px, r.top()), QPointF(px, r.bottom()));
            p.setPen(QColor(110, 110, 110));
            p.drawText(QRect((int)px - 15, r.bottom() + 3, 30, 14), Qt::AlignCenter, ml.lbl);
            p.setPen(QPen(QColor(45, 45, 45), 1, Qt::DashLine));
        }
    }

    // Pickup vertical line at 1x
    double px1 = toX(1.0);
    p.setPen(QPen(QColor(230, 80, 80, 140), 1, Qt::DotLine));
    p.drawLine(QPointF(px1, r.top()), QPointF(px1, r.bottom()));

    // TCC curve
    QPainterPath path;
    bool first = true;
    for (const QPointF& pt : m_curvePoints) {
        double px = toX(pt.x());
        double py = toY(pt.y());
        if (first) {
            path.moveTo(px, py);
            first = false;
        } else {
            path.lineTo(px, py);
        }
    }

    p.setPen(QPen(QColor(245, 166, 35), 2)); // Warm amber
    p.drawPath(path);

    // Hover inspection
    if (m_hasHover && r.contains(m_hoverPos)) {
        double fracX = (double)(m_hoverPos.x() - r.left()) / r.width();
        double logM = logXMin + fracX * (logXMax - logXMin);
        double hM = std::pow(10.0, logM);
        double denom = std::pow(hM, m_ocP) - 1.0;
        double hT = (denom > 1e-6) ? m_ocTimeDial * ((m_ocA / denom) + m_ocB) : 999.0;
        double hI = hM * m_ocPickup;

        p.setPen(QPen(QColor(180, 180, 180, 150), 1, Qt::DashLine));
        p.drawLine(m_hoverPos.x(), r.top(), m_hoverPos.x(), r.bottom());

        QString tip = QString("%1x (%2 A): %3 s")
            .arg(hM, 0, 'f', 1)
            .arg(hI, 0, 'f', 1)
            .arg(hT, 0, 'f', 2);
        p.setPen(QColor(255, 255, 255));
        p.drawText(QRect(r.left() + 4, r.bottom() - 16, 200, 14), Qt::AlignLeft, tip);
    }
}

void DspPlotWidget::paintDiff87Restraint(QPainter& p, const QRect& r)
{
    p.setFont(QFont("Segoe UI", 7));

    double irstMax = qMax(3.5, m_diffIrs1 * 2.2);
    double iopTripMax = m_diffO87p + (irstMax < m_diffIrs1 ? m_diffSlp1 * irstMax : m_diffSlp1 * m_diffIrs1 + m_diffSlp2 * (irstMax - m_diffIrs1));
    double iopMax = qMax(2.5, iopTripMax * 1.25);

    auto toX = [&](double irst) -> double {
        return r.left() + qBound(0.0, irst / irstMax, 1.0) * r.width();
    };
    auto toY = [&](double iop) -> double {
        return r.bottom() - qBound(0.0, iop / iopMax, 1.0) * r.height();
    };

    // Draw Grid lines
    p.setPen(QPen(QColor(45, 45, 45), 1, Qt::DashLine));
    for (int step = 1; step <= 4; ++step) {
        double irstVal = irstMax * step / 4.0;
        double px = toX(irstVal);
        p.drawLine(QPointF(px, r.top()), QPointF(px, r.bottom()));
        p.setPen(QColor(110, 110, 110));
        p.drawText(QRect((int)px - 15, r.bottom() + 3, 30, 14), Qt::AlignCenter, QString::number(irstVal, 'f', 1));
        p.setPen(QPen(QColor(45, 45, 45), 1, Qt::DashLine));

        double iopVal = iopMax * step / 4.0;
        double py = toY(iopVal);
        p.drawLine(QPointF(r.left(), py), QPointF(r.right(), py));
        p.setPen(QColor(110, 110, 110));
        p.drawText(QRect(2, (int)py - 7, 24, 14), Qt::AlignRight | Qt::AlignVCenter, QString::number(iopVal, 'f', 1));
        p.setPen(QPen(QColor(45, 45, 45), 1, Qt::DashLine));
    }

    // Characteristic inflection points
    double px0 = toX(0.0);
    double py0 = toY(m_diffO87p);
    double kneeIop = m_diffO87p + m_diffSlp1 * m_diffIrs1;
    double pxKnee = toX(m_diffIrs1);
    double pyKnee = toY(kneeIop);
    double pxEnd = toX(irstMax);
    double pyEnd = toY(iopTripMax);

    // Fill Trip Region (above boundary)
    QPolygonF tripPoly;
    tripPoly << QPointF(r.left(), r.top())
             << QPointF(r.right(), r.top())
             << QPointF(pxEnd, pyEnd)
             << QPointF(pxKnee, pyKnee)
             << QPointF(px0, py0)
             << QPointF(r.left(), py0);
    p.setBrush(QColor(230, 80, 80, 35)); // Soft red
    p.setPen(Qt::NoPen);
    p.drawPolygon(tripPoly);

    // Fill Restraint Region (below boundary)
    QPolygonF restPoly;
    restPoly << QPointF(px0, py0)
             << QPointF(pxKnee, pyKnee)
             << QPointF(pxEnd, pyEnd)
             << QPointF(r.right(), r.bottom())
             << QPointF(r.left(), r.bottom());
    p.setBrush(QColor(40, 160, 220, 20)); // Soft cyan
    p.drawPolygon(restPoly);

    // Draw Knee Point vertical dashed line
    p.setPen(QPen(QColor(180, 180, 80, 120), 1, Qt::DashLine));
    p.drawLine(QPointF(pxKnee, r.bottom()), QPointF(pxKnee, pyKnee));

    // Draw Characteristic Line
    p.setPen(QPen(QColor(230, 80, 80), 2));
    p.drawLine(QPointF(px0, py0), QPointF(pxKnee, pyKnee));
    p.drawLine(QPointF(pxKnee, pyKnee), QPointF(pxEnd, pyEnd));

    // Draw Knee Point Dot
    p.setBrush(QColor(255, 215, 0));
    p.setPen(QPen(QColor(40, 40, 40), 1));
    p.drawEllipse(QPointF(pxKnee, pyKnee), 3.5, 3.5);

    // Labels
    p.setPen(QColor(230, 80, 80, 200));
    p.drawText(QRect(r.left() + 8, r.top() + 6, 80, 14), Qt::AlignLeft, "TRIP ZONE");

    p.setPen(QColor(100, 200, 220, 180));
    p.drawText(QRect(r.right() - 95, r.bottom() - 16, 90, 14), Qt::AlignRight, "BLOCK ZONE");

    // Hover inspection
    if (m_hasHover && r.contains(m_hoverPos)) {
        double hIrst = (double)(m_hoverPos.x() - r.left()) / r.width() * irstMax;
        double hIop = (double)(r.bottom() - m_hoverPos.y()) / r.height() * iopMax;
        double thresh = m_diffO87p + (hIrst < m_diffIrs1 ? m_diffSlp1 * hIrst : m_diffSlp1 * m_diffIrs1 + m_diffSlp2 * (hIrst - m_diffIrs1));
        bool trip = (hIop >= thresh);

        p.setPen(QPen(QColor(180, 180, 180, 150), 1, Qt::DashLine));
        p.drawLine(m_hoverPos.x(), r.top(), m_hoverPos.x(), r.bottom());
        p.drawLine(r.left(), m_hoverPos.y(), r.right(), m_hoverPos.y());

        QString tip = QString("Irst: %1 | Iop: %2 -> %3")
            .arg(hIrst, 0, 'f', 2)
            .arg(hIop, 0, 'f', 2)
            .arg(trip ? "TRIP" : "BLOCK");
        p.setPen(trip ? QColor(255, 100, 100) : QColor(100, 220, 150));
        p.drawText(QRect(r.left() + 4, r.bottom() - 16, 200, 14), Qt::AlignLeft, tip);
    }
}

void DspPlotWidget::paintDist21Mho(QPainter& p, const QRect& r)
{
    p.setFont(QFont("Segoe UI", 7));

    constexpr double DEG2RAD = 3.14159265358979323846 / 180.0;
    double thetaLine = m_distLineAngle * DEG2RAD;
    double zReachR = m_distReach * std::cos(thetaLine);
    double zReachX = m_distReach * std::sin(thetaLine);

    double thetaOff = m_distOffsetAngle * DEG2RAD;
    double zOffR = -m_distOffset * std::cos(thetaOff);
    double zOffX = -m_distOffset * std::sin(thetaOff);

    // Center and radius of Mho circle
    double cR = (zReachR + zOffR) / 2.0;
    double cX = (zReachX + zOffX) / 2.0;
    double rad = std::sqrt((zReachR - zOffR) * (zReachR - zOffR) + (zReachX - zOffX) * (zReachX - zOffX)) / 2.0;
    if (rad < 0.01) rad = 1.0;

    // View span centered around origin and circle
    double span = qMax(rad * 1.4, m_distReach * 0.7);
    double scale = qMin(r.width(), r.height()) / (2.0 * span * 1.15);

    // Origin (0,0) in pixel coords
    double px0 = r.center().x() - cR * 0.4 * scale;
    double py0 = r.center().y() + cX * 0.4 * scale;

    auto toScreen = [&](double R, double X) -> QPointF {
        return QPointF(px0 + R * scale, py0 - X * scale);
    };

    // Draw R and X axes
    p.setPen(QPen(QColor(60, 60, 60), 1, Qt::DashLine));
    p.drawLine(QPointF(r.left(), py0), QPointF(r.right(), py0)); // R axis
    p.drawLine(QPointF(px0, r.top()), QPointF(px0, r.bottom())); // X axis

    p.setPen(QColor(110, 110, 110));
    p.drawText(QRect(r.right() - 25, (int)py0 - 14, 22, 12), Qt::AlignRight, "+R");
    p.drawText(QRect((int)px0 + 3, r.top() + 2, 25, 12), Qt::AlignLeft, "+jX");

    // Line Impedance Vector (origin to Reach)
    QPointF pReach = toScreen(zReachR, zReachX);
    QPointF pOff = toScreen(zOffR, zOffX);
    QPointF pCenter = toScreen(cR, cX);
    double pixelRad = rad * scale;

    p.setPen(QPen(QColor(245, 166, 35, 180), 1.5, Qt::DashLine));
    p.drawLine(QPointF(px0, py0), pReach);

    // Mho Circle
    p.setBrush(QColor(78, 201, 176, 40)); // Translucent teal
    p.setPen(QPen(QColor(78, 201, 176), 2));
    p.drawEllipse(pCenter, pixelRad, pixelRad);

    // Dots at Origin, Reach, and Offset
    p.setBrush(QColor(245, 166, 35));
    p.setPen(Qt::NoPen);
    p.drawEllipse(pReach, 3.0, 3.0); // Reach tip

    p.setBrush(QColor(220, 220, 220));
    p.drawEllipse(QPointF(px0, py0), 2.5, 2.5); // Origin

    if (std::abs(m_distOffset) > 0.01) {
        p.setBrush(QColor(230, 80, 80));
        p.drawEllipse(pOff, 3.0, 3.0); // Offset tip
    }

    // Zone label
    p.setPen(QColor(78, 201, 176));
    p.drawText(QRect((int)pCenter.x() - 35, (int)pCenter.y() - 6, 70, 14), Qt::AlignCenter, "Zone 1");

    // Hover inspection
    if (m_hasHover && r.contains(m_hoverPos)) {
        double hR = (m_hoverPos.x() - px0) / scale;
        double hX = (py0 - m_hoverPos.y()) / scale;
        double distFromCenter = std::sqrt((hR - cR) * (hR - cR) + (hX - cX) * (hX - cX));
        bool inside = (distFromCenter <= rad);

        p.setPen(QPen(QColor(180, 180, 180, 150), 1, Qt::DashLine));
        p.drawLine(m_hoverPos.x(), r.top(), m_hoverPos.x(), r.bottom());
        p.drawLine(r.left(), m_hoverPos.y(), r.right(), m_hoverPos.y());

        QString tip = QString("R:%1 X:%2 Ohm -> %3")
            .arg(hR, 0, 'f', 1)
            .arg(hX, 0, 'f', 1)
            .arg(inside ? "ZONE 1 TRIP" : "BLOCK");
        p.setPen(inside ? QColor(255, 100, 100) : QColor(100, 220, 150));
        p.drawText(QRect(r.left() + 4, r.bottom() - 16, 200, 14), Qt::AlignLeft, tip);
    }
}

} // namespace LogicElements
