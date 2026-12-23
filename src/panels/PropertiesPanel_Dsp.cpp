#include "stdafx.h"
#include "PropertiesPanel.h"
#include "../nodes/NodeBase.h"
#include "../nodes/NodePin.h"
#include "../nodes/NodeConnection.h"
#include "../elements/LogicNodes.h"
#include "../elements/FilterDesign.h"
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

void PropertiesPanel::addLpfRows(NodeBase* lpf)
{
    DspPlotWidget* plot = new DspPlotWidget();
    plot->setLpfStepResponse(lpf->getProperty("alpha").toDouble(), m_scanRateHz);

    QDoubleSpinBox* alphaSpin = new QDoubleSpinBox();
    alphaSpin->setRange(0.001, 1.0);
    alphaSpin->setSingleStep(0.05);
    alphaSpin->setDecimals(4);
    alphaSpin->setValue(lpf->getProperty("alpha").toDouble());

    QDoubleSpinBox* fcSpin = new QDoubleSpinBox();
    fcSpin->setRange(0.1, m_scanRateHz / 2.0);
    fcSpin->setDecimals(2);
    fcSpin->setSuffix(" Hz");
    double initialFc = (-std::log(1.0 - qBound(0.0001, lpf->getProperty("alpha").toDouble(), 0.9999)) / (2.0 * 3.141592653589793)) * m_scanRateHz;
    fcSpin->setValue(initialFc);

    auto updateFromAlpha = [this, lpf, fcSpin, plot](double a) {
        double fc = (-std::log(1.0 - qBound(0.0001, a, 0.9999)) / (2.0 * 3.141592653589793)) * m_scanRateHz;
        fcSpin->blockSignals(true);
        fcSpin->setValue(fc);
        fcSpin->blockSignals(false);
        plot->setLpfStepResponse(a, m_scanRateHz);
    };

    connect(alphaSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, lpf, updateFromAlpha](double v) {
        if (!m_updating) { lpf->setProperty("alpha", v); notifyNodeChanged("alpha", v); updateFromAlpha(v); }
    });
    addBoundTableRow("Alpha (Smoothing)", "alpha", alphaSpin);

    connect(fcSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, lpf, alphaSpin, plot](double fc) {
        if (!m_updating) {
            double a = 1.0 - std::exp(-2.0 * 3.141592653589793 * fc / m_scanRateHz);
            a = qBound(0.001, a, 1.0);
            alphaSpin->blockSignals(true);
            alphaSpin->setValue(a);
            alphaSpin->blockSignals(false);
            lpf->setProperty("alpha", a);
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
        lpf->setProperty("alpha", a);
        notifyNodeChanged("alpha", a);
        plot->setLpfStepResponse(a, m_scanRateHz);
    });
    addPlotTableRow(plot, 135);
}

void PropertiesPanel::addBiquadRows(NodeBase* biq)
{
    DspPlotWidget* plot = new DspPlotWidget();
    plot->setBiquadData(biq->getProperty("b0").toDouble(), biq->getProperty("b1").toDouble(), biq->getProperty("b2").toDouble(), biq->getProperty("a1").toDouble(), biq->getProperty("a2").toDouble(), m_scanRateHz);

    QComboBox* typeCombo = new QComboBox();
    typeCombo->addItems({"Lowpass", "Highpass", "Bandpass", "Notch", "Peaking EQ", "Custom"});
    typeCombo->setToolTip("Calculates the coefficients. The cutoff and Q come from the filter designer (100 Hz and 0.707 at first).");
    typeCombo->setCurrentText(biq->getProperty("filter_type").toString());
    connect(typeCombo, &QComboBox::currentTextChanged, this, [this, biq](const QString& text) {
        if (m_updating) return;
        biq->setProperty("filter_type", text);
        FilterDesign::designBiquad(*biq, m_scanRateHz);
        notifyNodeChanged("filter_type", text);
        scheduleUpdateProperties();
    });
    addTableRow("Filter Characteristic", typeCombo);

    auto updatePlot = [this, biq, plot]() {
        plot->setBiquadData(biq->getProperty("b0").toDouble(), biq->getProperty("b1").toDouble(), biq->getProperty("b2").toDouble(), biq->getProperty("a1").toDouble(), biq->getProperty("a2").toDouble(), m_scanRateHz);
    };

    auto addCoeff = [&](const QString& label, const QString& prop, double val) {
        QDoubleSpinBox* spin = new QDoubleSpinBox();
        spin->setRange(-100.0, 100.0);
        spin->setDecimals(5);
        spin->setSingleStep(0.05);
        spin->setValue(val);
        connect(spin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, biq, prop, updatePlot, typeCombo](double v) {
            if (m_updating) return;
            biq->setProperty(prop, v);
            biq->setProperty("filter_type", "Custom");
            const QSignalBlocker blocker(typeCombo);
            typeCombo->setCurrentText("Custom");
            notifyNodeChanged(prop, v);
            updatePlot();
        });
        addBoundTableRow(label, prop, spin);
    };
    addCoeff("b0 (Numerator 0)", "b0", biq->getProperty("b0").toDouble());
    addCoeff("b1 (Numerator 1)", "b1", biq->getProperty("b1").toDouble());
    addCoeff("b2 (Numerator 2)", "b2", biq->getProperty("b2").toDouble());
    addCoeff("a1 (Denominator 1)", "a1", biq->getProperty("a1").toDouble());
    addCoeff("a2 (Denominator 2)", "a2", biq->getProperty("a2").toDouble());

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
}

