#include "stdafx.h"
#include "DspFilterDesignerDialog.h"
#include "DspPlotWidget.h"
#include "../elements/LogicNodes.h"
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QMessageBox>
#include <QtGui/QGuiApplication>
#include <QtGui/QClipboard>
#include <QtCore/QRegularExpression>
#include <cmath>

namespace LogicElements {

DspFilterDesignerDialog::DspFilterDesignerDialog(NodeBase* node, double sampleRateHz, QWidget* parent)
    : QDialog(parent)
    , m_node(node)
    , m_sampleRateHz(sampleRateHz > 0 ? sampleRateHz : 1000.0)
{
    setWindowTitle(QString("Interactive DSP Filter Designer - %1").arg(node ? node->title() : "Filter"));
    setMinimumSize(780, 520);
    resize(860, 560);

    m_firNode = qobject_cast<FirFilterNode*>(node);
    m_biquadNode = qobject_cast<BiquadNode*>(node);

    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(12, 12, 12, 12);
    mainLayout->setSpacing(10);

    QHBoxLayout* contentLayout = new QHBoxLayout();
    contentLayout->setSpacing(12);

    // Left parameter column
    QWidget* leftContainer = new QWidget();
    QVBoxLayout* leftLayout = new QVBoxLayout(leftContainer);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    leftLayout->setSpacing(8);

    // Right plot column
    QWidget* rightContainer = new QWidget();
    QVBoxLayout* rightLayout = new QVBoxLayout(rightContainer);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->setSpacing(8);

    m_plotWidget = new DspPlotWidget();
    m_plotWidget->setMinimumSize(420, 360);
    rightLayout->addWidget(m_plotWidget, 1);

    contentLayout->addWidget(leftContainer, 1);
    contentLayout->addWidget(rightContainer, 1);
    mainLayout->addLayout(contentLayout, 1);

    if (m_firNode) {
        setupFirUi();
        leftLayout->addWidget(m_firTypeCombo->parentWidget());
    } else if (m_biquadNode) {
        setupBiquadUi();
        leftLayout->addWidget(m_biqTypeCombo->parentWidget());
    }

    // Dialog buttons
    QHBoxLayout* btnLayout = new QHBoxLayout();
    QPushButton* applyBtn = new QPushButton("Apply to Filter");
    applyBtn->setStyleSheet("background-color: #007acc; color: white; font-weight: bold; padding: 6px 16px; border-radius: 3px;");
    connect(applyBtn, &QPushButton::clicked, this, &DspFilterDesignerDialog::onApplyClicked);

    QPushButton* closeBtn = new QPushButton("Close");
    connect(closeBtn, &QPushButton::clicked, this, &QDialog::reject);

    btnLayout->addStretch(1);
    btnLayout->addWidget(applyBtn);
    btnLayout->addWidget(closeBtn);
    mainLayout->addLayout(btnLayout);

    if (m_firNode) {
        onCalculateFirClicked();
    } else if (m_biquadNode) {
        onCalculateBiquadClicked();
    }
}

void DspFilterDesignerDialog::setupFirUi()
{
    QWidget* groupWidget = new QWidget();
    QVBoxLayout* gLayout = new QVBoxLayout(groupWidget);
    gLayout->setContentsMargins(0, 0, 0, 0);
    gLayout->setSpacing(8);

    QGroupBox* specBox = new QGroupBox("FIR Specifications");
    QFormLayout* fLayout = new QFormLayout(specBox);

    m_firTypeCombo = new QComboBox();
    m_firTypeCombo->addItems({"Lowpass", "Highpass", "Bandpass", "Bandstop", "Moving Average", "Custom"});
    m_firTypeCombo->setCurrentText(m_firNode->filterType());
    connect(m_firTypeCombo, &QComboBox::currentTextChanged, this, &DspFilterDesignerDialog::onFirParamsChanged);
    fLayout->addRow("Filter Type:", m_firTypeCombo);

    m_firWindowCombo = new QComboBox();
    m_firWindowCombo->addItems({"Hamming", "Hann", "Blackman", "Rectangular"});
    m_firWindowCombo->setCurrentText(m_firNode->windowType());
    connect(m_firWindowCombo, &QComboBox::currentTextChanged, this, &DspFilterDesignerDialog::onFirParamsChanged);
    fLayout->addRow("Window Function:", m_firWindowCombo);

    m_firTapsSpin = new QSpinBox();
    m_firTapsSpin->setRange(2, 128);
    m_firTapsSpin->setValue(m_firNode->taps());
    connect(m_firTapsSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, &DspFilterDesignerDialog::onFirParamsChanged);
    fLayout->addRow("Taps Count:", m_firTapsSpin);

    m_sampleRateSpin = new QDoubleSpinBox();
    m_sampleRateSpin->setRange(1.0, 1000000.0);
    m_sampleRateSpin->setValue(m_sampleRateHz);
    m_sampleRateSpin->setSuffix(" Hz");
    connect(m_sampleRateSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this](double sr) {
        m_sampleRateHz = sr;
        onFirParamsChanged();
    });
    fLayout->addRow("System Scan Rate:", m_sampleRateSpin);

