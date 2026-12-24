#pragma once

#include <QtWidgets/QWidget>
#include <QtCore/QVector>
#include <QtCore/QPointF>
#include <QtGui/QColor>
#include <QtGui/QPainterPath>
#include "../styles/ThemeColors.h"

namespace LogicElements {

enum class DspPlotMode {
    FirFrequencyResponse,
    BiquadFrequencyResponse,
    TransferCurve,
    StepResponse,
    OvercurrentTcc,
    Diff87Restraint,
    Dist21Mho,
    DistanceZone,
    Empty
};

class DspPlotWidget : public QWidget
{
    Q_OBJECT

public:
    explicit DspPlotWidget(QWidget* parent = nullptr);

    void setFirData(const QVector<double>& coeffs, double sampleRateHz = 1000.0, double cutoffMarkerHz = 0.0);
    void setBiquadData(double b0, double b1, double b2, double a1, double a2, double sampleRateHz = 1000.0, double cutoffMarkerHz = 0.0);
    void setTransferCurveData(const QVector<QPointF>& points, const QString& xLabel = "Input", const QString& yLabel = "Output");
    void setDeadbandData(double threshold, double center = 0.0);
    void setRateLimiterData(double risingRate, double fallingRate);
    void setPidStepResponse(double kp, double ki, double kd, double tsSec = 0.01, double outMin = -100.0, double outMax = 100.0);
    void setLpfStepResponse(double alpha, double sampleRateHz = 1000.0);
    void setWashoutStepResponse(double alpha, double sampleRateHz = 1000.0);
    void setOvercurrentData(double pickup, double timeDial, const QString& curveType, double a = 0.14, double b = 0.0, double p = 0.02);
    /** u87p = 0 means that there is no unrestrained trip. */
    void setDiff87Data(double o87p, double slp1, double slp2, double irs1, double u87p = 0.0, bool slopeFromZero = false);
    /** Operate current above which the 87 element trips at this restraint current. */
    double diff87Threshold(double restraint) const;
    /** Coefficients A, B, and p of a standard overcurrent curve. False if there is no curve with this name. */
    static bool overcurrentCurve(const QString& name, double& a, double& b, double& p);
    void setDist21Data(double reach, double lineAngleDeg, double offset = 0.0, double offsetAngleDeg = 75.0);
    /** A zone of DISTANCE_21. Index 0: the loops between phases, 1: the loops to ground. Shapes: 0 off, 1 mho, 2 quadrilateral, 3 both */
    struct DistanceZone {
        double lineAngle = 84.0, tilt = -3.0;
        bool reverse = false;
        int shape[2] = {1, 1};
        double reach[2] = {6.24, 6.24}, resistance[2] = {6.24, 12.48};
    };
    void setDistanceData(const DistanceZone& zone);
    /** Where the zone trips, in ohms (R, X), for a fault fed from one end: the memory is the voltage before the fault */
    static QPainterPath distanceArea(const DistanceZone& zone, int loops);
    void clearPlot();

    void setShowStemPlot(bool show) { m_showStemPlot = show; update(); }
    bool showStemPlot() const { return m_showStemPlot; }

    QSize sizeHint() const override { return QSize(260, 140); }
    QSize minimumSizeHint() const override { return QSize(160, 90); }

protected:
    void paintEvent(QPaintEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    const PlotColors m_color = ThemeColors::plot();

    DspPlotMode m_mode = DspPlotMode::Empty;

    // Frequency response
    QVector<QPointF> m_curvePoints; // (FreqHz, MagDb)
    double m_sampleRateHz = 1000.0;
    double m_cutoffMarkerHz = 0.0;
    QVector<double> m_firCoeffs; // for stem plot

    // Transfer curve / Step response
    QVector<QPointF> m_transferPoints;
    QVector<QPointF> m_targetStepPoints;
    QString m_xLabel;
    QString m_yLabel;
    QString m_infoText;

    // Overcurrent (51) TCC
    double m_ocPickup = 1.0;
    double m_ocTimeDial = 1.0;
    QString m_ocCurveType;
    double m_ocA = 0.14;
    double m_ocB = 0.0;
    double m_ocP = 0.02;

    // Differential (87) Restraint
    double m_diffO87p = 0.30;
    double m_diffSlp1 = 0.25;
    double m_diffSlp2 = 0.60;
    double m_diffIrs1 = 1.50;
    double m_diffU87p = 0.0;
    bool m_diffFromZero = false;

    // Distance (21) Mho
    double m_distReach = 10.0;
    double m_distLineAngle = 75.0;
    double m_distOffset = 0.0;
    double m_distOffsetAngle = 75.0;
    DistanceZone m_zone;

    bool m_showStemPlot = false;
    QPoint m_hoverPos;
    bool m_hasHover = false;

    void computeFirResponse(const QVector<double>& coeffs, double sampleRateHz);
    void computeBiquadResponse(double b0, double b1, double b2, double a1, double a2, double sampleRateHz);
    void computePidResponse(double kp, double ki, double kd, double tsSec, double outMin, double outMax);

    void paintFrequencyResponse(QPainter& p, const QRect& rect);
    void paintTransferCurve(QPainter& p, const QRect& rect);
    void paintStepResponse(QPainter& p, const QRect& rect);
    void paintStemPlot(QPainter& p, const QRect& rect);
    void paintOvercurrentTcc(QPainter& p, const QRect& rect);
    void paintDiff87Restraint(QPainter& p, const QRect& rect);
    void paintDist21Mho(QPainter& p, const QRect& rect);
    void paintDistanceZone(QPainter& p, const QRect& rect);
};

} // namespace LogicElements
