#include "stdafx.h"
#include "PropertiesPanel.h"
#include "../nodes/NodeBase.h"
#include "../nodes/NodePin.h"
#include "../nodes/NodeConnection.h"
#include "../elements/LogicNodes.h"
#include "../boards/BoardProfile.h"
#include "../styles/ThemeManager.h"
#include "DspPlotWidget.h"
#include "DspFilterDesignerDialog.h"
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QHBoxLayout>
#include <cmath>
#include <algorithm>

using namespace LogicElements;

void PropertiesPanel::populateDspProperties(NodeBase* node)
{
    if (!node) return;

    if (auto* lpf = qobject_cast<LpfNode*>(node)) {
        DspPlotWidget* plot = new DspPlotWidget();
        plot->setLpfStepResponse(lpf->alpha(), m_scanRateHz);

        QDoubleSpinBox* alphaSpin = new QDoubleSpinBox();
        alphaSpin->setRange(0.001, 1.0);
        alphaSpin->setSingleStep(0.05);
        alphaSpin->setDecimals(4);
        alphaSpin->setValue(lpf->alpha());

        QDoubleSpinBox* fcSpin = new QDoubleSpinBox();
        fcSpin->setRange(0.1, m_scanRateHz / 2.0);
        fcSpin->setDecimals(2);
        fcSpin->setSuffix(" Hz");
        double initialFc = (-std::log(1.0 - qBound(0.0001, lpf->alpha(), 0.9999)) / (2.0 * 3.141592653589793)) * m_scanRateHz;
        fcSpin->setValue(initialFc);

        auto updateFromAlpha = [this, lpf, fcSpin, plot](double a) {
            double fc = (-std::log(1.0 - qBound(0.0001, a, 0.9999)) / (2.0 * 3.141592653589793)) * m_scanRateHz;
            fcSpin->blockSignals(true);
            fcSpin->setValue(fc);
            fcSpin->blockSignals(false);
            plot->setLpfStepResponse(a, m_scanRateHz);
        };

        connect(alphaSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, lpf, updateFromAlpha](double v) {
            if (!m_updating) { lpf->setAlpha(v); notifyNodeChanged("alpha", v); updateFromAlpha(v); }
        });
        addBoundTableRow("Alpha (Smoothing)", "alpha", alphaSpin);

        connect(fcSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, lpf, alphaSpin, plot](double fc) {
            if (!m_updating) {
                double a = 1.0 - std::exp(-2.0 * 3.141592653589793 * fc / m_scanRateHz);
                a = qBound(0.001, a, 1.0);
                alphaSpin->blockSignals(true);
                alphaSpin->setValue(a);
                alphaSpin->blockSignals(false);
                lpf->setAlpha(a);
                notifyNodeChanged("alpha", a);
                plot->setLpfStepResponse(a, m_scanRateHz);
            }
        });
        addBoundTableRow("Cutoff Frequency", "cutoff_hz", fcSpin, [this, lpf, alphaSpin, plot](const QVariant& v) {
            double fc = v.toDouble();
            double a = 1.0 - std::exp(-2.0 * 3.141592653589793 * fc / m_scanRateHz);
            a = qBound(0.001, a, 1.0);
            alphaSpin->blockSignals(true);
            alphaSpin->setValue(a);
            alphaSpin->blockSignals(false);
            lpf->setAlpha(a);
            notifyNodeChanged("alpha", a);
            plot->setLpfStepResponse(a, m_scanRateHz);
        });
        addPlotTableRow(plot, 135);

    } else if (auto* biq = qobject_cast<BiquadNode*>(node)) {
        DspPlotWidget* plot = new DspPlotWidget();
        plot->setBiquadData(biq->b0(), biq->b1(), biq->b2(), biq->a1(), biq->a2(), m_scanRateHz);

        QComboBox* typeCombo = new QComboBox();
        typeCombo->addItems({"Lowpass", "Highpass", "Bandpass", "Notch", "Peaking EQ", "Custom"});
        typeCombo->setToolTip("Calculates the coefficients. The cutoff and Q come from the filter designer (100 Hz and 0.707 at first).");
        typeCombo->setCurrentText(biq->filterType());
        connect(typeCombo, &QComboBox::currentTextChanged, this, [this, biq](const QString& text) {
            if (m_updating) return;
            biq->setFilterType(text);
            biq->designFilter(m_scanRateHz);
            notifyNodeChanged("filter_type", text);
            scheduleUpdateProperties();
        });
        addTableRow("Filter Characteristic", typeCombo);

        auto updatePlot = [this, biq, plot]() {
            plot->setBiquadData(biq->b0(), biq->b1(), biq->b2(), biq->a1(), biq->a2(), m_scanRateHz);
        };

        auto addCoeff = [&](const QString& label, const QString& prop, double val, auto setter) {
            QDoubleSpinBox* spin = new QDoubleSpinBox();
            spin->setRange(-100.0, 100.0);
            spin->setDecimals(5);
            spin->setSingleStep(0.05);
            spin->setValue(val);
            connect(spin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, biq, prop, setter, updatePlot, typeCombo](double v) {
                if (m_updating) return;
                (biq->*setter)(v);
                biq->setFilterType("Custom");
                const QSignalBlocker blocker(typeCombo);
                typeCombo->setCurrentText("Custom");
                notifyNodeChanged(prop, v);
                updatePlot();
            });
            addBoundTableRow(label, prop, spin);
        };
        addCoeff("b0 (Numerator 0)", "b0", biq->b0(), &BiquadNode::setB0);
        addCoeff("b1 (Numerator 1)", "b1", biq->b1(), &BiquadNode::setB1);
        addCoeff("b2 (Numerator 2)", "b2", biq->b2(), &BiquadNode::setB2);
        addCoeff("a1 (Denominator 1)", "a1", biq->a1(), &BiquadNode::setA1);
        addCoeff("a2 (Denominator 2)", "a2", biq->a2(), &BiquadNode::setA2);

        const auto& theme = ThemeManager::instance()->currentTheme();
        QPushButton* designerBtn = new QPushButton("Open Filter Designer...");
        designerBtn->setStyleSheet(QString("background-color: %1; color: #ffffff; font-weight: bold; padding: 4px 10px; border-radius: 3px; font-size: 11px; border: none;").arg(theme.primaryAccent.name()));
        connect(designerBtn, &QPushButton::clicked, this, [this, biq]() {
            DspFilterDesignerDialog dlg(biq, m_scanRateHz, this);
            connect(&dlg, &DspFilterDesignerDialog::filterApplied, this, [this]() {
                updateProperties();
            });
            dlg.exec();
        });
        addTableRow("", designerBtn);
        addPlotTableRow(plot, 140);

    } else if (auto* fir = qobject_cast<FirFilterNode*>(node)) {
        DspPlotWidget* plot = new DspPlotWidget();
        plot->setFirData(fir->parsedCoefficients(), m_scanRateHz, fir->cutoffHz());

        auto updatePlot = [this, fir, plot]() {
            plot->setFirData(fir->parsedCoefficients(), m_scanRateHz, fir->cutoffHz());
        };

        QComboBox* typeCombo = new QComboBox();
        QSpinBox* tapsSpin = new QSpinBox();
        QLineEdit* coeffEdit = new QLineEdit(fir->coefficients());

        // The program contains only the coefficients, so every other setting has to update them
        auto redesign = [this, fir, updatePlot, tapsSpin, coeffEdit]() {
            if (fir->filterType() != "Custom") {
                fir->designFilter(m_scanRateHz);
                const QSignalBlocker taps(tapsSpin), coefficients(coeffEdit);
                tapsSpin->setValue(fir->taps());
                coeffEdit->setText(fir->coefficients());
                notifyNodeChanged("coefficients", fir->coefficients());
            }
            updatePlot();
        };

        typeCombo->addItems({"Lowpass", "Highpass", "Bandpass", "Bandstop", "Moving Average", "Custom"});
        typeCombo->setCurrentText(fir->filterType());
        connect(typeCombo, &QComboBox::currentTextChanged, this, [this, fir, redesign](const QString& text) {
            if (!m_updating) { fir->setFilterType(text); notifyNodeChanged("filter_type", text); redesign(); }
        });
        addTableRow("Filter Type", typeCombo);

        QComboBox* winCombo = new QComboBox();
        winCombo->addItems({"Hamming", "Hann", "Blackman", "Rectangular"});
        winCombo->setCurrentText(fir->windowType());
        connect(winCombo, &QComboBox::currentTextChanged, this, [this, fir, redesign](const QString& text) {
            if (!m_updating) { fir->setWindowType(text); notifyNodeChanged("window_type", text); redesign(); }
        });
        addTableRow("Window Function", winCombo);

        tapsSpin->setRange(2, 128);
        tapsSpin->setValue(fir->taps());
        connect(tapsSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, fir, redesign](int v) {
            if (!m_updating) { fir->setTaps(v); notifyNodeChanged("taps", v); redesign(); }
        });
        addBoundTableRow("Taps Count", "taps", tapsSpin);

        QDoubleSpinBox* cut1Spin = new QDoubleSpinBox();
        cut1Spin->setRange(0.1, m_scanRateHz / 2.0);
        cut1Spin->setSuffix(" Hz");
        cut1Spin->setValue(fir->cutoffHz());
        connect(cut1Spin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, fir, redesign](double v) {
            if (!m_updating) { fir->setCutoffHz(v); notifyNodeChanged("cutoff_hz", v); redesign(); }
        });
        addBoundTableRow("Cutoff Freq (fc)", "cutoff_hz", cut1Spin);

        QDoubleSpinBox* cut2Spin = new QDoubleSpinBox();
        cut2Spin->setRange(0.1, m_scanRateHz / 2.0);
        cut2Spin->setSuffix(" Hz");
        cut2Spin->setValue(fir->cutoff2Hz());
        connect(cut2Spin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, fir, redesign](double v) {
            if (!m_updating) { fir->setCutoff2Hz(v); notifyNodeChanged("cutoff2_hz", v); redesign(); }
        });
        addBoundTableRow("Secondary Freq (fc2)", "cutoff2_hz", cut2Spin);

        coeffEdit->setPlaceholderText("h[0], h[1], ...");
        connect(coeffEdit, &QLineEdit::textChanged, this, [this, fir, updatePlot, typeCombo](const QString& t) {
            if (m_updating) return;
            fir->setCoefficients(t);
            fir->setFilterType("Custom");
            const QSignalBlocker blocker(typeCombo);
            typeCombo->setCurrentText("Custom");
            notifyNodeChanged("coefficients", t);
            updatePlot();
        });
        addTableRow("Coefficients", coeffEdit);

        QWidget* btnWidget = new QWidget();
        QHBoxLayout* bLayout = new QHBoxLayout(btnWidget);
        bLayout->setContentsMargins(0, 0, 0, 0);
        bLayout->setSpacing(4);

        const auto& theme = ThemeManager::instance()->currentTheme();
        QPushButton* synthBtn = new QPushButton("Synthesize");
        synthBtn->setStyleSheet(QString("background-color: %1; color: %2; border: 1px solid %3; font-weight: bold; padding: 3px 8px; border-radius: 3px; font-size: 10px;")
            .arg(theme.surfaceVariantBg.name(), theme.textPrimary.name(), theme.borderColor.name()));
        connect(synthBtn, &QPushButton::clicked, this, [redesign]() { redesign(); });

        QPushButton* designerBtn = new QPushButton("Open Filter Designer...");
        designerBtn->setStyleSheet(QString("background-color: %1; color: #ffffff; font-weight: bold; padding: 3px 8px; border-radius: 3px; font-size: 10px; border: none;")
            .arg(theme.primaryAccent.name()));
        connect(designerBtn, &QPushButton::clicked, this, [this, fir]() {
            DspFilterDesignerDialog dlg(fir, m_scanRateHz, this);
            connect(&dlg, &DspFilterDesignerDialog::filterApplied, this, [this]() {
                updateProperties();
            });
            dlg.exec();
        });

        bLayout->addWidget(synthBtn);
        bLayout->addWidget(designerBtn);
        addTableRow("", btnWidget);

        addPlotTableRow(plot, 140);

    } else if (auto* mavg = qobject_cast<MovingAvgNode*>(node)) {
        DspPlotWidget* plot = new DspPlotWidget();
        auto updatePlot = [this, mavg, plot]() {
            int sz = mavg->windowSize();
            if (sz < 1) sz = 1;
            QVector<double> c(sz, 1.0 / sz);
            plot->setFirData(c, m_scanRateHz);
        };
        updatePlot();

        QSpinBox* wszSpin = new QSpinBox();
        wszSpin->setRange(1, 64);
        wszSpin->setValue(mavg->windowSize());
        connect(wszSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, mavg, updatePlot](int v) {
            if (!m_updating) { mavg->setWindowSize(v); notifyNodeChanged("window_size", v); updatePlot(); }
        });
        addBoundTableRow("Window Length (Taps)", "window_size", wszSpin);
        addPlotTableRow(plot, 130);

    } else {
        populateConditioningProperties(node);
    }
}