void PropertiesPanel::addFirRows(NodeBase* fir)
{
    DspPlotWidget* plot = new DspPlotWidget();
    plot->setFirData(FilterDesign::firCoefficients(*fir), m_scanRateHz, fir->getProperty("cutoff_hz", 100.0).toDouble());

    auto updatePlot = [this, fir, plot]() {
        plot->setFirData(FilterDesign::firCoefficients(*fir), m_scanRateHz, fir->getProperty("cutoff_hz", 100.0).toDouble());
    };

    QComboBox* typeCombo = new QComboBox();
    QSpinBox* tapsSpin = new QSpinBox();
    QLineEdit* coeffEdit = new QLineEdit(fir->getProperty("coefficients").toString());

    // The program contains only the coefficients, so every other setting has to update them
    auto redesign = [this, fir, updatePlot, tapsSpin, coeffEdit]() {
        if (fir->getProperty("filter_type").toString() != "Custom") {
            FilterDesign::designFir(*fir, m_scanRateHz);
            const QSignalBlocker taps(tapsSpin), coefficients(coeffEdit);
            tapsSpin->setValue(FilterDesign::firTaps(*fir));
            coeffEdit->setText(fir->getProperty("coefficients").toString());
            notifyNodeChanged("coefficients", fir->getProperty("coefficients").toString());
        }
        updatePlot();
    };

    typeCombo->addItems({"Lowpass", "Highpass", "Bandpass", "Bandstop", "Moving Average", "Custom"});
    typeCombo->setCurrentText(fir->getProperty("filter_type").toString());
    connect(typeCombo, &QComboBox::currentTextChanged, this, [this, fir, redesign](const QString& text) {
        if (!m_updating) { fir->setProperty("filter_type", text); notifyNodeChanged("filter_type", text); redesign(); }
    });
    addTableRow("Filter Type", typeCombo);

    QComboBox* winCombo = new QComboBox();
    winCombo->addItems({"Hamming", "Hann", "Blackman", "Rectangular"});
    winCombo->setCurrentText(fir->getProperty("window_type").toString());
    connect(winCombo, &QComboBox::currentTextChanged, this, [this, fir, redesign](const QString& text) {
        if (!m_updating) { fir->setProperty("window_type", text); notifyNodeChanged("window_type", text); redesign(); }
    });
    addTableRow("Window Function", winCombo);

    tapsSpin->setRange(2, 128);
    tapsSpin->setValue(FilterDesign::firTaps(*fir));
    connect(tapsSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, fir, redesign](int v) {
        if (!m_updating) { FilterDesign::setFirTaps(*fir, v); notifyNodeChanged("taps", v); redesign(); }
    });
    addBoundTableRow("Taps Count", "taps", tapsSpin);

    QDoubleSpinBox* cut1Spin = new QDoubleSpinBox();
    cut1Spin->setRange(0.1, m_scanRateHz / 2.0);
    cut1Spin->setSuffix(" Hz");
    cut1Spin->setValue(fir->getProperty("cutoff_hz", 100.0).toDouble());
    connect(cut1Spin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, fir, redesign](double v) {
        if (!m_updating) { fir->setProperty("cutoff_hz", v); notifyNodeChanged("cutoff_hz", v); redesign(); }
    });
    addBoundTableRow("Cutoff Freq (fc)", "cutoff_hz", cut1Spin);

    QDoubleSpinBox* cut2Spin = new QDoubleSpinBox();
    cut2Spin->setRange(0.1, m_scanRateHz / 2.0);
    cut2Spin->setSuffix(" Hz");
    cut2Spin->setValue(fir->getProperty("cutoff2_hz", 200.0).toDouble());
    connect(cut2Spin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, fir, redesign](double v) {
        if (!m_updating) { fir->setProperty("cutoff2_hz", v); notifyNodeChanged("cutoff2_hz", v); redesign(); }
    });
    addBoundTableRow("Secondary Freq (fc2)", "cutoff2_hz", cut2Spin);

    coeffEdit->setPlaceholderText("h[0], h[1], ...");
    connect(coeffEdit, &QLineEdit::textChanged, this, [this, fir, updatePlot, typeCombo](const QString& t) {
        if (m_updating) return;
        fir->setProperty("coefficients", t);
        fir->setProperty("filter_type", "Custom");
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
}
