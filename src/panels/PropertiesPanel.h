#pragma once

#include <QtCore/QList>
#include <QtCore/QSize>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtCore/QVariant>
#include "../boards/BoardProfile.h"
#include "../nodes/NodeBase.h"
#include <QtCore/QPointer>
#include <QtCore/QPair>
#include <QtCore/QVector>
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
class CustomNode;
struct ElementSpec;
struct SettingSpec;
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
    /** A row whose value a variable can give */
    void addBoundTableRow(const QString& label, const QString& propKey, QWidget* literalEditor);

    // The rows of an element: from its description, with the hooks of PropertiesPanel_Builders.cpp for what can't be data
    struct RowHooks;
    void addElementRows(NodeBase* node, const ElementSpec& spec);
    void addCustomNodeRows(CustomNode* node);
    void addVariableRows(NodeBase* node);
    void addPropertyRows(NodeBase* node); ///< Of an element that isn't known: one for each property
    void addRecorderRows(NodeBase* node);
    void addSerRows(NodeBase* node);
    void addEventRecorderRow(NodeBase* node);
    void addPinSummary(NodeBase* node);

    // The row of a setting
    void addSettingRow(NodeBase* node, const SettingSpec& setting);
    /** Gives the node the value that someone chose */
    void applySetting(NodeBase* node, const SettingSpec& setting, const QVariant& value);
    QWidget* makeNumberEditor(NodeBase* node, const SettingSpec& setting);
    QWidget* makeWholeEditor(NodeBase* node, const SettingSpec& setting);
    QWidget* makeChoiceEditor(NodeBase* node, const SettingSpec& setting);
    QWidget* makeCheckEditor(NodeBase* node, const SettingSpec& setting);
    QWidget* makeTextEditor(NodeBase* node, const SettingSpec& setting);

    // Settings with an editor of their own
    void addPinRow(NodeBase* node, const SettingSpec& setting); ///< The pin of an input or output, chosen by its name
    void addConstantValueRow(NodeBase* node, const SettingSpec& setting);
    void addNoteRow(NodeBase* node, const SettingSpec& setting);

    // Rows above the settings
    void addTypeRow(NodeBase* node, const QString& label, const QVector<QPair<QString, QString>>& types); ///< type and name of each
    void addArithmeticTypeRow(NodeBase* node);
    void addComparisonTypeRow(NodeBase* node);
    void addGateTypeRow(NodeBase* node);
    void addTriggerTypeRow(NodeBase* node);
    void addLpfRows(NodeBase* node);
    void addBiquadRows(NodeBase* node);
    void addFirRows(NodeBase* node);
    void addBusDeviceRows(NodeBase* node, const QString& label, const QString& name, int count);
    void addI2cDeviceRows(NodeBase* node);
    void addSpiDeviceRows(NodeBase* node);
    void addCodeBlockRows(NodeBase* node);

    // Rows below them
    void addPulseRow(NodeBase* node);
    void addTagLinkRows(NodeBase* node);
    void addModuleRows(NodeBase* node);
    /** A plot under the rows, drawn again whenever a setting changes */
    void addSpecPlot(std::function<void(LogicElements::DspPlotWidget*)> draw, int height);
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

    void notifyNodeChanged(const QString& propName, const QVariant& val);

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
};

