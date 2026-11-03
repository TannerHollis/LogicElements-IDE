#include "stdafx.h"
#include "PropertiesPanel.h"
#include "BoundPropertyEditor.h"
#include "../nodes/NodeBase.h"
#include "../nodes/NodePin.h"
#include "../nodes/NodeConnection.h"
#include "../models/NodeGraph.h"
#include "../elements/LogicNodes.h"
#include "../elements/CodeBlockNode.h"
#include "../elements/CustomNode.h"
#include "../elements/PortNodes.h"
#include "../variables/VariableNode.h"
#include "../variables/VariableManager.h"
#include "../variables/VariableDefinition.h"
#include "../modules/ModuleNode.h"
#include "../modules/ModuleDefinition.h"
#include "../boards/BoardProfile.h"
#include "../utils/HelpManager.h"
#include "../styles/ThemeManager.h"
#include "DspPlotWidget.h"
#include "DspFilterDesignerDialog.h"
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
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QFrame>
#include <QtWidgets/QMenu>
#include <QtWidgets/QDialog>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QToolButton>
#include <QtGui/QPainter>
#include <QtGui/QIcon>
#include <QtCore/QUuid>
#include <QtCore/QDebug>
#include <QtCore/QTimer>

using namespace LogicElements;

PropertiesPanel::PropertiesPanel(QWidget* parent)
    : QWidget(parent)
    , m_currentNode(nullptr)
    , m_updating(false)
    , m_mainLayout(nullptr)
    , m_emptyStateLabel(nullptr)
    , m_headerWidget(nullptr)
    , m_propertiesTable(nullptr)
{
    m_boardProfile = BoardProfile::createDefaultSTM32();
    initializePropertyBuilders();
    setupUI();

    connect(ThemeManager::instance(), &ThemeManager::themeChanged, this, [this]() {
        setupUI();
        if (m_currentNode) {
            updateProperties();
        }
    });

    // Live update when project variables change
    connect(VariableManager::instance(), &VariableManager::variableValueChanged, this, [this](const QString&, const QVariant&) {
        if (m_currentNode && isVisible()) {
            scheduleUpdateProperties();
        }
    });
    connect(VariableManager::instance(), &VariableManager::variableChanged, this, [this](VariableDefinition*) {
        if (m_currentNode && isVisible()) {
            scheduleUpdateProperties();
        }
    });
    connect(VariableManager::instance(), &VariableManager::variableRegistered, this, [this](VariableDefinition*) {
        if (m_currentNode && isVisible()) {
            scheduleUpdateProperties();
        }
    });
    connect(VariableManager::instance(), &VariableManager::variableUnregistered, this, [this](const QString&) {
        if (m_currentNode && isVisible()) {
            scheduleUpdateProperties();
        }
    });
}

PropertiesPanel::~PropertiesPanel()
{
}

void PropertiesPanel::setBoardProfile(const BoardProfile& profile)
{
    m_boardProfile = profile;
    if (m_currentNode) {
        updateProperties();
    }
}

void PropertiesPanel::setNode(NodeBase* node)
{
    if (!node) {
        clearNode();
        return;
    }

    if (m_currentNode.data() == node) return;

    if (!m_currentNode.isNull()) {
        disconnect(m_currentNode.data(), nullptr, this, nullptr);
    }

    m_currentNode = node;

    connect(m_currentNode.data(), &NodeBase::propertyChanged, this, &PropertiesPanel::onPropertyChanged);
    connect(m_currentNode.data(), &NodeBase::selectionChanged, this, &PropertiesPanel::onNodeSelectionChanged);
    connect(m_currentNode.data(), &QObject::destroyed, this, &PropertiesPanel::clearNode);
    updateProperties();
}

void PropertiesPanel::clearNode()
{
    if (!m_currentNode.isNull() && !sender()) {
        disconnect(m_currentNode.data(), nullptr, this, nullptr);
    }
    m_currentNode = nullptr;
    clearProperties();
}

