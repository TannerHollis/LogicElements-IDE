#pragma once

#include <QtWidgets/QDialog>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QTextEdit>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QLabel>
#include <QtWidgets/QTabWidget>
#include <QtCore/QVector>

class NodeBase;

namespace LogicElements {

class DspPlotWidget;

class DspFilterDesignerDialog : public QDialog
{
    Q_OBJECT

public:
    explicit DspFilterDesignerDialog(NodeBase* node, double sampleRateHz = 1000.0, QWidget* parent = nullptr);

signals:
    void filterApplied();

private slots:
    void onFirParamsChanged();
    void onBiquadParamsChanged();
    void onCalculateFirClicked();
    void onCalculateBiquadClicked();
    void onApplyClicked();
    void onCopyCoeffsClicked();
    void onPasteCoeffsClicked();

private:
    NodeBase* m_node = nullptr;
    NodeBase* m_firNode = nullptr;     ///< The FIR_FILTER node, if it is one
    NodeBase* m_biquadNode = nullptr;  ///< The BIQUAD node, if it is one
    double m_sampleRateHz = 1000.0;

    DspPlotWidget* m_plotWidget = nullptr;

    // FIR controls
    QComboBox* m_firTypeCombo = nullptr;
    QComboBox* m_firWindowCombo = nullptr;
    QSpinBox* m_firTapsSpin = nullptr;
    QDoubleSpinBox* m_firCutoff1Spin = nullptr;
    QDoubleSpinBox* m_firCutoff2Spin = nullptr;
    QDoubleSpinBox* m_sampleRateSpin = nullptr;
    QTextEdit* m_firCoeffsEdit = nullptr;
    QPushButton* m_btnToggleStem = nullptr;

    // Biquad controls
    QComboBox* m_biqTypeCombo = nullptr;
    QDoubleSpinBox* m_biqCutoffSpin = nullptr;
    QDoubleSpinBox* m_biqQSpin = nullptr;
    QDoubleSpinBox* m_biqGainSpin = nullptr;
    QDoubleSpinBox* m_biqB0Spin = nullptr;
    QDoubleSpinBox* m_biqB1Spin = nullptr;
    QDoubleSpinBox* m_biqB2Spin = nullptr;
    QDoubleSpinBox* m_biqA1Spin = nullptr;
    QDoubleSpinBox* m_biqA2Spin = nullptr;

    void setupFirUi();
    void setupBiquadUi();
    void updatePlotFromCoeffs();
};

} // namespace LogicElements