    m_firCutoff1Spin = new QDoubleSpinBox();
    m_firCutoff1Spin->setRange(0.1, m_sampleRateHz / 2.0);
    m_firCutoff1Spin->setValue(m_firNode->cutoffHz());
    m_firCutoff1Spin->setSuffix(" Hz");
    connect(m_firCutoff1Spin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &DspFilterDesignerDialog::onFirParamsChanged);
    fLayout->addRow("Cutoff Freq (fc):", m_firCutoff1Spin);

    m_firCutoff2Spin = new QDoubleSpinBox();
    m_firCutoff2Spin->setRange(0.1, m_sampleRateHz / 2.0);
    m_firCutoff2Spin->setValue(m_firNode->cutoff2Hz());
    m_firCutoff2Spin->setSuffix(" Hz");
    connect(m_firCutoff2Spin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &DspFilterDesignerDialog::onFirParamsChanged);
    fLayout->addRow("Secondary Freq (fc2):", m_firCutoff2Spin);

    gLayout->addWidget(specBox);

    // Coefficients Box
    QGroupBox* coeffBox = new QGroupBox("Coefficients h[n]");
    QVBoxLayout* cLayout = new QVBoxLayout(coeffBox);

    m_firCoeffsEdit = new QTextEdit();
    m_firCoeffsEdit->setPlaceholderText("Comma-separated coefficients h[0]..h[N-1]");
    m_firCoeffsEdit->setText(m_firNode->coefficients());
    m_firCoeffsEdit->setMaximumHeight(100);
    connect(m_firCoeffsEdit, &QTextEdit::textChanged, this, &DspFilterDesignerDialog::updatePlotFromCoeffs);
    cLayout->addWidget(m_firCoeffsEdit);

    QHBoxLayout* coeffBtnLayout = new QHBoxLayout();
    QPushButton* calcBtn = new QPushButton("Synthesize Windowed-Sinc");
    calcBtn->setStyleSheet("background-color: #2e7d32; color: white; font-weight: bold; padding: 4px 10px;");
    connect(calcBtn, &QPushButton::clicked, this, &DspFilterDesignerDialog::onCalculateFirClicked);

    QPushButton* copyBtn = new QPushButton("Copy CSV");
    connect(copyBtn, &QPushButton::clicked, this, &DspFilterDesignerDialog::onCopyCoeffsClicked);

    QPushButton* pasteBtn = new QPushButton("Paste CSV");
    connect(pasteBtn, &QPushButton::clicked, this, &DspFilterDesignerDialog::onPasteCoeffsClicked);

    m_btnToggleStem = new QPushButton("Show Stem Plot");
    m_btnToggleStem->setCheckable(true);
    connect(m_btnToggleStem, &QPushButton::toggled, this, [this](bool checked) {
        m_plotWidget->setShowStemPlot(checked);
        m_btnToggleStem->setText(checked ? "Show Bode Plot" : "Show Stem Plot");
    });

    coeffBtnLayout->addWidget(calcBtn);
    coeffBtnLayout->addWidget(copyBtn);
    coeffBtnLayout->addWidget(pasteBtn);
    coeffBtnLayout->addWidget(m_btnToggleStem);
    cLayout->addLayout(coeffBtnLayout);