void PropertiesPanel::setupUI()
{
    if (!m_mainLayout) {
        m_mainLayout = new QVBoxLayout(this);
        m_mainLayout->setContentsMargins(4, 4, 4, 4);
        m_mainLayout->setSpacing(4);
    }

    const auto& theme = ThemeManager::instance()->currentTheme();
    setStyleSheet(QString(
        "PropertiesPanel {"
        "    background-color: %1;"
        "    color: %2;"
        "}"
        "QTableWidget {"
        "    background-color: %3;"
        "    color: %2;"
        "    border: 1px solid %4;"
        "    gridline-color: %4;"
        "    border-radius: 2px;"
        "}"
        "QHeaderView::section {"
        "    background-color: %1;"
        "    color: %5;"
        "    border: 1px solid %4;"
        "    padding: 3px 6px;"
        "    font-weight: bold;"
        "    font-size: 11px;"
        "    text-transform: uppercase;"
        "}"
        "QLabel {"
        "    color: %2;"
        "}"
        "QLineEdit, QSpinBox, QDoubleSpinBox, QComboBox {"
        "    background-color: %1;"
        "    color: %2;"
        "    border: 1px solid %4;"
        "    border-radius: 2px;"
        "    padding: 2px 5px;"
        "    min-height: 20px;"
        "    font-size: 11px;"
        "}"
        "QLineEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus, QComboBox:focus {"
        "    border: 1px solid %6;"
        "}"
        "QSpinBox::up-button, QSpinBox::down-button, "
        "QDoubleSpinBox::up-button, QDoubleSpinBox::down-button {"
        "    width: 0px;"
        "    height: 0px;"
        "    border: none;"
        "    padding: 0px;"
        "    background: transparent;"
        "}"
        "QSpinBox::up-arrow, QSpinBox::down-arrow, "
        "QDoubleSpinBox::up-arrow, QDoubleSpinBox::down-arrow {"
        "    width: 0px;"
        "    height: 0px;"
        "    border: none;"
        "    image: none;"
        "}"
        "QCheckBox {"
        "    color: %2;"
        "    font-size: 11px;"
        "    spacing: 6px;"
        "    padding: 2px 4px;"
        "    min-height: 18px;"
        "}"
        "QCheckBox::indicator {"
        "    width: 14px;"
        "    height: 14px;"
        "    border-radius: 3px;"
        "}"
        "QCheckBox::indicator:unchecked {"
        "    background-color: %3;"
        "    border: 1px solid %5;"
        "}"
        "QCheckBox::indicator:unchecked:hover {"
        "    border: 1px solid %6;"
        "}"
        "QCheckBox::indicator:checked {"
        "    background-color: %6;"
        "    border: 1px solid %6;"
        "    image: url(:/LogicElementsUI/resources/icons/check.svg);"
        "}"
    ).arg(theme.surfaceBg.name(),
          theme.textPrimary.name(),
          theme.windowBg.name(),
          theme.borderColor.name(),
          theme.textSecondary.name(),
          theme.primaryAccent.name()));

    if (!m_currentNode) {
        clearProperties();
    }
}

void PropertiesPanel::clearProperties()
{
    QLayoutItem* item;
    while ((item = m_mainLayout->takeAt(0)) != nullptr) {
        if (item->widget()) {
            item->widget()->deleteLater();
        }
        delete item;
    }
    m_headerWidget = nullptr;
    m_headerTitleLabel = nullptr;
    m_propertiesTable = nullptr;

    const auto& theme = ThemeManager::instance()->currentTheme();
    m_emptyStateLabel = new QLabel(
        QString("<div style='text-align: center; padding: 40px 10px;'>"
                "<h3 style='color: %1; margin-bottom: 6px;'>No Element Selected</h3>"
                "<p style='color: %1; font-size: 11px;'>Select a node on the circuit canvas to inspect and configure its pins, variables, and timings.</p>"
                "</div>").arg(theme.textSecondary.name()),
        this);
    m_emptyStateLabel->setTextFormat(Qt::RichText);
    m_emptyStateLabel->setAlignment(Qt::AlignCenter);
    m_emptyStateLabel->setWordWrap(true);
    m_emptyStateLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);

    m_mainLayout->addWidget(m_emptyStateLabel);
    m_mainLayout->addStretch();
}

