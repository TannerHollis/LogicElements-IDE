#include "stdafx.h"
#include "PropertiesPanel.h"
#include "../nodes/NodeBase.h"
#include "../elements/LogicNodes.h"
#include "DspPlotWidget.h"
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QComboBox>
#include <algorithm>
#include <cmath>

using namespace LogicElements;

void PropertiesPanel::populateConditioningProperties(NodeBase* node)
{
    if (!node) return;

    if (auto* rate = qobject_cast<RateLimiterNode*>(node)) {
        DspPlotWidget* plot = new DspPlotWidget();
        plot->setRateLimiterData(rate->risingRate(), rate->fallingRate());

        auto updatePlot = [rate, plot]() {
            plot->setRateLimiterData(rate->risingRate(), rate->fallingRate());
        };

        QDoubleSpinBox* riseSpin = new QDoubleSpinBox();
        riseSpin->setRange(0.001, 100000.0);
        riseSpin->setDecimals(3);
        riseSpin->setValue(rate->risingRate());
        connect(riseSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, rate, updatePlot](double v) {
            if (!m_updating) { rate->setRisingRate(v); notifyNodeChanged("rising_rate", v); updatePlot(); }
        });
        addBoundTableRow("Max Rise Rate (/scan)", "rising_rate", riseSpin);

        QDoubleSpinBox* fallSpin = new QDoubleSpinBox();
        fallSpin->setRange(0.001, 100000.0);
        fallSpin->setDecimals(3);
        fallSpin->setValue(rate->fallingRate());
        connect(fallSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, rate, updatePlot](double v) {
            if (!m_updating) { rate->setFallingRate(v); notifyNodeChanged("falling_rate", v); updatePlot(); }
        });
        addBoundTableRow("Max Fall Rate (/scan)", "falling_rate", fallSpin);
        addPlotTableRow(plot, 130);

    } else if (auto* dead = qobject_cast<DeadbandNode*>(node)) {
        DspPlotWidget* plot = new DspPlotWidget();
        plot->setDeadbandData(dead->threshold(), dead->center());

        auto updatePlot = [dead, plot]() {
            plot->setDeadbandData(dead->threshold(), dead->center());
        };

        QDoubleSpinBox* thSpin = new QDoubleSpinBox();
        thSpin->setRange(0.0, 100000.0);
        thSpin->setDecimals(4);
        thSpin->setValue(dead->threshold());
        connect(thSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, dead, updatePlot](double v) {
            if (!m_updating) { dead->setThreshold(v); notifyNodeChanged("threshold", v); updatePlot(); }
        });
        addBoundTableRow("Threshold (+/-)", "threshold", thSpin);

        QDoubleSpinBox* centerSpin = new QDoubleSpinBox();
        centerSpin->setRange(-100000.0, 100000.0);
        centerSpin->setDecimals(4);
        centerSpin->setValue(dead->center());
        connect(centerSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, dead, updatePlot](double v) {
            if (!m_updating) { dead->setCenter(v); notifyNodeChanged("center", v); updatePlot(); }
        });
        addBoundTableRow("Center Baseline", "center", centerSpin);
        addPlotTableRow(plot, 130);

    } else if (auto* wash = qobject_cast<WashoutNode*>(node)) {
        DspPlotWidget* plot = new DspPlotWidget();
        plot->setWashoutStepResponse(wash->alpha(), m_scanRateHz);

        QDoubleSpinBox* alphaSpin = new QDoubleSpinBox();
        alphaSpin->setRange(0.001, 1.0);
        alphaSpin->setSingleStep(0.05);
        alphaSpin->setDecimals(4);
        alphaSpin->setValue(wash->alpha());
        connect(alphaSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, wash, plot](double v) {
            if (!m_updating) {
                wash->setAlpha(v);
                notifyNodeChanged("alpha", v);
                plot->setWashoutStepResponse(v, m_scanRateHz);
            }
        });
        addBoundTableRow("Washout Alpha", "alpha", alphaSpin);
        addPlotTableRow(plot, 130);

    } else if (auto* peak = qobject_cast<PeakDetectorNode*>(node)) {
        QDoubleSpinBox* decaySpin = new QDoubleSpinBox();
        decaySpin->setRange(0.0001, 1.0);
        decaySpin->setSingleStep(0.01);
        decaySpin->setDecimals(4);
        decaySpin->setValue(peak->decayRate());
        connect(decaySpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, peak](double v) {
            if (!m_updating) { peak->setDecayRate(v); notifyNodeChanged("decay_rate", v); }
        });
        addBoundTableRow("Decay Factor (/scan)", "decay_rate", decaySpin);

    } else if (auto* rms = qobject_cast<RmsNode*>(node)) {
        QSpinBox* wszSpin = new QSpinBox();
        wszSpin->setRange(1, 128);
        wszSpin->setValue(rms->windowSize());
        connect(wszSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, rms](int v) {
            if (!m_updating) { rms->setWindowSize(v); notifyNodeChanged("window_size", v); }
        });
        addBoundTableRow("RMS Window Samples", "window_size", wszSpin);

    } else if (auto* med = qobject_cast<MedianFilterNode*>(node)) {
        QSpinBox* wszSpin = new QSpinBox();
        wszSpin->setRange(3, 15);
        wszSpin->setSingleStep(2);
        wszSpin->setValue(med->windowSize());
        connect(wszSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, med](int v) {
            if (v % 2 == 0) v += 1;
            if (!m_updating) { med->setWindowSize(v); notifyNodeChanged("window_size", v); }
        });
        addBoundTableRow("Window Length (Odd)", "window_size", wszSpin);

    } else if (auto* deriv = qobject_cast<DerivativeNode*>(node)) {
        QDoubleSpinBox* alphaSpin = new QDoubleSpinBox();
        alphaSpin->setRange(0.001, 1.0);
        alphaSpin->setSingleStep(0.05);
        alphaSpin->setDecimals(4);
        alphaSpin->setValue(deriv->alpha());
        connect(alphaSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, deriv](double v) {
            if (!m_updating) { deriv->setAlpha(v); notifyNodeChanged("alpha", v); }
        });
        addBoundTableRow("Filter Alpha", "alpha", alphaSpin);

        QDoubleSpinBox* gainSpin = new QDoubleSpinBox();
        gainSpin->setRange(0.0001, 100000.0);
        gainSpin->setDecimals(4);
        gainSpin->setValue(deriv->gain());
        connect(gainSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, deriv](double v) {
            if (!m_updating) { deriv->setGain(v); notifyNodeChanged("gain", v); }
        });
        addBoundTableRow("Derivative Gain (1/dt)", "gain", gainSpin);

    } else if (auto* zc = qobject_cast<ZeroCrossingNode*>(node)) {
        QDoubleSpinBox* hystSpin = new QDoubleSpinBox();
        hystSpin->setRange(0.0001, 10000.0);
        hystSpin->setDecimals(4);
        hystSpin->setValue(zc->hysteresis());
        connect(hystSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, zc](double v) {
            if (!m_updating) { zc->setHysteresis(v); notifyNodeChanged("hysteresis", v); }
        });
        addBoundTableRow("Hysteresis (+/-)", "hysteresis", hystSpin);

    } else if (auto* lut = qobject_cast<Lut1DNode*>(node)) {
        DspPlotWidget* plot = new DspPlotWidget();

        auto parseLutPoints = [](const QString& str) -> QVector<QPointF> {
            QVector<QPointF> pts;
            const QStringList pairs = str.split(',', Qt::SkipEmptyParts);
            for (const QString& pair : pairs) {
                const QStringList xy = pair.split(':', Qt::SkipEmptyParts);
                if (xy.size() == 2) {
                    bool okX = false, okY = false;
                    double x = xy[0].trimmed().toDouble(&okX);
                    double y = xy[1].trimmed().toDouble(&okY);
                    if (okX && okY) pts.append(QPointF(x, y));
                }
            }
            std::sort(pts.begin(), pts.end(), [](const QPointF& a, const QPointF& b) {
                return a.x() < b.x();
            });
            return pts;
        };
        plot->setTransferCurveData(parseLutPoints(lut->points()));

        QLineEdit* ptsEdit = new QLineEdit(lut->points());
        ptsEdit->setPlaceholderText("e.g. 0:0, 50:100, 100:250");
        connect(ptsEdit, &QLineEdit::textChanged, this, [this, lut, plot, parseLutPoints](const QString& t) {
            if (!m_updating) {
                lut->setPoints(t);
                notifyNodeChanged("points", t);
                plot->setTransferCurveData(parseLutPoints(t));
            }
        });
        addTableRow("Points (X:Y, ...)", ptsEdit);
        addPlotTableRow(plot, 130);

    } else if (auto* tot = qobject_cast<TotalizerNode*>(node)) {
        QComboBox* tbCombo = new QComboBox();
        tbCombo->addItem("Seconds (1s)", 1.0);
        tbCombo->addItem("Minutes (60s)", 60.0);
        tbCombo->addItem("Hours (3600s)", 3600.0);
        double tb = tot->timeBase();
        if (std::abs(tb - 3600.0) < 1.0) tbCombo->setCurrentIndex(2);
        else if (std::abs(tb - 1.0) < 0.1) tbCombo->setCurrentIndex(0);
        else tbCombo->setCurrentIndex(1);
        connect(tbCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, tot, tbCombo](int idx) {
            if (!m_updating && idx >= 0) {
                double val = tbCombo->itemData(idx).toDouble();
                tot->setTimeBase(val);
                notifyNodeChanged("time_base", val);
                notifyNodeChanged("time_base_sec", val);
            }
        });
        addTableRow("Time Base", tbCombo);

        QDoubleSpinBox* scaleSpin = new QDoubleSpinBox();
        scaleSpin->setRange(-100000.0, 100000.0);
        scaleSpin->setDecimals(4);
        scaleSpin->setValue(tot->scale());
        connect(scaleSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, tot](double v) {
            if (!m_updating) { tot->setScale(v); notifyNodeChanged("scale", v); notifyNodeChanged("scale_factor", v); }
        });
        addBoundTableRow("Scale Multiplier", "scale", scaleSpin);

        QDoubleSpinBox* limSpin = new QDoubleSpinBox();
        limSpin->setRange(0.0, 1000000000.0);
        limSpin->setDecimals(2);
        limSpin->setValue(tot->maxLimit());
        connect(limSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, tot](double v) {
            if (!m_updating) { tot->setMaxLimit(v); notifyNodeChanged("max_limit", v); }
        });
        addBoundTableRow("Max Limit (0=Off)", "max_limit", limSpin);

    } else if (auto* mm = qobject_cast<MinMaxHoldNode*>(node)) {
        QComboBox* modeCombo = new QComboBox();
        modeCombo->addItem("Peak Maximum (0)", 0);
        modeCombo->addItem("Peak Minimum (1)", 1);
        modeCombo->addItem("Span / Range (2)", 2);
        modeCombo->setCurrentIndex(mm->mode() >= 0 && mm->mode() <= 2 ? mm->mode() : 0);
        connect(modeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, mm, modeCombo](int idx) {
            if (!m_updating && idx >= 0) {
                int m = modeCombo->itemData(idx).toInt();
                mm->setMode(m);
                notifyNodeChanged("mode", m);
            }
        });
        addTableRow("Tracking Mode", modeCombo);
    }
}