    gLayout->addWidget(coeffBox);
}

void DspFilterDesignerDialog::setupBiquadUi()
{
    QWidget* groupWidget = new QWidget();
    QVBoxLayout* gLayout = new QVBoxLayout(groupWidget);
    gLayout->setContentsMargins(0, 0, 0, 0);
    gLayout->setSpacing(8);

    QGroupBox* specBox = new QGroupBox("Biquad IIR Specifications");
    QFormLayout* fLayout = new QFormLayout(specBox);

    m_biqTypeCombo = new QComboBox();
    m_biqTypeCombo->addItems({"Lowpass", "Highpass", "Bandpass", "Notch", "Peaking EQ", "Custom"});
    m_biqTypeCombo->setCurrentText(m_biquadNode->filterType());
    connect(m_biqTypeCombo, &QComboBox::currentTextChanged, this, &DspFilterDesignerDialog::onBiquadParamsChanged);
    fLayout->addRow("Filter Type:", m_biqTypeCombo);

    m_sampleRateSpin = new QDoubleSpinBox();
    m_sampleRateSpin->setRange(1.0, 1000000.0);
    m_sampleRateSpin->setValue(m_sampleRateHz);
    m_sampleRateSpin->setSuffix(" Hz");
    connect(m_sampleRateSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this](double sr) {
        m_sampleRateHz = sr;
        onBiquadParamsChanged();
    });
    fLayout->addRow("System Scan Rate:", m_sampleRateSpin);

    m_biqCutoffSpin = new QDoubleSpinBox();
    m_biqCutoffSpin->setRange(0.1, m_sampleRateHz / 2.0);
    m_biqCutoffSpin->setValue(100.0);
    m_biqCutoffSpin->setSuffix(" Hz");
    connect(m_biqCutoffSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &DspFilterDesignerDialog::onBiquadParamsChanged);
    fLayout->addRow("Cutoff Freq (fc):", m_biqCutoffSpin);

    m_biqQSpin = new QDoubleSpinBox();
    m_biqQSpin->setRange(0.1, 20.0);
    m_biqQSpin->setSingleStep(0.1);
    m_biqQSpin->setValue(0.7071);
    connect(m_biqQSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &DspFilterDesignerDialog::onBiquadParamsChanged);
    fLayout->addRow("Quality Factor (Q):", m_biqQSpin);

    m_biqGainSpin = new QDoubleSpinBox();
    m_biqGainSpin->setRange(-24.0, 24.0);
    m_biqGainSpin->setValue(0.0);
    m_biqGainSpin->setSuffix(" dB");
    connect(m_biqGainSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &DspFilterDesignerDialog::onBiquadParamsChanged);
    fLayout->addRow("Peak Gain (dB):", m_biqGainSpin);

    gLayout->addWidget(specBox);

    // Direct Form II Coefficients
    QGroupBox* coeffBox = new QGroupBox("Direct Form II Coefficients");
    QFormLayout* cLayout = new QFormLayout(coeffBox);

    auto makeCoeff = [this, cLayout](const QString& label, double val) -> QDoubleSpinBox* {
        QDoubleSpinBox* spin = new QDoubleSpinBox();
        spin->setRange(-100.0, 100.0);
        spin->setDecimals(6);
        spin->setSingleStep(0.05);
        spin->setValue(val);
        connect(spin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this]() {
            if (m_biqTypeCombo->currentText() != "Custom") {
                m_biqTypeCombo->setCurrentText("Custom");
            }
            m_plotWidget->setBiquadData(m_biqB0Spin->value(), m_biqB1Spin->value(), m_biqB2Spin->value(),
                                       m_biqA1Spin->value(), m_biqA2Spin->value(), m_sampleRateHz);
        });
        cLayout->addRow(label, spin);
        return spin;
    };

    m_biqB0Spin = makeCoeff("Numerator b0:", m_biquadNode->b0());
    m_biqB1Spin = makeCoeff("Numerator b1:", m_biquadNode->b1());
    m_biqB2Spin = makeCoeff("Numerator b2:", m_biquadNode->b2());
    m_biqA1Spin = makeCoeff("Denominator a1:", m_biquadNode->a1());
    m_biqA2Spin = makeCoeff("Denominator a2:", m_biquadNode->a2());

    QPushButton* synthBtn = new QPushButton("Synthesize Biquad");
    synthBtn->setStyleSheet("background-color: #2e7d32; color: white; font-weight: bold; padding: 4px 10px;");
    connect(synthBtn, &QPushButton::clicked, this, &DspFilterDesignerDialog::onCalculateBiquadClicked);
    cLayout->addRow("", synthBtn);

    gLayout->addWidget(coeffBox);
}