void PropertiesPanel::updateProperties()
{
    if (!m_currentNode) {
        clearProperties();
        return;
    }

    m_updating = true;
    rebuildPanel();
    m_updating = false;
}

void PropertiesPanel::scheduleUpdateProperties()
{
    QTimer::singleShot(0, this, [this]() {
        if (m_currentNode) {
            updateProperties();
        }
    });
}

void PropertiesPanel::rebuildPanel()
{
    setUpdatesEnabled(false);
    QLayoutItem* item;
    while ((item = m_mainLayout->takeAt(0)) != nullptr) {
        if (item->widget()) {
            item->widget()->deleteLater();
        }
        delete item;
    }
    m_emptyStateLabel = nullptr;

    // 1. Compact header bar
    m_headerWidget = buildCompactHeader();
    if (m_headerWidget) {
        m_mainLayout->addWidget(m_headerWidget);
    }

    // 2. Single condensed 2-column properties table
    m_propertiesTable = new QTableWidget(this);
    m_propertiesTable->setColumnCount(2);
    m_propertiesTable->setHorizontalHeaderLabels(QStringList() << "Property" << "Value");
    m_propertiesTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Interactive);
    m_propertiesTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_propertiesTable->verticalHeader()->setVisible(false);
    m_propertiesTable->setSelectionMode(QAbstractItemView::NoSelection);
    m_propertiesTable->setShowGrid(true);
    m_propertiesTable->setColumnWidth(0, 180);
    m_propertiesTable->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);

    populateTable();

    // Auto-fit column 0 to content with comfortable padding so text is never truncated
    m_propertiesTable->resizeColumnToContents(0);
    int optimalWidth = qMax(165, m_propertiesTable->columnWidth(0) + 16);
    m_propertiesTable->setColumnWidth(0, optimalWidth);

    m_mainLayout->addWidget(m_propertiesTable);
    connect(m_propertiesTable, &QTableWidget::cellChanged, this, &PropertiesPanel::onCellChanged);

    // 3. Compact Element Documentation Footer Card
    if (m_currentNode && !qobject_cast<ModuleNode*>(m_currentNode) && !qobject_cast<RegionNode*>(m_currentNode)) {
        const auto& theme = ThemeManager::instance()->currentTheme();
        ElementDocInfo docInfo = HelpManager::getElementInfo(m_currentNode->nodeType());
        QFrame* docCard = new QFrame(this);
        docCard->setStyleSheet(QString(
            "QFrame {"
            "    background-color: %1;"
            "    border: 1px solid %2;"
            "    border-radius: 4px;"
            "    padding: 4px;"
            "}"
        ).arg(theme.surfaceBg.name(), theme.borderColor.name()));
        QVBoxLayout* docLayout = new QVBoxLayout(docCard);
        docLayout->setContentsMargins(6, 4, 6, 4);
        docLayout->setSpacing(4);

        if (!docInfo.summary.isEmpty()) {
            QLabel* summaryLabel = new QLabel(docInfo.summary, docCard);
            summaryLabel->setStyleSheet(QString("color: %1; font-size: 11px; border: none;").arg(theme.textSecondary.name()));
            summaryLabel->setWordWrap(true);
            docLayout->addWidget(summaryLabel);
        }

        QPushButton* viewDocsBtn = new QPushButton(QString("Help & Docs on %1 (F1)").arg(m_currentNode->title()), docCard);
        viewDocsBtn->setCursor(Qt::PointingHandCursor);
        viewDocsBtn->setStyleSheet(QString(
            "QPushButton {"
            "    background-color: %1;"
            "    color: %2;"
            "    border: 1px solid %3;"
            "    border-radius: 3px;"
            "    padding: 3px 8px;"
            "    font-size: 11px;"
            "    font-weight: bold;"
            "}"
            "QPushButton:hover {"
            "    background-color: %3;"
            "    color: #ffffff;"
            "}"
        ).arg(theme.surfaceVariantBg.name(), theme.textPrimary.name(), theme.primaryAccent.name()));
        QString currentType = m_currentNode->nodeType();
        connect(viewDocsBtn, &QPushButton::clicked, this, [currentType]() {
            HelpManager::openElementDoc(currentType);
        });
        docLayout->addWidget(viewDocsBtn);

        m_mainLayout->addWidget(docCard);
    }
    setUpdatesEnabled(true);
}

