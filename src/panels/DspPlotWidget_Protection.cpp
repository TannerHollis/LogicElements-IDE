#include "stdafx.h"
#include "DspPlotWidget.h"
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <QtCore/QtMath>
#include <cmath>
#include <algorithm>

namespace LogicElements {

bool DspPlotWidget::overcurrentCurve(const QString& name, double& a, double& b, double& p)
{
    struct Curve { const char* name; double a, b, p; };
    static constexpr Curve curves[] = {
        {"IEC Standard Inverse", 0.14, 0.0, 0.02}, {"IEC Very Inverse", 13.5, 0.0, 1.0}, {"IEC Extremely Inverse", 80.0, 0.0, 2.0},
        {"IEC Long-Time Inverse", 120.0, 0.0, 1.0}, {"IEC Short-Time Inverse", 0.05, 0.0, 0.04},
        {"US Moderately Inverse", 0.0104, 0.0226, 0.02}, {"US Inverse", 5.95, 0.18, 2.0}, {"US Very Inverse", 3.88, 0.0963, 2.0},
        {"US Extremely Inverse", 5.67, 0.0352, 2.0}, {"US Short-Time Inverse", 0.00342, 0.00262, 0.02},
        {"IEEE Moderately Inverse", 0.0515, 0.114, 0.02}, {"IEEE Very Inverse", 19.61, 0.491, 2.0}, {"IEEE Extremely Inverse", 28.2, 0.1217, 2.0},
        {"IEEE Short-Time Inverse", 0.00342, 0.00262, 0.02}, {"IEEE Long-Time Inverse", 26.13, 0.349, 2.0}};
    for (const Curve& curve : curves) {
        if (name.compare(QLatin1String(curve.name), Qt::CaseInsensitive) != 0) continue;
        a = curve.a; b = curve.b; p = curve.p;
        return true;
    }
    return false;
}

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
    } else if (!overcurrentCurve(curveType, m_ocA, m_ocB, m_ocP)) {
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

void DspPlotWidget::setDiff87Data(double o87p, double slp1, double slp2, double irs1, double u87p, bool slopeFromZero)
{
    m_mode = DspPlotMode::Diff87Restraint;
    m_diffO87p = qMax(0.01, o87p);
    m_diffSlp1 = qMax(0.0, slp1);
    m_diffSlp2 = qMax(0.0, slp2);
    m_diffIrs1 = qMax(0.1, irs1);
    m_diffU87p = qMax(0.0, u87p);
    m_diffFromZero = slopeFromZero;

    m_infoText = QString(m_diffU87p > 0.0 ? "87 | O87P: %1 pu | SLP1: %2% | SLP2: %3% | Knee: %4 pu"
                                          : "87 Restraint | O87P: %1 pu | SLP1: %2% | SLP2: %3% | Knee: %4 pu")
        .arg(m_diffO87p, 0, 'g', 3)
        .arg(m_diffSlp1 * 100.0, 0, 'f', 0)
        .arg(m_diffSlp2 * 100.0, 0, 'f', 0)
        .arg(m_diffIrs1, 0, 'g', 3);
    if (m_diffU87p > 0.0) m_infoText += QString(" | U87P: %1 pu").arg(m_diffU87p, 0, 'g', 3);
    update();
}

double DspPlotWidget::diff87Threshold(double restraint) const
{
    const double slope = restraint <= m_diffIrs1 ? m_diffSlp1 * restraint : m_diffSlp1 * m_diffIrs1 + m_diffSlp2 * (restraint - m_diffIrs1);
    const double restrained = m_diffFromZero ? qMax(m_diffO87p, slope) : m_diffO87p + slope;
    return m_diffU87p > 0.0 ? qMin(restrained, m_diffU87p) : restrained;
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

void DspPlotWidget::setDistanceData(const DistanceZone& zone)
{
    m_mode = DspPlotMode::DistanceZone;
    m_zone = zone;
    m_infoText = QString("21 Zone %1 | R-X in Ohm, for a fault fed from one end").arg(zone.reverse ? "behind" : "in front");
    update();
}

QPainterPath DspPlotWidget::distanceArea(const DistanceZone& zone, int loops)
{
    constexpr double DEG = 3.14159265358979323846 / 180.0;
    const int shape = zone.shape[loops];
    const double reach = qMax(0.0, zone.reach[loops]);
    QPainterPath area;
    if (shape == 0 || reach <= 0.0) return area;
    const double theta = (zone.lineAngle + (zone.reverse ? 180.0 : 0.0)) * DEG;
    const QPointF u(std::cos(theta), std::sin(theta)); // along the line
    const QPointF w(-u.y(), u.x());                      // across it
    const QPointF tip = reach * u;
    const double big = 1000.0 * (reach + zone.resistance[loops] + 1.0);
    /** The side of a line through `at`, along `along`, that `inside` points to */
    auto half = [big](QPointF at, QPointF along, QPointF inside) {
        QPainterPath h;
        h.addPolygon(QPolygonF({at - big * along, at + big * along, at + big * along + big * inside, at - big * along + big * inside}));
        h.closeSubpath();
        return h;
    };
    if (shape & 1) { // a circle from the origin to the reach, as the memory polarizes it before the source widens it
        area.addEllipse(tip / 2.0, reach / 2.0, reach / 2.0);
    }
    if (shape & 2) {
        const double side = qMax(0.0, zone.resistance[loops]) * std::sin(zone.lineAngle * DEG);
        const QPointF t(std::cos(zone.tilt * DEG), std::sin(zone.tilt * DEG));
        QPointF down(t.y(), -t.x());
        if (QPointF::dotProduct(down, -tip) < 0) down = -down;
        QPainterPath quad = half(QPointF(0, 0), w, u);           // in front of the relay
        quad = quad.intersected(half(tip, t, down));             // below the reach
        quad = quad.intersected(half(side * w, u, -w));          // within the resistance
        quad = quad.intersected(half(-side * w, u, w));
        area = area.united(quad);
    }
    return area.simplified();
}

void DspPlotWidget::paintDistanceZone(QPainter& p, const QRect& r)
{
    p.setFont(QFont("Segoe UI", 7));
    const QPainterPath areas[2] = {distanceArea(m_zone, 0), distanceArea(m_zone, 1)};
    const QColor colors[2] = {QColor(78, 201, 176), QColor(245, 166, 35)};
    QRectF bounds(QPointF(0, 0), QSizeF(0, 0));
    for (const QPainterPath& a : areas) if (!a.isEmpty()) bounds = bounds.united(a.boundingRect());
    if (bounds.width() <= 0 || bounds.height() <= 0) bounds = QRectF(-1, -1, 2, 2);
    bounds.adjust(-0.1 * bounds.width() - 0.1, -0.1 * bounds.height() - 0.1, 0.1 * bounds.width() + 0.1, 0.1 * bounds.height() + 0.1);
    const double scale = qMin(r.width() / bounds.width(), r.height() / bounds.height());
    const QPointF mid = bounds.center();
    QTransform toScreen;
    toScreen.translate(r.center().x(), r.center().y());
    toScreen.scale(scale, -scale);
    toScreen.translate(-mid.x(), -mid.y());
    const QPointF origin = toScreen.map(QPointF(0, 0));

    p.save();
    p.setClipRect(r);
    p.setPen(QPen(QColor(60, 60, 60), 1, Qt::DashLine));
    p.drawLine(QPointF(r.left(), origin.y()), QPointF(r.right(), origin.y()));
    p.drawLine(QPointF(origin.x(), r.top()), QPointF(origin.x(), r.bottom()));
    p.setPen(QColor(110, 110, 110));
    p.drawText(QRect(r.right() - 25, (int)origin.y() - 14, 22, 12), Qt::AlignRight, "+R");
    p.drawText(QRect((int)origin.x() + 3, r.top() + 2, 25, 12), Qt::AlignLeft, "+jX");

    constexpr double DEG = 3.14159265358979323846 / 180.0;
    const double theta = (m_zone.lineAngle + (m_zone.reverse ? 180.0 : 0.0)) * DEG;
    const double longest = qMax(m_zone.shape[0] ? m_zone.reach[0] : 0.0, m_zone.shape[1] ? m_zone.reach[1] : 0.0);
    p.setPen(QPen(QColor(200, 200, 200, 120), 1, Qt::DashLine));
    p.drawLine(origin, toScreen.map(QPointF(longest * std::cos(theta), longest * std::sin(theta))));

    for (int k = 1; k >= 0; --k) {
        if (areas[k].isEmpty()) continue;
        QColor fill = colors[k];
        fill.setAlpha(40);
        p.setBrush(fill);
        p.setPen(QPen(colors[k], 2));
        p.drawPath(toScreen.map(areas[k]));
    }
    p.setBrush(QColor(220, 220, 220));
    p.setPen(Qt::NoPen);
    p.drawEllipse(origin, 2.5, 2.5);
    p.setPen(colors[0]);
    p.drawText(QRect(r.left() + 4, r.top() + 2, 60, 12), Qt::AlignLeft, "Phase");
    p.setPen(colors[1]);
    p.drawText(QRect(r.left() + 4, r.top() + 14, 60, 12), Qt::AlignLeft, "Ground");

    if (m_hasHover && r.contains(m_hoverPos)) {
        const QPointF z = toScreen.inverted().map(QPointF(m_hoverPos));
        QStringList inside;
        if (areas[0].contains(z)) inside << "phase";
        if (areas[1].contains(z)) inside << "ground";
        p.setPen(QPen(QColor(180, 180, 180, 150), 1, Qt::DashLine));
        p.drawLine(m_hoverPos.x(), r.top(), m_hoverPos.x(), r.bottom());
        p.drawLine(r.left(), m_hoverPos.y(), r.right(), m_hoverPos.y());
        p.setPen(inside.isEmpty() ? QColor(100, 220, 150) : QColor(255, 100, 100));
        p.drawText(QRect(r.left() + 4, r.bottom() - 16, 240, 14), Qt::AlignLeft,
                   QString("R:%1 X:%2 Ohm -> %3").arg(z.x(), 0, 'f', 2).arg(z.y(), 0, 'f', 2).arg(inside.isEmpty() ? "outside" : "trips " + inside.join(", ")));
    }
    p.restore();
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

    double irstMax = qMax(qMax(3.5, m_diffIrs1 * 2.2), m_diffU87p * 1.2); // the unrestrained trip has to fit in
    double iopTripMax = diff87Threshold(irstMax);
    double iopMax = qMax(qMax(2.5, iopTripMax * 1.25), m_diffU87p * 1.1);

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

    // The limit as a line. Its corners are the knee, and where the slope leaves the pickup or reaches the unrestrained trip
    QPolygonF limit;
    const int steps = qMax(2, r.width());
    for (int i = 0; i <= steps; ++i) {
        const double irst = irstMax * i / steps;
        limit << QPointF(toX(irst), toY(diff87Threshold(irst)));
    }
    double pxKnee = toX(m_diffIrs1);
    double pyKnee = toY(diff87Threshold(m_diffIrs1));

    // Fill Trip Region (above boundary)
    QPolygonF tripPoly = limit;
    tripPoly << QPointF(r.right(), r.top()) << QPointF(r.left(), r.top());
    p.setBrush(QColor(230, 80, 80, 35)); // Soft red
    p.setPen(Qt::NoPen);
    p.drawPolygon(tripPoly);

    // Fill Restraint Region (below boundary)
    QPolygonF restPoly = limit;
    restPoly << QPointF(r.right(), r.bottom()) << QPointF(r.left(), r.bottom());
    p.setBrush(QColor(40, 160, 220, 20)); // Soft cyan
    p.drawPolygon(restPoly);

    // Draw Knee Point vertical dashed line
    p.setPen(QPen(QColor(180, 180, 80, 120), 1, Qt::DashLine));
    p.drawLine(QPointF(pxKnee, r.bottom()), QPointF(pxKnee, pyKnee));

    // Draw the unrestrained trip
    if (m_diffU87p > 0.0) {
        p.setPen(QPen(QColor(230, 80, 80, 160), 1, Qt::DotLine));
        p.drawLine(QPointF(r.left(), toY(m_diffU87p)), QPointF(r.right(), toY(m_diffU87p)));
    }

    // Draw Characteristic Line
    p.setPen(QPen(QColor(230, 80, 80), 2));
    p.setBrush(Qt::NoBrush);
    p.drawPolyline(limit);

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
        bool trip = (hIop >= diff87Threshold(hIrst));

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