void DspFilterDesignerDialog::onFirParamsChanged()
{
    QString type = m_firTypeCombo->currentText();
    bool isBand = (type == "Bandpass" || type == "Bandstop");
    m_firCutoff2Spin->setEnabled(isBand);

    double maxFc = m_sampleRateHz / 2.0;
    m_firCutoff1Spin->setMaximum(maxFc);
    m_firCutoff2Spin->setMaximum(maxFc);

    if (type != "Custom") {
        onCalculateFirClicked();
    }
}

void DspFilterDesignerDialog::onBiquadParamsChanged()
{
    QString type = m_biqTypeCombo->currentText();
    m_biqGainSpin->setEnabled(type == "Peaking EQ");
    m_biqQSpin->setEnabled(type != "Custom");
    m_biqCutoffSpin->setEnabled(type != "Custom");

    if (type != "Custom") {
        onCalculateBiquadClicked();
    }
}

void DspFilterDesignerDialog::onCalculateFirClicked()
{
    if (!m_firNode) return;

    m_firNode->setFilterType(m_firTypeCombo->currentText());
    m_firNode->setWindowType(m_firWindowCombo->currentText());
    m_firNode->setTaps(m_firTapsSpin->value());
    m_firNode->setCutoffHz(m_firCutoff1Spin->value());
    m_firNode->setCutoff2Hz(m_firCutoff2Spin->value());

    m_firNode->designFilter(m_sampleRateHz);

    m_firCoeffsEdit->blockSignals(true);
    m_firCoeffsEdit->setText(m_firNode->coefficients());
    m_firCoeffsEdit->blockSignals(false);

    updatePlotFromCoeffs();
}

void DspFilterDesignerDialog::onCalculateBiquadClicked()
{
    QString type = m_biqTypeCombo->currentText();
    if (type == "Custom") return;

    double fc = m_biqCutoffSpin->value();
    double Q = m_biqQSpin->value();
    double gainDb = m_biqGainSpin->value();

    constexpr double PI = 3.14159265358979323846;
    double w0 = 2.0 * PI * (fc / m_sampleRateHz);
    w0 = qBound(0.001, w0, PI - 0.001);

    double alpha = std::sin(w0) / (2.0 * (Q > 0.01 ? Q : 0.01));
    double cosW0 = std::cos(w0);

    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a0 = 1.0, a1 = 0.0, a2 = 0.0;

    if (type == "Lowpass") {
        b0 = (1.0 - cosW0) / 2.0;
        b1 = 1.0 - cosW0;
        b2 = (1.0 - cosW0) / 2.0;
        a0 = 1.0 + alpha;
        a1 = -2.0 * cosW0;
        a2 = 1.0 - alpha;
    } else if (type == "Highpass") {
        b0 = (1.0 + cosW0) / 2.0;
        b1 = -(1.0 + cosW0);
        b2 = (1.0 + cosW0) / 2.0;
        a0 = 1.0 + alpha;
        a1 = -2.0 * cosW0;
        a2 = 1.0 - alpha;
    } else if (type == "Bandpass") {
        b0 = alpha;
        b1 = 0.0;
        b2 = -alpha;
        a0 = 1.0 + alpha;
        a1 = -2.0 * cosW0;
        a2 = 1.0 - alpha;
    } else if (type == "Notch") {
        b0 = 1.0;
        b1 = -2.0 * cosW0;
        b2 = 1.0;
        a0 = 1.0 + alpha;
        a1 = -2.0 * cosW0;
        a2 = 1.0 - alpha;
    } else if (type == "Peaking EQ") {
        double A = std::pow(10.0, gainDb / 40.0);
        b0 = 1.0 + alpha * A;
        b1 = -2.0 * cosW0;
        b2 = 1.0 - alpha * A;
        a0 = 1.0 + alpha / A;
        a1 = -2.0 * cosW0;
        a2 = 1.0 - alpha / A;
    }

    b0 /= a0;
    b1 /= a0;
    b2 /= a0;
    a1 /= a0;
    a2 /= a0;

    m_biqB0Spin->blockSignals(true);
    m_biqB1Spin->blockSignals(true);
    m_biqB2Spin->blockSignals(true);
    m_biqA1Spin->blockSignals(true);
    m_biqA2Spin->blockSignals(true);

    m_biqB0Spin->setValue(b0);
    m_biqB1Spin->setValue(b1);
    m_biqB2Spin->setValue(b2);
    m_biqA1Spin->setValue(a1);
    m_biqA2Spin->setValue(a2);

    m_biqB0Spin->blockSignals(false);
    m_biqB1Spin->blockSignals(false);
    m_biqB2Spin->blockSignals(false);
    m_biqA1Spin->blockSignals(false);
    m_biqA2Spin->blockSignals(false);

    m_plotWidget->setBiquadData(b0, b1, b2, a1, a2, m_sampleRateHz, fc);
}