QWidget* PropertiesPanel::buildCompactHeader()
{
    if (!m_currentNode) return nullptr;

    const auto& theme = ThemeManager::instance()->currentTheme();
    QFrame* header = new QFrame(this);
    header->setStyleSheet(QString(
        "QFrame {"
        "    background-color: %1;"
        "    border: 1px solid %2;"
        "    border-radius: 3px;"
        "    padding: 3px 6px;"
        "}"
    ).arg(theme.surfaceVariantBg.name(), theme.borderColor.name()));

    QHBoxLayout* layout = new QHBoxLayout(header);
    layout->setContentsMargins(4, 2, 4, 2);
    layout->setSpacing(8);

    QString type = m_currentNode->nodeType();
    QString typeLabel = type.toUpper();

    if (qobject_cast<DigitalInputNode*>(m_currentNode)) {
        typeLabel = "DIGITAL IN";
    } else if (qobject_cast<DigitalOutputNode*>(m_currentNode)) {
        typeLabel = "DIGITAL OUT";
    } else if (qobject_cast<AnalogInputNode*>(m_currentNode)) {
        typeLabel = "ANALOG IN";
    } else if (qobject_cast<AnalogOutputNode*>(m_currentNode)) {
        typeLabel = "ANALOG OUT";
    } else if (qobject_cast<PortInputNode*>(m_currentNode)) {
        typeLabel = "PORT IN";
    } else if (qobject_cast<PortOutputNode*>(m_currentNode)) {
        typeLabel = "PORT OUT";
    } else if (qobject_cast<RegionNode*>(m_currentNode)) {
        typeLabel = "REGION";
    }

    QLabel* badge = new QLabel(QString(" %1 ").arg(typeLabel), header);
    badge->setStyleSheet(QString(
        "background-color: %1;"
        "color: #ffffff;"
        "font-weight: bold;"
        "font-size: 10px;"
        "border-radius: 2px;"
        "padding: 1px 4px;"
        "border: none;"
    ).arg(theme.primaryAccent.name()));

    QString displayTitle = m_currentNode->title();
    if (auto* pinIn = qobject_cast<PortInputNode*>(m_currentNode)) {
        displayTitle = pinIn->portName();
    } else if (auto* pinOut = qobject_cast<PortOutputNode*>(m_currentNode)) {
        displayTitle = pinOut->portName();
    } else if (auto* regNode = qobject_cast<RegionNode*>(m_currentNode)) {
        displayTitle = regNode->subtitle();
    }
    m_headerTitleLabel = new QLabel(displayTitle, header);
    m_headerTitleLabel->setStyleSheet(QString("font-weight: bold; color: %1; font-size: 11px; border: none;").arg(theme.textPrimary.name()));

    QLabel* idLabel = new QLabel(QString("#%1").arg(m_currentNode->nodeId()), header);
    idLabel->setStyleSheet(QString("color: %1; font-size: 10px; border: none;").arg(theme.textSecondary.name()));

    QPushButton* docBtn = new QPushButton("?", header);
    docBtn->setToolTip(QString("Open documentation for %1 (F1)").arg(m_currentNode->title()));
    docBtn->setFixedSize(18, 18);
    docBtn->setCursor(Qt::PointingHandCursor);
    docBtn->setStyleSheet(QString(
        "QPushButton {"
        "    background-color: %1;"
        "    color: #ffffff;"
        "    border-radius: 9px;"
        "    font-weight: bold;"
        "    font-size: 11px;"
        "    border: none;"
        "}"
        "QPushButton:hover {"
        "    background-color: %2;"
        "}"
    ).arg(theme.primaryAccent.name(), theme.primaryAccent.lighter(115).name()));
    QString nodeType = m_currentNode->nodeType();
    connect(docBtn, &QPushButton::clicked, this, [nodeType]() {
        HelpManager::openElementDoc(nodeType);
    });

    layout->addWidget(badge);
    layout->addWidget(m_headerTitleLabel, 1);
    layout->addWidget(idLabel);
    layout->addWidget(docBtn);

    return header;
}

