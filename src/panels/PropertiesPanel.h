#pragma once

#include <QtCore/QList>
#include <QtCore/QSize>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtCore/QVariant>
#include "../boards/BoardProfile.h"
#include "../nodes/NodeBase.h"
#include <QtCore/QPointer>
#include <QtCore/QMap>
#include <QtCore/QPair>
#include <functional>
#include <QtWidgets/QWidget>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QTableWidget>

class NodeBase;
class DigitalInputNode;
class DigitalOutputNode;
class AnalogInputNode;
class AnalogOutputNode;
class BoolRegisterNode;
class IntRegisterNode;
class FloatRegisterNode;
class ComplexRegisterNode;
class ConstantNode;
class I2CNode;
class SpiNode;
class TagNode;
class CustomNode;
class PortInputNode;
class PortOutputNode;
class CodeBlockNode;
class VariableManager;
namespace LogicElements { class DspPlotWidget; }

class PropertiesPanel : public QWidget
{
    Q_OBJECT

public:
    explicit PropertiesPanel(QWidget* parent = nullptr);
    ~PropertiesPanel();

    void setNode(NodeBase* node);
    NodeBase* currentNode() const { return m_currentNode.data(); }
    void clearNode();

    void setBoardProfile(const BoardProfile& profile);
    const BoardProfile& boardProfile() const { return m_boardProfile; }
    double scanRateHz() const { return m_scanRateHz; }
    void setScanRateHz(double hz) { m_scanRateHz = hz > 0.0 ? hz : 1000.0; }
    void updateProperties();
    QTableWidget* propertiesTable() const { return m_propertiesTable; }

    QSize sizeHint() const override { return QSize(320, 600); }
    QSize minimumSizeHint() const override { return QSize(180, 100); }

signals:
    void propertyChanged(const QString& name, const QVariant& value);
    void pulseRequested(const QString& target, float seconds);

private slots:
    void onPropertyChanged();
    void onNodeSelectionChanged(NodeBase* node);
    void onCellChanged(int row, int column);
    void onDataTypeChanged(const QString& nodeType, const QString& newValue);

private:
    void setupUI();
    void clearProperties();
    void scheduleUpdateProperties();
    void followVariables(VariableManager* variables); // the values of bound settings change with them

    void rebuildPanel();
    QWidget* buildCompactHeader();
    void populateTable();

    // Table row helpers
    void addTableRow(const QString& label, QWidget* editorWidget);
    void addTableRow(const QString& label, const QString& textValue);
    void addPlotTableRow(QWidget* plotWidget, int height = 135);
    QWidget* createBoundPropertyEditor(const QString& propKey, QWidget* literalEditor, std::function<void(const QVariant&)> onLiteralValueChanged = nullptr);
    void addBoundTableRow(const QString& label, const QString& propKey, QWidget* literalEditor, std::function<void(const QVariant&)> onLiteralValueChanged = nullptr);

    // Specialized element property builders
    void populateTagProperties(TagNode* node);
    /// The pin of an input or output, chosen by its name
    void addPinRow(NodeBase* node, PinKind kind, const QString& title, const std::function<void(int, const QString&)>& choose);
    void populateDigitalInputProperties(DigitalInputNode* node);
    void populateDigitalOutputProperties(DigitalOutputNode* node);
    void populateAnalogInputProperties(AnalogInputNode* node);
    void populateAnalogOutputProperties(AnalogOutputNode* node);
    void populatePortInputProperties(PortInputNode* node);
    void populatePortOutputProperties(PortOutputNode* node);
    void populateBoolRegisterProperties(BoolRegisterNode* node);
    void populateIntRegisterProperties(IntRegisterNode* node);
    void populateFloatRegisterProperties(FloatRegisterNode* node);
    void populateComplexRegisterProperties(ComplexRegisterNode* node);
    void addRetentiveRow(NodeBase* node);
    void populateConstantProperties(ConstantNode* node);
    void addComparisonRow(NodeBase* node);
    void populateArithmeticProperties(NodeBase* node);
    void populateLogicGateProperties(NodeBase* node);
    void addTriggerTypeRow(NodeBase* node);
    void populateSpecProperties(NodeBase* node, const struct ElementSpec& spec);
    void addWholeRow(NodeBase* node, const struct SettingSpec& setting);
    void addSpecChoiceRow(NodeBase* node, const struct SettingSpec& setting);
    void addSpecCheckRow(NodeBase* node, const struct SettingSpec& setting);
    void addSpecNumberRow(NodeBase* node, const struct SettingSpec& setting);
    void addSpecTextRow(NodeBase* node, const struct SettingSpec& setting);
    /** A plot under the rows, drawn again whenever a setting changes */
    void addSpecPlot(std::function<void(LogicElements::DspPlotWidget*)> draw, int height);
    // Plots after the rows of a described element
    void addRateLimiterPlot(NodeBase* node);
    void addDeadbandPlot(NodeBase* node);
    void addWashoutPlot(NodeBase* node);
    void addMovingAveragePlot(NodeBase* node);
    void addLutPlot(NodeBase* node);
    void addDistancePlot(NodeBase* node);
    void addPidPlot(NodeBase* node);
    void addOvercurrentPlot(NodeBase* node);
    void addDifferentialPlot(NodeBase* node);
    void addMhoPlot(NodeBase* node);
    /** Row with a number. The text `special` stands for the lowest value. If `optional`, that value means not set. */
    void addNumberRow(NodeBase* node, const QString& label, const QString& key, double low, double high,
                      const QString& suffix = {}, const QString& special = {}, bool optional = false, int decimals = 3);
    void addChoiceRow(NodeBase* node, const QString& label, const QString& key, const QStringList& choices, bool changesRows = false);
    void addCheckRow(NodeBase* node, const QString& label, const QString& key, const QString& text);
    void populateI2CProperties(NodeBase* node);
    void populateSpiProperties(NodeBase* node);
    // The editors of the filters, which design their coefficients
    void addLpfRows(NodeBase* node);
    void addBiquadRows(NodeBase* node);
    void addFirRows(NodeBase* node);
    void populateCustomNodeProperties(CustomNode* node);
    void populateVariableProperties(NodeBase* node);
    void populateModuleProperties(class ModuleNode* node);
    void populateCodeBlockProperties(CodeBlockNode* node);
    void populateGenericProperties();
    void populateSerAndEventRecorderProperties(NodeBase* node);
    void populatePinSummary();

    void notifyNodeChanged(const QString& propName, const QVariant& val);
    void initializePropertyBuilders();

    QMap<QString, std::function<void(NodeBase*)>> m_typeBuilders;
    QList<QPair<std::function<bool(NodeBase*)>, std::function<void(NodeBase*)>>> m_predicateBuilders;

    QPointer<NodeBase> m_currentNode;
    QPointer<VariableManager> m_variables; // of the project that the element is in
    BoardProfile m_boardProfile;
    double m_scanRateHz = 1000.0;
    bool m_updating;

    // UI elements
    QVBoxLayout* m_mainLayout;
    QLabel* m_emptyStateLabel;
    QWidget* m_headerWidget;
    QLabel* m_headerTitleLabel = nullptr;
    QTableWidget* m_propertiesTable;
    QMap<QString, int> m_propertyRows;
};