void DspFilterDesignerDialog::updatePlotFromCoeffs()
{
    if (!m_firNode) return;

    QString s = m_firCoeffsEdit->toPlainText();
    const QStringList parts = s.split(QRegularExpression("[,;\\s]+"), Qt::SkipEmptyParts);
    QVector<double> coeffs;
    coeffs.reserve(parts.size());
    for (const QString& p : parts) {
        bool ok = false;
        double val = p.toDouble(&ok);
        if (ok) coeffs.append(val);
    }
    if (coeffs.size() >= 2) {
        m_firTapsSpin->blockSignals(true);
        m_firTapsSpin->setValue(coeffs.size());
        m_firTapsSpin->blockSignals(false);
        m_plotWidget->setFirData(coeffs, m_sampleRateHz, m_firCutoff1Spin->value());
    }
}

void DspFilterDesignerDialog::onCopyCoeffsClicked()
{
    if (m_firCoeffsEdit) {
        QGuiApplication::clipboard()->setText(m_firCoeffsEdit->toPlainText());
    }
}

void DspFilterDesignerDialog::onPasteCoeffsClicked()
{
    QString clipText = QGuiApplication::clipboard()->text().trimmed();
    if (!clipText.isEmpty() && m_firCoeffsEdit) {
        // Strip python/matlab brackets like [ ... ]
        clipText.remove('[').remove(']').remove('(').remove(')');
        m_firCoeffsEdit->setText(clipText);
        if (m_firTypeCombo->currentText() != "Custom") {
            m_firTypeCombo->setCurrentText("Custom");
        }
    }
}

void DspFilterDesignerDialog::onApplyClicked()
{
    if (m_firNode) {
        m_firNode->setFilterType(m_firTypeCombo->currentText());
        m_firNode->setWindowType(m_firWindowCombo->currentText());
        m_firNode->setTaps(m_firTapsSpin->value());
        m_firNode->setCutoffHz(m_firCutoff1Spin->value());
        m_firNode->setCutoff2Hz(m_firCutoff2Spin->value());
        m_firNode->setCoefficients(m_firCoeffsEdit->toPlainText().trimmed());
    } else if (m_biquadNode) {
        m_biquadNode->setFilterType(m_biqTypeCombo->currentText());
        m_biquadNode->setB0(m_biqB0Spin->value());
        m_biquadNode->setB1(m_biqB1Spin->value());
        m_biquadNode->setB2(m_biqB2Spin->value());
        m_biquadNode->setA1(m_biqA1Spin->value());
        m_biquadNode->setA2(m_biqA2Spin->value());
    }
    emit filterApplied();
    accept();
}

} // namespace LogicElements