void PropertiesPanel::addTableRow(const QString& label, QWidget* editorWidget)
{
    if (!m_propertiesTable) return;

    if (editorWidget) {
        if (auto* sb = qobject_cast<QAbstractSpinBox*>(editorWidget)) {
            sb->setButtonSymbols(QAbstractSpinBox::NoButtons);
        }
        for (auto* childSb : editorWidget->findChildren<QAbstractSpinBox*>()) {
            childSb->setButtonSymbols(QAbstractSpinBox::NoButtons);
        }
    }

    int row = m_propertiesTable->rowCount();
    m_propertiesTable->insertRow(row);

    const auto& theme = ThemeManager::instance()->currentTheme();
    QTableWidgetItem* labelItem = new QTableWidgetItem(label);
    labelItem->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    labelItem->setForeground(theme.textSecondary);
    labelItem->setToolTip(label);
    QFont f = labelItem->font();
    f.setPointSize(9);
    labelItem->setFont(f);
    m_propertiesTable->setItem(row, 0, labelItem);

    if (editorWidget) {
        editorWidget->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        m_propertiesTable->setCellWidget(row, 1, editorWidget);
    }
    m_propertiesTable->setRowHeight(row, 28);
}

void PropertiesPanel::addTableRow(const QString& label, const QString& textValue)
{
    const auto& theme = ThemeManager::instance()->currentTheme();
    QLabel* lbl = new QLabel(textValue);
    lbl->setStyleSheet(QString("color: %1; padding-left: 4px; font-size: 11px;").arg(theme.textPrimary.name()));
    addTableRow(label, lbl);
}

void PropertiesPanel::addPlotTableRow(QWidget* plotWidget, int height)
{
    if (!m_propertiesTable || !plotWidget) return;
    int row = m_propertiesTable->rowCount();
    m_propertiesTable->insertRow(row);
    m_propertiesTable->setSpan(row, 0, 1, 2);
    plotWidget->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_propertiesTable->setCellWidget(row, 0, plotWidget);
    m_propertiesTable->setRowHeight(row, height);
}

QWidget* PropertiesPanel::createBoundPropertyEditor(const QString& propKey, QWidget* literalEditor, std::function<void(const QVariant&)> onLiteralValueChanged)
{
    return BoundPropertyEditor::create(
        m_currentNode.data(),
        propKey,
        literalEditor,
        onLiteralValueChanged,
        [this](const QString& key, const QVariant& val) { notifyNodeChanged(key, val); },
        [this]() { scheduleUpdateProperties(); },
        this
    );
}

void PropertiesPanel::addBoundTableRow(const QString& label, const QString& propKey, QWidget* literalEditor, std::function<void(const QVariant&)> onLiteralValueChanged)
{
    QWidget* boundEditor = createBoundPropertyEditor(propKey, literalEditor, onLiteralValueChanged);
    addTableRow(label, boundEditor);
}

// Note: initializePropertyBuilders(), populateGenericProperties(), and populatePinSummary()
// are implemented in PropertiesPanel_Builders.cpp.

void PropertiesPanel::populateTable()
{
    if (!m_currentNode || !m_propertiesTable) return;

    m_propertiesTable->setRowCount(0);
    m_propertyRows.clear();

    // 1. Dedicated standalone configurations for I/O and Constant elements
    if (auto* cst = qobject_cast<ConstantNode*>(m_currentNode)) {
        populateConstantProperties(cst);
        populatePinSummary();
        return;
    }
    if (auto* din = qobject_cast<DigitalInputNode*>(m_currentNode)) {
        populateDigitalInputProperties(din);
        populateSerAndEventRecorderProperties(m_currentNode);
        populatePinSummary();
        return;
    }
    if (auto* dout = qobject_cast<DigitalOutputNode*>(m_currentNode)) {
        populateDigitalOutputProperties(dout);
        populateSerAndEventRecorderProperties(m_currentNode);
        populatePinSummary();
        return;
    }
    if (auto* ain = qobject_cast<AnalogInputNode*>(m_currentNode)) {
        populateAnalogInputProperties(ain);
        populateSerAndEventRecorderProperties(m_currentNode);
        populatePinSummary();
        return;
    }
    if (auto* aout = qobject_cast<AnalogOutputNode*>(m_currentNode)) {
        populateAnalogOutputProperties(aout);
        populateSerAndEventRecorderProperties(m_currentNode);
        populatePinSummary();
        return;
    }
    if (auto* pinIn = qobject_cast<PortInputNode*>(m_currentNode)) {
        populatePortInputProperties(pinIn);
        populatePinSummary();
        return;
    }
    if (auto* pinOut = qobject_cast<PortOutputNode*>(m_currentNode)) {
        populatePortOutputProperties(pinOut);
        populatePinSummary();
        return;
    }

    // Register elements: only show Alias, SER, and Event Recorder (no title or address)
    if (auto* breg = qobject_cast<BoolRegisterNode*>(m_currentNode)) {
        populateBoolRegisterProperties(breg);
        populateSerAndEventRecorderProperties(m_currentNode);
        populatePinSummary();
        return;
    }
    if (auto* ireg = qobject_cast<IntRegisterNode*>(m_currentNode)) {
        populateIntRegisterProperties(ireg);
        populateSerAndEventRecorderProperties(m_currentNode);
        populatePinSummary();
        return;
    }
    if (auto* freg = qobject_cast<FloatRegisterNode*>(m_currentNode)) {
        populateFloatRegisterProperties(freg);
        populateSerAndEventRecorderProperties(m_currentNode);
        populatePinSummary();
        return;
    }
    if (auto* creg = qobject_cast<ComplexRegisterNode*>(m_currentNode)) {
        populateComplexRegisterProperties(creg);
        populateSerAndEventRecorderProperties(m_currentNode);
        populatePinSummary();
        return;
    }

    // Module elements: only show Parameters (read-only), Input Pins, and Output Pins
    if (auto* modNode = qobject_cast<ModuleNode*>(m_currentNode)) {
        populateModuleProperties(modNode);
        populatePinSummary();
        return;
    }

    // Region elements: show Subtitle, Width, and Height
    if (auto* regNode = qobject_cast<RegionNode*>(m_currentNode)) {
        QLineEdit* subEdit = new QLineEdit(regNode->subtitle());
        subEdit->setPlaceholderText("e.g. Overcurrent Protection Stage");
        connect(subEdit, &QLineEdit::textChanged, this, [this, regNode](const QString& text) {
            if (!m_updating && regNode) {
                regNode->setSubtitle(text);
                notifyNodeChanged("subtitle", text);
                if (m_headerTitleLabel) {
                    m_headerTitleLabel->setText(text);
                }
            }
        });
        addTableRow("Subtitle", subEdit);

        QDoubleSpinBox* wSpin = new QDoubleSpinBox();
        wSpin->setRange(120.0, 5000.0);
        wSpin->setSingleStep(20.0);
        wSpin->setDecimals(0);
        wSpin->setSuffix(" px");
        wSpin->setValue(regNode->regionWidth());
        connect(wSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, regNode](double v) {
            if (!m_updating && regNode) {
                regNode->setRegionWidth(v);
                notifyNodeChanged("width", v);
            }
        });
        addTableRow("Width", wSpin);

        QDoubleSpinBox* hSpin = new QDoubleSpinBox();
        hSpin->setRange(80.0, 5000.0);
        hSpin->setSingleStep(20.0);
        hSpin->setDecimals(0);
        hSpin->setSuffix(" px");
        hSpin->setValue(regNode->regionHeight());
        connect(hSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, regNode](double v) {
            if (!m_updating && regNode) {
                regNode->setRegionHeight(v);
                notifyNodeChanged("height", v);
            }
        });
        addTableRow("Height", hSpin);
        return;
    }

    // 2. Common Identification: only nodes with editable titles show a Title row
    if (m_currentNode->hasEditableTitle()) {
        QLineEdit* titleEdit = new QLineEdit(m_currentNode->title());
        connect(titleEdit, &QLineEdit::textChanged, this, [this](const QString& text) {
            if (m_currentNode && !m_updating) {
                m_currentNode->setTitle(text);
                notifyNodeChanged("title", text);
                if (m_headerTitleLabel) {
                    m_headerTitleLabel->setText(text.isEmpty() ? m_currentNode->nodeType() : text);
                }
            }
        });
        addTableRow("Title", titleEdit);
    }

    // 3. Type-Specific rows via Registry
    bool handled = false;
    auto it = m_typeBuilders.find(m_currentNode->nodeType());
    if (it != m_typeBuilders.end()) {
        it.value()(m_currentNode);
        handled = true;
    } else {
        for (const auto& pair : m_predicateBuilders) {
            if (pair.first(m_currentNode)) {
                pair.second(m_currentNode);
                handled = true;
                break;
            }
        }
    }

    // 4. Dynamic generic properties from property map for unhandled / generic node types
    if (!handled) {
        populateGenericProperties();
    }

    // 5. SER and Event Recorder Configuration
    populateSerAndEventRecorderProperties(m_currentNode);

    // 6. Pin Summary rows
    populatePinSummary();
}

// Note: populateGenericProperties() and populatePinSummary() are implemented in PropertiesPanel_Builders.cpp.

void PropertiesPanel::onCellChanged(int row, int column)
{
    if (m_updating || column != 1 || !m_currentNode || !m_propertiesTable) return;

    QTableWidgetItem* keyItem = m_propertiesTable->item(row, 0);
    QTableWidgetItem* valItem = m_propertiesTable->item(row, 1);
    if (!keyItem || !valItem) return;

    QString key = keyItem->text();
    QString val = valItem->text();

    m_currentNode->setProperty(key, val);
    notifyNodeChanged(key, val);
}

void PropertiesPanel::notifyNodeChanged(const QString& propName, const QVariant& val)
{
    if (m_currentNode) {
        m_currentNode->update();
        if (m_currentNode->scene()) {
            m_currentNode->scene()->update();
        }
        if (m_currentNode->graph()) {
            emit m_currentNode->graph()->graphChanged();
        }
    }
    emit propertyChanged(propName, val);
}

void PropertiesPanel::onPropertyChanged()
{
}

void PropertiesPanel::onNodeSelectionChanged(NodeBase* node)
{
    setNode(node);
}

void PropertiesPanel::onDataTypeChanged(const QString& nodeType, const QString& newValue)
{
    Q_UNUSED(nodeType);
    if (m_currentNode) {
        m_currentNode->setProperty("dataType", newValue);
    }
}
