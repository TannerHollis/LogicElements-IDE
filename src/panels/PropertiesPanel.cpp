#include "stdafx.h"
#include "PropertiesPanel.h"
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

static QIcon getLinkVariableIcon(bool isBound = false)
{
    QIcon icon(":/LogicElementsUI/resources/icons/link.svg");
    if (!icon.isNull()) {
        return icon;
    }
    icon = QIcon(":/LogicElementsUI/resources/icons/link.png");
    if (!icon.isNull()) {
        return icon;
    }
    icon = QIcon("resources/icons/link.svg");
    if (!icon.isNull()) {
        return icon;
    }
    icon = QIcon("resources/icons/link.png");
    if (!icon.isNull()) {
        return icon;
    }

    // High quality vector chain link icon fallback (interlocking diagonal loops)
    QPixmap pix(24, 24);
    pix.fill(Qt::transparent);
    {
        QPainter p(&pix);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.translate(12.0, 12.0);
        p.rotate(-45.0); // 45-degree diagonal tilt

        QColor color = isBound ? QColor("#ffffff") : QColor("#d0d0d0");
        QPen pen(color, 2.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);

        p.drawRoundedRect(QRectF(-8.0, -3.2, 9.5, 6.4), 3.2, 3.2);
        p.drawRoundedRect(QRectF(-1.5, -3.2, 9.5, 6.4), 3.2, 3.2);
    }
    return QIcon(pix);
}

QWidget* PropertiesPanel::createBoundPropertyEditor(const QString& propKey, QWidget* literalEditor, std::function<void(const QVariant&)> onLiteralValueChanged)
{
    if (literalEditor) {
        if (auto* sb = qobject_cast<QAbstractSpinBox*>(literalEditor)) {
            sb->setButtonSymbols(QAbstractSpinBox::NoButtons);
        }
        for (auto* childSb : literalEditor->findChildren<QAbstractSpinBox*>()) {
            childSb->setButtonSymbols(QAbstractSpinBox::NoButtons);
        }
    }

    QWidget* container = new QWidget();
    QHBoxLayout* layout = new QHBoxLayout(container);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(3);

    bool isBound = m_currentNode && m_currentNode->hasPropertyVariable(propKey);
    QString boundVarName = isBound ? m_currentNode->getPropertyVariable(propKey) : QString();

    if (isBound) {
        VariableDefinition* vdef = VariableManager::instance()->getVariableByName(boundVarName);
        QString valStr = vdef ? vdef->currentValue().toString() : "undefined";
        if (valStr.isEmpty() && vdef) valStr = vdef->defaultValue().toString();

        QLabel* badge = new QLabel(QString("@%1  (%2)").arg(boundVarName, valStr), container);
        badge->setStyleSheet(
            "QLabel {"
            "  background-color: #1e1e1e;"
            "  color: #4fc1ff;"
            "  border: 1px solid #007acc;"
            "  border-radius: 3px;"
            "  padding: 2px 6px;"
            "  font-family: Consolas, 'Segoe UI', monospace;"
            "  font-weight: bold;"
            "  font-size: 11px;"
            "}");
        badge->setToolTip(QString("Bound to variable @%1\nResolved value: %2\nClick × to unbind and restore literal value.").arg(boundVarName, valStr));
        badge->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        layout->addWidget(badge);

        if (literalEditor) {
            literalEditor->hide();
            literalEditor->setParent(container);
        }

        QPushButton* unbindBtn = new QPushButton("×", container);
        unbindBtn->setFixedSize(18, 22);
        unbindBtn->setToolTip("Unbind variable (restore literal value)");
        unbindBtn->setCursor(Qt::PointingHandCursor);
        unbindBtn->setStyleSheet(
            "QPushButton {"
            "  color: #858585;"
            "  background: transparent;"
            "  border: 1px solid transparent;"
            "  border-radius: 3px;"
            "  font-size: 13px;"
            "  font-weight: bold;"
            "  padding: 0px;"
            "}"
            "QPushButton:hover {"
            "  color: #ffffff;"
            "  background-color: #c62828;"
            "  border-color: #d32f2f;"
            "}");
        connect(unbindBtn, &QPushButton::clicked, this, [this, propKey]() {
            if (m_currentNode) {
                m_currentNode->clearPropertyVariable(propKey);
                notifyNodeChanged(propKey, m_currentNode->getProperty(propKey));
                scheduleUpdateProperties();
            }
        });
        layout->addWidget(unbindBtn);
    } else {
        if (literalEditor) {
            literalEditor->setParent(container);
            literalEditor->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
            layout->addWidget(literalEditor);
        }
    }

    QPushButton* varBtn = new QPushButton(container);
    varBtn->setIcon(getLinkVariableIcon(isBound));
    varBtn->setIconSize(QSize(15, 15));
    varBtn->setFixedSize(22, 22);
    varBtn->setToolTip(isBound ? QString("Bound to variable @%1\nClick for variable binding options").arg(boundVarName)
                               : "Variable binding options (Click to bind to a variable)");
    varBtn->setCursor(Qt::PointingHandCursor);
    if (isBound) {
        varBtn->setStyleSheet(
            "QPushButton {"
            "  background-color: #0e639c;"
            "  border: 1px solid #007acc;"
            "  border-radius: 3px;"
            "  padding: 1px;"
            "}"
            "QPushButton:hover {"
            "  background-color: #1177bb;"
            "  border-color: #1faafc;"
            "}"
            "QPushButton:pressed {"
            "  background-color: #094771;"
            "  border-color: #007acc;"
            "}");
    } else {
        varBtn->setStyleSheet(
            "QPushButton {"
            "  background-color: #2d2d30;"
            "  border: 1px solid #3e3e42;"
            "  border-radius: 3px;"
            "  padding: 1px;"
            "}"
            "QPushButton:hover {"
            "  background-color: #38383c;"
            "  border-color: #007acc;"
            "}"
            "QPushButton:pressed {"
            "  background-color: #0e639c;"
            "  border-color: #007acc;"
            "}");
    }

    connect(varBtn, &QPushButton::clicked, this, [this, propKey, isBound, boundVarName, varBtn]() {
        QMenu menu(this);
        menu.setStyleSheet(
            "QMenu {"
            "  background-color: #252526;"
            "  color: #cccccc;"
            "  border: 1px solid #3e3e42;"
            "  border-radius: 4px;"
            "  padding: 4px;"
            "  font-family: 'Segoe UI', sans-serif;"
            "  font-size: 11px;"
            "}"
            "QMenu::item {"
            "  padding: 5px 24px 5px 20px;"
            "  border-radius: 2px;"
            "}"
            "QMenu::item:selected {"
            "  background-color: #094771;"
            "  color: #ffffff;"
            "}"
            "QMenu::item:disabled {"
            "  color: #666666;"
            "}"
            "QMenu::separator {"
            "  height: 1px;"
            "  background-color: #3e3e42;"
            "  margin: 4px 6px;"
            "}");

        QAction* litAct = menu.addAction("Literal Value");
        litAct->setCheckable(true);
        litAct->setChecked(!isBound);
        connect(litAct, &QAction::triggered, this, [this, propKey]() {
            if (m_currentNode) {
                m_currentNode->clearPropertyVariable(propKey);
                notifyNodeChanged(propKey, m_currentNode->getProperty(propKey));
                scheduleUpdateProperties();
            }
        });

        menu.addSeparator();

        QList<VariableDefinition*> vars = VariableManager::instance()->getVisibleVariables();
        if (vars.isEmpty()) {
            QAction* noVarsAct = menu.addAction("(No variables defined)");
            noVarsAct->setEnabled(false);
        } else {
            for (VariableDefinition* v : vars) {
                QString valStr = v->currentValue().toString();
                if (valStr.isEmpty()) valStr = v->defaultValue().toString();
                QString text = QString("@%1  (= %2)").arg(v->name(), valStr);
                QAction* varAct = menu.addAction(text);
                varAct->setCheckable(true);
                if (isBound && boundVarName.compare(v->name(), Qt::CaseInsensitive) == 0) {
                    varAct->setChecked(true);
                }
                if (!v->description().isEmpty()) {
                    varAct->setToolTip(QString("%1: %2").arg(v->name(), v->description()));
                }
                connect(varAct, &QAction::triggered, this, [this, propKey, v]() {
                    if (m_currentNode) {
                        m_currentNode->setPropertyVariable(propKey, v->name());
                        notifyNodeChanged(propKey, m_currentNode->getProperty(propKey));
                        scheduleUpdateProperties();
                    }
                });
            }
        }

        menu.addSeparator();

        QAction* newVarAct = menu.addAction("+ New Variable...");
        connect(newVarAct, &QAction::triggered, this, [this, propKey]() {
            QDialog dlg(this);
            dlg.setWindowTitle("Create New Variable");
            dlg.setStyleSheet(
                "QDialog { background-color: #252526; color: #e0e0e0; }"
                "QLabel { color: #cccccc; font-size: 11px; font-weight: bold; }"
                "QLineEdit {"
                "  background-color: #1e1e1e;"
                "  color: #ffffff;"
                "  border: 1px solid #3e3e42;"
                "  border-radius: 3px;"
                "  padding: 4px 8px;"
                "  font-family: Consolas, 'Segoe UI';"
                "  font-size: 11px;"
                "  min-height: 22px;"
                "}"
                "QLineEdit:focus { border-color: #007acc; }");
            QVBoxLayout* dlgLayout = new QVBoxLayout(&dlg);
            dlgLayout->setSpacing(8);
            dlgLayout->setContentsMargins(12, 12, 12, 12);

            QLabel* nameLbl = new QLabel("Variable Name:", &dlg);
            QLineEdit* nameEdit = new QLineEdit(&dlg);
            int idx = 1;
            while (!VariableManager::instance()->isVariableNameAvailable(QString("VAR_%1").arg(idx))) {
                idx++;
            }
            nameEdit->setText(QString("VAR_%1").arg(idx));

            QLabel* valLbl = new QLabel("Expression / Value:", &dlg);
            QLineEdit* valEdit = new QLineEdit("100.0", &dlg);

            QLabel* descLbl = new QLabel("Description (optional):", &dlg);
            QLineEdit* descEdit = new QLineEdit(&dlg);
            descEdit->setPlaceholderText("Notes or documentation...");

            dlgLayout->addWidget(nameLbl);
            dlgLayout->addWidget(nameEdit);
            dlgLayout->addWidget(valLbl);
            dlgLayout->addWidget(valEdit);
            dlgLayout->addWidget(descLbl);
            dlgLayout->addWidget(descEdit);

            QHBoxLayout* btnLayout = new QHBoxLayout();
            QPushButton* okBtn = new QPushButton("Create & Bind", &dlg);
            okBtn->setStyleSheet(
                "QPushButton {"
                "  background-color: #107c41;"
                "  color: #ffffff;"
                "  font-weight: bold;"
                "  border: 1px solid #107c41;"
                "  border-radius: 3px;"
                "  padding: 5px 14px;"
                "  font-size: 11px;"
                "}"
                "QPushButton:hover { background-color: #185a37; }");

            QPushButton* cancelBtn = new QPushButton("Cancel", &dlg);
            cancelBtn->setStyleSheet(
                "QPushButton {"
                "  background-color: #2d2d30;"
                "  color: #cccccc;"
                "  border: 1px solid #3e3e42;"
                "  border-radius: 3px;"
                "  padding: 5px 14px;"
                "  font-size: 11px;"
                "}"
                "QPushButton:hover { background-color: #38383c; color: #ffffff; }");

            btnLayout->addStretch();
            btnLayout->addWidget(cancelBtn);
            btnLayout->addWidget(okBtn);
            dlgLayout->addLayout(btnLayout);

            connect(okBtn, &QPushButton::clicked, &dlg, &QDialog::accept);
            connect(cancelBtn, &QPushButton::clicked, &dlg, &QDialog::reject);

            if (dlg.exec() == QDialog::Accepted) {
                QString newName = nameEdit->text().trimmed();
                if (newName.startsWith('@') || newName.startsWith('$') || newName.startsWith('%')) {
                    newName = newName.mid(1);
                    if (newName.endsWith('%')) newName.chop(1);
                }
                if (!newName.isEmpty()) {
                    VariableManager* vm = VariableManager::instance();
                    QString varId = QUuid::createUuid().toString();
                    VariableDefinition* vd = new VariableDefinition(varId, newName, vm);
                    if (!vm->activeModule().isEmpty()) {
                        vd->setScope(VariableScope::Module);
                        vd->setScopeTarget(vm->activeModule());
                    } else if (!vm->activeCircuit().isEmpty()) {
                        vd->setScope(VariableScope::Circuit);
                        vd->setScopeTarget(vm->activeCircuit());
                    } else {
                        vd->setScope(VariableScope::Project);
                    }
                    vd->setDataType(DataType::Float);
                    vd->setDefaultValue(valEdit->text().trimmed());
                    vd->setCurrentValue(valEdit->text().trimmed());
                    vd->setDescription(descEdit->text().trimmed().isEmpty() ? "Created from properties panel" : descEdit->text().trimmed());
                    vm->registerVariable(vd);
                    vm->saveVariables();
                    vm->evaluateAllVariables();

                    if (m_currentNode) {
                        m_currentNode->setPropertyVariable(propKey, newName);
                        notifyNodeChanged(propKey, m_currentNode->getProperty(propKey));
                        scheduleUpdateProperties();
                    }
                }
            }
        });

        menu.exec(varBtn->mapToGlobal(QPoint(0, varBtn->height())));
    });

    layout->addWidget(varBtn);
    return container;
}

void PropertiesPanel::addBoundTableRow(const QString& label, const QString& propKey, QWidget* literalEditor, std::function<void(const QVariant&)> onLiteralValueChanged)
{
    QWidget* boundEditor = createBoundPropertyEditor(propKey, literalEditor, onLiteralValueChanged);
    addTableRow(label, boundEditor);
}

void PropertiesPanel::populateTable()
{
    if (!m_currentNode || !m_propertiesTable) return;

    m_propertiesTable->setRowCount(0);
    m_propertyRows.clear();

    // 1. Dedicated standalone configurations for I/O elements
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
            }
        });
        addTableRow("Title", titleEdit);
    }

    // 3. Type-Specific rows
    bool handled = false;
    if (auto* tag = qobject_cast<TagNode*>(m_currentNode)) {
        populateTagProperties(tag);
        handled = true;
    } else if (auto* breg = qobject_cast<BoolRegisterNode*>(m_currentNode)) {
        populateBoolRegisterProperties(breg);
        handled = true;
    } else if (auto* ireg = qobject_cast<IntRegisterNode*>(m_currentNode)) {
        populateIntRegisterProperties(ireg);
        handled = true;
    } else if (auto* freg = qobject_cast<FloatRegisterNode*>(m_currentNode)) {
        populateFloatRegisterProperties(freg);
        handled = true;
    } else if (auto* creg = qobject_cast<ComplexRegisterNode*>(m_currentNode)) {
        populateComplexRegisterProperties(creg);
        handled = true;
    } else if (auto* cn = qobject_cast<ConstantNode*>(m_currentNode)) {
        populateConstantProperties(cn);
        handled = true;
    } else {
        QString type = m_currentNode->nodeType();
        if (type == "TON" || type == "TOF" || type == "TP") {
            populateTimerProperties(m_currentNode);
            handled = true;
        } else if (type == "CTU" || type == "CTD" || type == "CTUD") {
            populateCounterProperties(m_currentNode);
            handled = true;
        } else if (auto* sc = qobject_cast<ScaleNode*>(m_currentNode)) {
            populateScaleProperties(sc);
            handled = true;
        } else if (auto* cl = qobject_cast<ClampNode*>(m_currentNode)) {
            populateClampProperties(cl);
            handled = true;
        } else if (m_currentNode->isComparator() || type == "CMP" || type == "COMPARE") {
            populateComparatorProperties(m_currentNode);
            handled = true;
        } else if (m_currentNode->isArithmeticOp() || type == "ADD" || type == "SUBTRACT" || type == "SUB" || type == "MULTIPLY" || type == "MUL" || type == "DIVIDE" || type == "DIV" || type == "MIN" || type == "MAX") {
            populateArithmeticProperties(m_currentNode);
            handled = true;
        } else if (m_currentNode->isBooleanGate() || type == "AND" || type == "OR" || type == "XOR" || type == "NAND" || type == "NOR" || type == "NOT") {
            populateLogicGateProperties(m_currentNode);
            handled = true;
        } else if (type == "RTRIG" || type == "FTRIG" || type == "LATCH" || type == "EVENT_REC_TRIG" || qobject_cast<LatchNode*>(m_currentNode) || qobject_cast<EventRecTriggerNode*>(m_currentNode)) {
            populateLatchTriggerProperties(m_currentNode);
            handled = true;
        } else if (auto* pid = qobject_cast<PidNode*>(m_currentNode)) {
            populatePidProperties(pid);
            handled = true;
        } else if (auto* ovc = qobject_cast<OvercurrentNode*>(m_currentNode)) {
            populateOvercurrentProperties(ovc);
            handled = true;
        } else if (auto* d87 = qobject_cast<Diff87Node*>(m_currentNode)) {
            populateDiff87Properties(d87);
            handled = true;
        } else if (auto* d21 = qobject_cast<Dist21Node*>(m_currentNode)) {
            populateDist21Properties(d21);
            handled = true;
        } else if (auto* fe = qobject_cast<FreqEstNode*>(m_currentNode)) {
            populateFreqEstProperties(fe);
            handled = true;
        } else if (type == "PHASOR_1P" || type == "PHASOR_3P" || type == "SYM_COMP") {
            populatePhasorProperties(m_currentNode);
            handled = true;
        } else if (auto* pcomp = qobject_cast<PhaseCompNode*>(m_currentNode)) {
            populatePhaseCompProperties(pcomp);
            handled = true;
        } else if (auto* i2c = qobject_cast<I2CNode*>(m_currentNode)) {
            populateI2CProperties(i2c);
            handled = true;
        } else if (auto* spi = qobject_cast<SpiNode*>(m_currentNode)) {
            populateSpiProperties(spi);
            handled = true;
        } else if (type == "LPF" || type == "BIQUAD" || type == "FIR_FILTER" || type == "MOVING_AVG" || type == "RATE_LIMITER" ||
                   type == "DEADBAND" || type == "WASHOUT" || type == "PEAK_DETECTOR" || type == "RMS" ||
                   type == "MEDIAN_FILTER" || type == "MEDIAN" || type == "DERIVATIVE" ||
                   type == "ZERO_CROSSING" || type == "LUT_1D" || type == "TOTALIZER" || type == "MIN_MAX_HOLD" ||
                   qobject_cast<LpfNode*>(m_currentNode) || qobject_cast<BiquadNode*>(m_currentNode) ||
                   qobject_cast<FirFilterNode*>(m_currentNode) ||
                   qobject_cast<MovingAvgNode*>(m_currentNode) || qobject_cast<RateLimiterNode*>(m_currentNode) ||
                   qobject_cast<DeadbandNode*>(m_currentNode) || qobject_cast<WashoutNode*>(m_currentNode) ||
                   qobject_cast<PeakDetectorNode*>(m_currentNode) || qobject_cast<RmsNode*>(m_currentNode) ||
                   qobject_cast<MedianFilterNode*>(m_currentNode) || qobject_cast<DerivativeNode*>(m_currentNode) ||
                   qobject_cast<ZeroCrossingNode*>(m_currentNode) || qobject_cast<Lut1DNode*>(m_currentNode) ||
                   qobject_cast<TotalizerNode*>(m_currentNode) || qobject_cast<MinMaxHoldNode*>(m_currentNode)) {
            populateDspProperties(m_currentNode);
            handled = true;
        } else if (auto* cnode = qobject_cast<CustomNode*>(m_currentNode)) {
            populateCustomNodeProperties(cnode);
            handled = true;
        } else if (auto* cbNode = qobject_cast<CodeBlockNode*>(m_currentNode)) {
            populateCodeBlockProperties(cbNode);
            handled = true;
        } else if (qobject_cast<VariableNode*>(m_currentNode)) {
            populateVariableProperties(m_currentNode);
            handled = true;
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

void PropertiesPanel::populateSerAndEventRecorderProperties(NodeBase* node)
{
    if (!node) return;

    bool isBoolReg = (qobject_cast<BoolRegisterNode*>(node) != nullptr) || (node->nodeType().toUpper() == "BOOLREGISTER");
    bool isDigitalIO = (node->nodeType().toUpper() == "DIGITALOUTPUT") || (node->nodeType().toUpper() == "OUTPUT") ||
                       (node->nodeType().toUpper() == "DIGITALINPUT") || (node->nodeType().toUpper() == "INPUT");
    bool isRegister = isBoolReg ||
                      (qobject_cast<IntRegisterNode*>(node) != nullptr) || (node->nodeType().toUpper() == "INTREGISTER") ||
                      (qobject_cast<FloatRegisterNode*>(node) != nullptr) || (node->nodeType().toUpper() == "FLOATREGISTER") ||
                      (qobject_cast<ComplexRegisterNode*>(node) != nullptr) || (node->nodeType().toUpper() == "COMPLEXREGISTER");

    // SER Monitoring: applicable to boolean registers and digital I/O
    if (isBoolReg || isDigitalIO) {
        QCheckBox* serCheck = new QCheckBox("Monitor in SER Buffer");
        serCheck->setChecked(node->isSerEnabled());

        QComboBox* serTriggerCombo = new QComboBox();
        serTriggerCombo->addItem("Rising Edge", "rising");
        serTriggerCombo->addItem("Falling Edge", "falling");
        serTriggerCombo->addItem("Both Edges", "both");
        QString curTrig = node->serTrigger().toLower();
        if (curTrig == "falling") serTriggerCombo->setCurrentIndex(1);
        else if (curTrig == "both") serTriggerCombo->setCurrentIndex(2);
        else serTriggerCombo->setCurrentIndex(0);
        serTriggerCombo->setEnabled(node->isSerEnabled());

        connect(serCheck, &QCheckBox::toggled, this, [this, node, serTriggerCombo](bool checked) {
            if (!m_updating && node) {
                node->setSerEnabled(checked);
                serTriggerCombo->setEnabled(checked);
                notifyNodeChanged("ser", checked);
                notifyNodeChanged("serEnabled", checked);
            }
        });

        connect(serTriggerCombo, &QComboBox::currentIndexChanged, this, [this, node, serTriggerCombo](int idx) {
            if (!m_updating && node && idx >= 0) {
                QString trig = serTriggerCombo->itemData(idx).toString();
                node->setSerTrigger(trig);
                notifyNodeChanged("serTrigger", trig);
                notifyNodeChanged("ser_trigger", trig);
            }
        });

        addTableRow("SER Monitored", serCheck);
        addTableRow("SER Edge", serTriggerCombo);
    }

    // Event Recorder (Oscillography): registers only allowed for monitored channels
    if (isRegister) {
        QWidget* recLevelsWidget = new QWidget();
        QHBoxLayout* recLevelsLayout = new QHBoxLayout(recLevelsWidget);
        recLevelsLayout->setContentsMargins(2, 2, 2, 2);
        recLevelsLayout->setSpacing(8);

        QCheckBox* l1Check = new QCheckBox("L1 (Fast)");
        l1Check->setChecked(node->isEventRecEnabledForLevel(1));
        connect(l1Check, &QCheckBox::toggled, this, [this, node](bool checked) {
            if (!m_updating && node) {
                node->setEventRecLevelEnabled(1, checked);
                notifyNodeChanged("eventRecLevelsMask", node->eventRecLevelsMask());
                notifyNodeChanged("eventRecEnabled", node->isEventRecEnabled());
            }
        });
        recLevelsLayout->addWidget(l1Check);

        QCheckBox* l2Check = new QCheckBox("L2 (Med)");
        l2Check->setChecked(node->isEventRecEnabledForLevel(2));
        connect(l2Check, &QCheckBox::toggled, this, [this, node](bool checked) {
            if (!m_updating && node) {
                node->setEventRecLevelEnabled(2, checked);
                notifyNodeChanged("eventRecLevelsMask", node->eventRecLevelsMask());
                notifyNodeChanged("eventRecEnabled", node->isEventRecEnabled());
            }
        });
        recLevelsLayout->addWidget(l2Check);

        QCheckBox* l3Check = new QCheckBox("L3 (Slow)");
        l3Check->setChecked(node->isEventRecEnabledForLevel(3));
        connect(l3Check, &QCheckBox::toggled, this, [this, node](bool checked) {
            if (!m_updating && node) {
                node->setEventRecLevelEnabled(3, checked);
                notifyNodeChanged("eventRecLevelsMask", node->eventRecLevelsMask());
                notifyNodeChanged("eventRecEnabled", node->isEventRecEnabled());
            }
        });
        recLevelsLayout->addWidget(l3Check);

        addTableRow("Event Recorder Levels", recLevelsWidget);
    }
}

void PropertiesPanel::populateTagProperties(TagNode* node)
{
    // Tag Name
    QLineEdit* tagEdit = new QLineEdit(node->tagName());
    connect(tagEdit, &QLineEdit::textChanged, this, [this, node](const QString& txt) {
        if (!m_updating) {
            node->setTagName(txt);
            notifyNodeChanged("tagName", txt);
        }
    });
    addTableRow("Tag Name", tagEdit);

    // Direction (Send / Receive)
    QComboBox* dirCombo = new QComboBox();
    dirCombo->addItem("Send (Publisher)", "send");
    dirCombo->addItem("Receive (Subscriber)", "receive");
    int dirIdx = (node->direction().toLower() == "receive") ? 1 : 0;
    dirCombo->setCurrentIndex(dirIdx);
    connect(dirCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, node, dirCombo](int idx) {
        if (!m_updating && idx >= 0) {
            QString dir = dirCombo->itemData(idx).toString();
            node->setDirection(dir);
            notifyNodeChanged("direction", dir);
            scheduleUpdateProperties();
        }
    });
    addTableRow("Direction", dirCombo);

    // Data Type
    QComboBox* typeCombo = new QComboBox();
    typeCombo->addItem("Boolean", static_cast<int>(DataType::Boolean));
    typeCombo->addItem("Integer", static_cast<int>(DataType::Integer));
    typeCombo->addItem("Float", static_cast<int>(DataType::Float));
    typeCombo->addItem("Complex", static_cast<int>(DataType::Complex));
    if (node->tagDataType() == DataType::Integer) typeCombo->setCurrentIndex(1);
    else if (node->tagDataType() == DataType::Float) typeCombo->setCurrentIndex(2);
    else if (node->tagDataType() == DataType::Complex) typeCombo->setCurrentIndex(3);
    else typeCombo->setCurrentIndex(0);

    connect(typeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, node, typeCombo](int idx) {
        if (!m_updating && idx >= 0) {
            DataType dt = static_cast<DataType>(typeCombo->itemData(idx).toInt());
            node->setTagDataType(dt);
            notifyNodeChanged("dataType", typeCombo->currentText());
            scheduleUpdateProperties();
        }
    });
    addTableRow("Data Type", typeCombo);

    // Linked Navigation section
    if (node->isSender()) {
        auto recs = node->findMatchingReceivers();
        if (recs.isEmpty()) {
            const auto& theme = ThemeManager::instance()->currentTheme();
            QLabel* lbl = new QLabel("No receivers linked");
            lbl->setStyleSheet(QString("color: %1; font-style: italic;").arg(theme.textSecondary.name()));
            addTableRow("Linked Receivers", lbl);
        } else {
            QWidget* container = new QWidget();
            QVBoxLayout* l = new QVBoxLayout(container);
            l->setContentsMargins(0, 0, 0, 0);
            l->setSpacing(2);
            for (const auto& r : recs) {
                QPushButton* btn = new QPushButton(QString("Go to: %1 (%2, %3)")
                    .arg(r.sheetName)
                    .arg(qRound(r.node->pos().x()))
                    .arg(qRound(r.node->pos().y())));
                btn->setCursor(Qt::PointingHandCursor);
                btn->setStyleSheet("text-align: left; padding: 3px 6px; font-size: 11px;");
                connect(btn, &QPushButton::clicked, this, [node, r]() {
                    emit node->tagNavigationRequested(r.node);
                });
                l->addWidget(btn);
            }
            addTableRow(QString("Linked Receivers (%1)").arg(recs.size()), container);
        }
    } else { // Receiver
        auto senders = node->findMatchingSenders();
        if (senders.isEmpty()) {
            const auto& theme = ThemeManager::instance()->currentTheme();
            QLabel* lbl = new QLabel("No publisher found");
            lbl->setStyleSheet(QString("color: %1; font-style: italic;").arg(theme.textSecondary.name()));
            addTableRow("Publisher", lbl);
        } else {
            TagNode::TagTargetInfo s = senders.first();
            QPushButton* btn = new QPushButton(QString("Go to: %1 (%2, %3)")
                .arg(s.sheetName)
                .arg(qRound(s.node->pos().x()))
                .arg(qRound(s.node->pos().y())));
            btn->setCursor(Qt::PointingHandCursor);
            btn->setStyleSheet("text-align: left; padding: 3px 6px; font-size: 11px;");
            connect(btn, &QPushButton::clicked, this, [node, s]() {
                emit node->tagNavigationRequested(s.node);
            });
            addTableRow("Publisher", btn);
        }
    }
}

void PropertiesPanel::populatePortInputProperties(PortInputNode* inPort)
{
    if (!inPort) return;

    // Port Name
    QLineEdit* nameEdit = new QLineEdit(inPort->portName(), this);
    connect(nameEdit, &QLineEdit::textChanged, this, [this, inPort](const QString& text) {
        if (!m_updating && inPort) {
            inPort->setPortName(text);
            notifyNodeChanged("port_name", text);
        }
    });
    addTableRow("Port Name", nameEdit);

    // Data Type
    QComboBox* typeCombo = new QComboBox(this);
    typeCombo->addItem("Boolean", static_cast<int>(DataType::Boolean));
    typeCombo->addItem("Integer", static_cast<int>(DataType::Integer));
    typeCombo->addItem("Float", static_cast<int>(DataType::Float));
    typeCombo->addItem("Complex", static_cast<int>(DataType::Complex));

    DataType curType = inPort->portDataType();
    int idx = typeCombo->findData(static_cast<int>(curType));
    if (idx >= 0) typeCombo->setCurrentIndex(idx);

    connect(typeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, inPort, typeCombo](int index) {
        if (!m_updating && inPort && index >= 0) {
            DataType dt = static_cast<DataType>(typeCombo->itemData(index).toInt());
            inPort->setPortDataType(dt);
            notifyNodeChanged("data_type", typeCombo->currentText());
            scheduleUpdateProperties();
        }
    });
    addTableRow("Data Type", typeCombo);
}

void PropertiesPanel::populatePortOutputProperties(PortOutputNode* outPort)
{
    if (!outPort) return;

    // Port Name
    QLineEdit* nameEdit = new QLineEdit(outPort->portName(), this);
    connect(nameEdit, &QLineEdit::textChanged, this, [this, outPort](const QString& text) {
        if (!m_updating && outPort) {
            outPort->setPortName(text);
            notifyNodeChanged("port_name", text);
        }
    });
    addTableRow("Port Name", nameEdit);

    // Data Type
    QComboBox* typeCombo = new QComboBox(this);
    typeCombo->addItem("Boolean", static_cast<int>(DataType::Boolean));
    typeCombo->addItem("Integer", static_cast<int>(DataType::Integer));
    typeCombo->addItem("Float", static_cast<int>(DataType::Float));
    typeCombo->addItem("Complex", static_cast<int>(DataType::Complex));

    DataType curType = outPort->portDataType();
    int idx = typeCombo->findData(static_cast<int>(curType));
    if (idx >= 0) typeCombo->setCurrentIndex(idx);

    connect(typeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, outPort, typeCombo](int index) {
        if (!m_updating && outPort && index >= 0) {
            DataType dt = static_cast<DataType>(typeCombo->itemData(index).toInt());
            outPort->setPortDataType(dt);
            notifyNodeChanged("data_type", typeCombo->currentText());
            scheduleUpdateProperties();
        }
    });
    addTableRow("Data Type", typeCombo);
}

void PropertiesPanel::populateDigitalInputProperties(DigitalInputNode* node)
{
    // Synchronize node alias with board profile if needed
    PinInfo curPin = m_boardProfile.getPinInfo(node->address());
    if (node->alias().isEmpty() && !curPin.alias.isEmpty()) {
        node->setAlias(curPin.alias);
        node->update();
    }

    QComboBox* inCombo = new QComboBox();
    int activeIndex = -1;
    int maxDin = m_boardProfile.limits().digitalInputs;

    for (int i = 0; i < maxDin; ++i) {
        QString addr = QString("%I%1").arg(i);
        PinInfo p = m_boardProfile.getPinInfo(addr);
        QString label = !p.alias.trimmed().isEmpty()
            ? QString("Input %1 (%2)").arg(i).arg(p.alias.trimmed())
            : QString("Input %1").arg(i);

        inCombo->addItem(label, addr);
        if (p.address.compare(node->address(), Qt::CaseInsensitive) == 0 ||
            addr.compare(node->address(), Qt::CaseInsensitive) == 0) {
            activeIndex = i;
        }
    }

    if (activeIndex >= 0) inCombo->setCurrentIndex(activeIndex);

    connect(inCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, node, inCombo](int idx) {
        if (!m_updating && idx >= 0) {
            QString addr = inCombo->itemData(idx).toString();
            PinInfo p = m_boardProfile.getPinInfo(addr);
            node->setAlias(p.alias);
            node->setAddress(addr);
            node->update();
            notifyNodeChanged("address", addr);
            scheduleUpdateProperties();
        }
    });

    addTableRow("Input", inCombo);
}

void PropertiesPanel::populateDigitalOutputProperties(DigitalOutputNode* node)
{
    // Synchronize node alias with board profile if needed
    PinInfo curPin = m_boardProfile.getPinInfo(node->address());
    if (node->alias().isEmpty() && !curPin.alias.isEmpty()) {
        node->setAlias(curPin.alias);
        node->update();
    }

    QComboBox* outCombo = new QComboBox();
    int activeIndex = -1;
    int maxDout = m_boardProfile.limits().digitalOutputs;

    for (int i = 0; i < maxDout; ++i) {
        QString addr = QString("%Q%1").arg(i);
        PinInfo p = m_boardProfile.getPinInfo(addr);
        QString label = !p.alias.trimmed().isEmpty()
            ? QString("Output %1 (%2)").arg(i).arg(p.alias.trimmed())
            : QString("Output %1").arg(i);

        outCombo->addItem(label, addr);
        if (p.address.compare(node->address(), Qt::CaseInsensitive) == 0 ||
            addr.compare(node->address(), Qt::CaseInsensitive) == 0) {
            activeIndex = i;
        }
    }

    if (activeIndex >= 0) outCombo->setCurrentIndex(activeIndex);

    connect(outCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, node, outCombo](int idx) {
        if (!m_updating && idx >= 0) {
            QString addr = outCombo->itemData(idx).toString();
            PinInfo p = m_boardProfile.getPinInfo(addr);
            node->setAlias(p.alias);
            node->setAddress(addr);
            node->update();
            notifyNodeChanged("address", addr);
            scheduleUpdateProperties();
        }
    });

    addTableRow("Output", outCombo);

    QComboBox* safeCombo = new QComboBox();
    safeCombo->addItem("0 (De-energized / Low)", 0);
    safeCombo->addItem("1 (Energized / High)", 1);
    safeCombo->setCurrentIndex(node->safeState() == 1 ? 1 : 0);
    connect(safeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, node, safeCombo](int idx) {
        if (!m_updating && idx >= 0) {
            int state = safeCombo->itemData(idx).toInt();
            node->setSafeState(state);
            notifyNodeChanged("safe_state", state);
        }
    });
    addBoundTableRow("Safe State", "safe_state", safeCombo, [node](const QVariant& v) {
        node->setSafeState(v.toInt());
    });

    QPushButton* pulseBtn = new QPushButton("Pulse (1s)");
    pulseBtn->setToolTip("Send a 1-second pulse to this output pin on hardware");
    connect(pulseBtn, &QPushButton::clicked, this, [this, node]() {
        QString target = !node->alias().trimmed().isEmpty() ? node->alias().trimmed() : node->address().trimmed();
        emit pulseRequested(target, 1.0f);
    });
    addTableRow("Hardware Pulse", pulseBtn);
}

void PropertiesPanel::populateAnalogInputProperties(AnalogInputNode* node)
{
    // Synchronize node alias with board profile if needed
    QString curAddr = QString("AIN%1").arg(node->channel());
    PinInfo curPin = m_boardProfile.getPinInfo(curAddr);
    if (node->alias() != curPin.alias) {
        node->setAlias(curPin.alias);
        node->update();
    }

    QComboBox* chCombo = new QComboBox();
    int maxAin = m_boardProfile.limits().analogInputs;
    int activeIdx = -1;

    for (int i = 0; i < maxAin; ++i) {
        QString addr = QString("AIN%1").arg(i);
        PinInfo p = m_boardProfile.getPinInfo(addr);
        QString label = !p.alias.trimmed().isEmpty()
            ? QString("Analog %1 (%2)").arg(i).arg(p.alias.trimmed())
            : QString("Analog %1").arg(i);
        chCombo->addItem(label, i);
        if (i == node->channel()) activeIdx = i;
    }

    if (activeIdx >= 0) chCombo->setCurrentIndex(activeIdx);

    connect(chCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, node, chCombo](int idx) {
        if (!m_updating && idx >= 0) {
            int ch = chCombo->itemData(idx).toInt();
            PinInfo p = m_boardProfile.getPinInfo(QString("AIN%1").arg(ch));
            node->setAlias(p.alias);
            node->setChannel(ch);
            node->update();
            notifyNodeChanged("channel", ch);
            scheduleUpdateProperties();
        }
    });
    addTableRow("Input", chCombo);

    QComboBox* modeCombo = new QComboBox();
    modeCombo->addItem("Raw Integer (ADC counts)", "raw");
    modeCombo->addItem("Scaled Floating-Point (Eng. Units)", "float");
    modeCombo->setCurrentIndex(node->mode().toLower() == "float" ? 1 : 0);
    connect(modeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, node, modeCombo](int idx) {
        if (!m_updating && idx >= 0) {
            QString m = modeCombo->itemData(idx).toString();
            node->setMode(m);
            notifyNodeChanged("mode", m);
            scheduleUpdateProperties();
        }
    });
    addTableRow("Output Mode", modeCombo);

    if (node->mode().toLower() == "float") {
        QDoubleSpinBox* rawMinSpin = new QDoubleSpinBox();
        rawMinSpin->setRange(0.0, 65535.0);
        rawMinSpin->setValue(node->rawMin());
        connect(rawMinSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node](double v) {
            if (!m_updating) { node->setRawMin(v); notifyNodeChanged("rawMin", v); }
        });
        addBoundTableRow("Raw Min", "rawMin", rawMinSpin, [node](const QVariant& v) {
            node->setRawMin(v.toDouble());
        });

        QDoubleSpinBox* rawMaxSpin = new QDoubleSpinBox();
        rawMaxSpin->setRange(0.0, 65535.0);
        rawMaxSpin->setValue(node->rawMax());
        connect(rawMaxSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node](double v) {
            if (!m_updating) { node->setRawMax(v); notifyNodeChanged("rawMax", v); }
        });
        addBoundTableRow("Raw Max", "rawMax", rawMaxSpin, [node](const QVariant& v) {
            node->setRawMax(v.toDouble());
        });

        QDoubleSpinBox* sMinSpin = new QDoubleSpinBox();
        sMinSpin->setRange(-1000000.0, 1000000.0);
        sMinSpin->setValue(node->scaleMin());
        connect(sMinSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node](double v) {
            if (!m_updating) { node->setScaleMin(v); notifyNodeChanged("scaleMin", v); }
        });
        addBoundTableRow("Scale Min", "scaleMin", sMinSpin, [node](const QVariant& v) {
            node->setScaleMin(v.toDouble());
        });

        QDoubleSpinBox* sMaxSpin = new QDoubleSpinBox();
        sMaxSpin->setRange(-1000000.0, 1000000.0);
        sMaxSpin->setValue(node->scaleMax());
        connect(sMaxSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node](double v) {
            if (!m_updating) { node->setScaleMax(v); notifyNodeChanged("scaleMax", v); }
        });
        addBoundTableRow("Scale Max", "scaleMax", sMaxSpin, [node](const QVariant& v) {
            node->setScaleMax(v.toDouble());
        });

        QLineEdit* unitEdit = new QLineEdit(node->units());
        connect(unitEdit, &QLineEdit::textChanged, this, [this, node](const QString& u) {
            if (!m_updating) { node->setUnits(u); notifyNodeChanged("units", u); }
        });
        addTableRow("Engineering Unit", unitEdit);

        QCheckBox* clampCheck = new QCheckBox("Clamp to Bounds");
        clampCheck->setChecked(node->clamp());
        connect(clampCheck, &QCheckBox::toggled, this, [this, node](bool c) {
            if (!m_updating) { node->setClamp(c); notifyNodeChanged("clamp", c); }
        });
        addBoundTableRow("Clamp", "clamp", clampCheck, [node](const QVariant& v) {
            node->setClamp(v.toBool());
        });
    }
}

void PropertiesPanel::populateAnalogOutputProperties(AnalogOutputNode* node)
{
    // Synchronize node alias with board profile if needed
    QString curAddr = QString("AOUT%1").arg(node->channel());
    PinInfo curPin = m_boardProfile.getPinInfo(curAddr);
    if (!curPin.alias.isEmpty() && node->alias().isEmpty()) {
        node->setAlias(curPin.alias);
        node->update();
    }

    QComboBox* chCombo = new QComboBox();
    int maxAout = m_boardProfile.limits().analogOutputs;
    if (maxAout <= 0) maxAout = 16;
    int activeIdx = -1;

    for (int i = 0; i < maxAout; ++i) {
        QString addr = QString("AOUT%1").arg(i);
        PinInfo p = m_boardProfile.getPinInfo(addr);
        QString label = !p.alias.trimmed().isEmpty()
            ? QString("Analog Out %1 (%2)").arg(i).arg(p.alias.trimmed())
            : QString("Analog Out %1").arg(i);
        chCombo->addItem(label, i);
        if (i == node->channel()) activeIdx = i;
    }

    if (activeIdx >= 0) chCombo->setCurrentIndex(activeIdx);

    connect(chCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, node, chCombo](int idx) {
        if (!m_updating && idx >= 0) {
            int ch = chCombo->itemData(idx).toInt();
            PinInfo p = m_boardProfile.getPinInfo(QString("AOUT%1").arg(ch));
            node->setAlias(p.alias);
            node->setChannel(ch);
            node->update();
            notifyNodeChanged("channel", ch);
            scheduleUpdateProperties();
        }
    });
    addTableRow("Output", chCombo);

    QDoubleSpinBox* safeSpin = new QDoubleSpinBox();
    safeSpin->setRange(-1000000.0, 1000000.0);
    safeSpin->setValue(node->safeValue());
    connect(safeSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node](double v) {
        if (!m_updating) {
            node->setSafeValue(v);
            notifyNodeChanged("safe_value", v);
        }
    });
    addBoundTableRow("Safe Value", "safe_value", safeSpin, [node](const QVariant& v) {
        node->setSafeValue(v.toDouble());
    });
}

void PropertiesPanel::populateBoolRegisterProperties(BoolRegisterNode* node)
{
    QLineEdit* aliasEdit = new QLineEdit(node->alias());
    aliasEdit->setPlaceholderText("e.g. MOTOR_RUN");
    connect(aliasEdit, &QLineEdit::textChanged, this, [this, node](const QString& text) {
        if (!m_updating && node) {
            node->setAlias(text);
            node->update();
            notifyNodeChanged("alias", text);
            if (m_headerTitleLabel) {
                m_headerTitleLabel->setText(text.trimmed().isEmpty() ? node->nodeType() : text.trimmed());
            }
        }
    });
    addTableRow("Alias", aliasEdit);
}

void PropertiesPanel::populateIntRegisterProperties(IntRegisterNode* node)
{
    QLineEdit* aliasEdit = new QLineEdit(node->alias());
    aliasEdit->setPlaceholderText("e.g. COUNT");
    connect(aliasEdit, &QLineEdit::textChanged, this, [this, node](const QString& text) {
        if (!m_updating && node) {
            node->setAlias(text);
            node->update();
            notifyNodeChanged("alias", text);
            if (m_headerTitleLabel) {
                m_headerTitleLabel->setText(text.trimmed().isEmpty() ? node->nodeType() : text.trimmed());
            }
        }
    });
    addTableRow("Alias", aliasEdit);
}

void PropertiesPanel::populateFloatRegisterProperties(FloatRegisterNode* node)
{
    QLineEdit* aliasEdit = new QLineEdit(node->alias());
    aliasEdit->setPlaceholderText("e.g. TEMP_SETPT");
    connect(aliasEdit, &QLineEdit::textChanged, this, [this, node](const QString& text) {
        if (!m_updating && node) {
            node->setAlias(text);
            node->update();
            notifyNodeChanged("alias", text);
            if (m_headerTitleLabel) {
                m_headerTitleLabel->setText(text.trimmed().isEmpty() ? node->nodeType() : text.trimmed());
            }
        }
    });
    addTableRow("Alias", aliasEdit);
}

void PropertiesPanel::populateComplexRegisterProperties(ComplexRegisterNode* node)
{
    QLineEdit* aliasEdit = new QLineEdit(node->alias());
    aliasEdit->setPlaceholderText("e.g. V_PHASOR");
    connect(aliasEdit, &QLineEdit::textChanged, this, [this, node](const QString& text) {
        if (!m_updating && node) {
            node->setAlias(text);
            node->update();
            notifyNodeChanged("alias", text);
            if (m_headerTitleLabel) {
                m_headerTitleLabel->setText(text.trimmed().isEmpty() ? node->nodeType() : text.trimmed());
            }
        }
    });
    addTableRow("Alias", aliasEdit);
}

void PropertiesPanel::populateConstantProperties(ConstantNode* node)
{
    QComboBox* typeCombo = new QComboBox();
    typeCombo->addItem("Boolean", static_cast<int>(DataType::Boolean));
    typeCombo->addItem("Integer", static_cast<int>(DataType::Integer));
    typeCombo->addItem("Float", static_cast<int>(DataType::Float));
    if (node->dataType() == DataType::Integer) typeCombo->setCurrentIndex(1);
    else if (node->dataType() == DataType::Float) typeCombo->setCurrentIndex(2);
    else typeCombo->setCurrentIndex(0);

    connect(typeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, node, typeCombo](int idx) {
        if (!m_updating && idx >= 0) {
            DataType dt = static_cast<DataType>(typeCombo->itemData(idx).toInt());
            node->setDataType(dt);
            notifyNodeChanged("dataType", static_cast<int>(dt));
            notifyNodeChanged("value", node->value());
            scheduleUpdateProperties();
        }
    });
    addTableRow("Data Type", typeCombo);

    if (node->dataType() == DataType::Boolean) {
        QComboBox* valCombo = new QComboBox();
        valCombo->addItem("0 (False / Low)", 0);
        valCombo->addItem("1 (True / High)", 1);
        valCombo->setCurrentIndex(node->value().toInt() != 0 ? 1 : 0);
        connect(valCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, node, valCombo](int i) {
            if (!m_updating) {
                int val = valCombo->itemData(i).toInt();
                node->setValue(val != 0);
                notifyNodeChanged("value", val != 0);
            }
        });
        addBoundTableRow("Constant Value", "value", valCombo);
    } else if (node->dataType() == DataType::Float) {
        QLineEdit* valEdit = new QLineEdit(node->getRawProperty("value").toString());
        valEdit->setPlaceholderText("e.g. 3.1415, @MY_VAR");
        connect(valEdit, &QLineEdit::textChanged, this, [this, node](const QString& text) {
            if (!m_updating) {
                node->setValue(text);
                notifyNodeChanged("value", text);
            }
        });
        addBoundTableRow("Constant Value", "value", valEdit);
    } else {
        QLineEdit* valEdit = new QLineEdit(node->getRawProperty("value").toString());
        valEdit->setPlaceholderText("e.g. 42, @MY_VAR");
        connect(valEdit, &QLineEdit::textChanged, this, [this, node](const QString& text) {
            if (!m_updating) {
                node->setValue(text);
                notifyNodeChanged("value", text);
            }
        });
        addBoundTableRow("Constant Value", "value", valEdit);
    }
}

void PropertiesPanel::populateTimerProperties(NodeBase* node)
{
    QSpinBox* ptSpin = new QSpinBox();
    ptSpin->setRange(1, 3600000);
    ptSpin->setSuffix(" ms");
    int curMs = node->getProperty("preset_ms").toInt();
    if (curMs <= 0) curMs = node->getProperty("presetTime").toInt();
    ptSpin->setValue(curMs > 0 ? curMs : 1000);
    connect(ptSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, node](int v) {
        if (!m_updating) {
            node->setProperty("preset_ms", v);
            node->setProperty("presetTime", v);
            notifyNodeChanged("preset_ms", v);
            notifyNodeChanged("presetTime", v);
        }
    });
    addBoundTableRow("Preset Time (PT)", "preset_ms", ptSpin);

    QComboBox* resCombo = new QComboBox();
    resCombo->addItems(QStringList() << "1 ms (High Precision)" << "10 ms (Standard)" << "100 ms (Long Duration)");
    addTableRow("Resolution", resCombo);
}

void PropertiesPanel::populateCounterProperties(NodeBase* node)
{
    QSpinBox* pvSpin = new QSpinBox();
    pvSpin->setRange(0, 65535);
    int curPv = node->getProperty("preset").toInt();
    if (curPv <= 0) curPv = node->getProperty("presetValue").toInt();
    pvSpin->setValue(curPv);
    connect(pvSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, node](int v) {
        if (!m_updating) {
            node->setProperty("preset", v);
            node->setProperty("presetValue", v);
            notifyNodeChanged("preset", v);
            notifyNodeChanged("presetValue", v);
        }
    });
    addBoundTableRow("Preset Value (PV)", "preset", pvSpin);
}

void PropertiesPanel::populateScaleProperties(ScaleNode* node)
{
    QDoubleSpinBox* inMin = new QDoubleSpinBox(); inMin->setRange(-1000000, 1000000); inMin->setValue(node->inMin());
    connect(inMin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node](double v) { if (!m_updating) { node->setInMin(v); notifyNodeChanged("in_min", v); } });
    addBoundTableRow("In Min", "in_min", inMin);

    QDoubleSpinBox* inMax = new QDoubleSpinBox(); inMax->setRange(-1000000, 1000000); inMax->setValue(node->inMax());
    connect(inMax, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node](double v) { if (!m_updating) { node->setInMax(v); notifyNodeChanged("in_max", v); } });
    addBoundTableRow("In Max", "in_max", inMax);

    QDoubleSpinBox* outMin = new QDoubleSpinBox(); outMin->setRange(-1000000, 1000000); outMin->setValue(node->outMin());
    connect(outMin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node](double v) { if (!m_updating) { node->setOutMin(v); notifyNodeChanged("out_min", v); } });
    addBoundTableRow("Out Min", "out_min", outMin);

    QDoubleSpinBox* outMax = new QDoubleSpinBox(); outMax->setRange(-1000000, 1000000); outMax->setValue(node->outMax());
    connect(outMax, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node](double v) { if (!m_updating) { node->setOutMax(v); notifyNodeChanged("out_max", v); } });
    addBoundTableRow("Out Max", "out_max", outMax);

    QCheckBox* clampCheck = new QCheckBox("Clamp to Output Range");
    clampCheck->setChecked(node->property("clamp").toBool());
    connect(clampCheck, &QCheckBox::toggled, this, [this, node](bool c) { if (!m_updating) { node->setProperty("clamp", c); notifyNodeChanged("clamp", c); } });
    addBoundTableRow("Clamp", "clamp", clampCheck, [node](const QVariant& v) {
        node->setProperty("clamp", v.toBool());
    });
}

void PropertiesPanel::populateClampProperties(ClampNode* node)
{
    QDoubleSpinBox* minLimit = new QDoubleSpinBox(); minLimit->setRange(-1000000, 1000000); minLimit->setValue(node->minVal());
    connect(minLimit, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node](double v) { if (!m_updating) { node->setMinVal(v); notifyNodeChanged("min_val", v); } });
    addBoundTableRow("Min Limit", "min_val", minLimit);

    QDoubleSpinBox* maxLimit = new QDoubleSpinBox(); maxLimit->setRange(-1000000, 1000000); maxLimit->setValue(node->maxVal());
    connect(maxLimit, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node](double v) { if (!m_updating) { node->setMaxVal(v); notifyNodeChanged("max_val", v); } });
    addBoundTableRow("Max Limit", "max_val", maxLimit);
}

void PropertiesPanel::populateComparatorProperties(NodeBase* node)
{
    QComboBox* opCombo = new QComboBox();
    struct CmpOption { QString type; QString label; };
    QList<CmpOption> options = {
        {"CMP_GT", "> (Greater Than)"},
        {"CMP_LT", "< (Less Than)"},
        {"CMP_GE", ">= (Greater Equal)"},
        {"CMP_LE", "<= (Less Equal)"},
        {"CMP_EQ", "== (Equal)"},
        {"CMP_NE", "!= (Not Equal)"}
    };
    int curIdx = 0;
    QString curType = node->nodeType().toUpper();
    for (int i = 0; i < options.size(); ++i) {
        opCombo->addItem(options[i].label, options[i].type);
        if (curType == options[i].type) curIdx = i;
    }
    opCombo->setCurrentIndex(curIdx);
    connect(opCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, node, opCombo](int idx) {
        if (!m_updating && idx >= 0) {
            QString target = opCombo->itemData(idx).toString();
            node->switchOperation(target);
            notifyNodeChanged("nodeType", target);
            scheduleUpdateProperties();
        }
    });
    addTableRow("Comparison", opCombo);

    QDoubleSpinBox* hysSpin = new QDoubleSpinBox();
    hysSpin->setRange(0, 10000);
    hysSpin->setValue(node->property("hysteresis").toDouble());
    connect(hysSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node](double v) {
        if (!m_updating) { node->setProperty("hysteresis", v); notifyNodeChanged("hysteresis", v); }
    });
    addBoundTableRow("Hysteresis", "hysteresis", hysSpin, [node](const QVariant& v) {
        node->setProperty("hysteresis", v.toDouble());
    });
}

void PropertiesPanel::populateArithmeticProperties(NodeBase* node)
{
    QComboBox* opCombo = new QComboBox();
    struct MathOption { QString type; QString label; };
    QList<MathOption> options = {
        {"ADD", "Add (+)"},
        {"SUBTRACT", "Subtract (-)"},
        {"MULTIPLY", "Multiply (*)"},
        {"DIVIDE", "Divide (/)"},
        {"MIN", "Minimum"},
        {"MAX", "Maximum"}
    };
    int curIdx = 0;
    QString curType = node->nodeType().toUpper();
    for (int i = 0; i < options.size(); ++i) {
        opCombo->addItem(options[i].label, options[i].type);
        if (curType == options[i].type || (curType == "SUB" && options[i].type == "SUBTRACT") || (curType == "MUL" && options[i].type == "MULTIPLY") || (curType == "DIV" && options[i].type == "DIVIDE")) {
            curIdx = i;
        }
    }
    opCombo->setCurrentIndex(curIdx);
    connect(opCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, node, opCombo](int idx) {
        if (!m_updating && idx >= 0) {
            QString target = opCombo->itemData(idx).toString();
            node->switchOperation(target);
            notifyNodeChanged("nodeType", target);
            scheduleUpdateProperties();
        }
    });
    addTableRow("Operation", opCombo);

    QComboBox* dtCombo = new QComboBox();
    dtCombo->addItem("Float (32-bit Floating Point)", static_cast<int>(DataType::Float));
    dtCombo->addItem("Integer (Whole Number)", static_cast<int>(DataType::Integer));
    DataType curDt = node->arithmeticDataType();
    dtCombo->setCurrentIndex(curDt == DataType::Integer ? 1 : 0);
    connect(dtCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, node, dtCombo](int idx) {
        if (!m_updating && idx >= 0) {
            DataType dt = static_cast<DataType>(dtCombo->itemData(idx).toInt());
            node->setArithmeticDataType(dt);
            notifyNodeChanged("dataType", static_cast<int>(dt));
            scheduleUpdateProperties();
        }
    });
    addTableRow("Data Type", dtCombo);
}

void PropertiesPanel::populateLogicGateProperties(NodeBase* node)
{
    QComboBox* opCombo = new QComboBox();
    struct GateOption { QString type; QString label; };
    QList<GateOption> options = {
        {"AND", "AND Gate"},
        {"OR", "OR Gate"},
        {"XOR", "XOR Gate"},
        {"NAND", "NAND Gate"},
        {"NOR", "NOR Gate"}
    };
    int curIdx = 0;
    QString curType = node->nodeType().toUpper();
    for (int i = 0; i < options.size(); ++i) {
        opCombo->addItem(options[i].label, options[i].type);
        if (curType == options[i].type) curIdx = i;
    }
    opCombo->setCurrentIndex(curIdx);
    connect(opCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, node, opCombo](int idx) {
        if (!m_updating && idx >= 0) {
            QString target = opCombo->itemData(idx).toString();
            node->switchOperation(target);
            notifyNodeChanged("nodeType", target);
            scheduleUpdateProperties();
        }
    });
    addTableRow("Operation", opCombo);

    QCheckBox* invOut = new QCheckBox("Invert Result");
    invOut->setChecked(node->property("invertOut").toBool());
    connect(invOut, &QCheckBox::toggled, this, [this, node](bool c) {
        if (!m_updating) { node->setProperty("invertOut", c); notifyNodeChanged("invertOut", c); }
    });
    addBoundTableRow("Invert Output", "invertOut", invOut, [node](const QVariant& v) {
        node->setProperty("invertOut", v.toBool());
    });

    if (node->isBooleanGate()) {
        QSpinBox* inCount = new QSpinBox();
        inCount->setRange(2, 16);
        inCount->setValue(node->gateInputCount());
        connect(inCount, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, node](int val) {
            if (!m_updating) {
                node->setGateInputCount(val);
                notifyNodeChanged("input_count", val);
            }
        });
        addBoundTableRow("Input Count (2..16)", "input_count", inCount, [node](const QVariant& v) {
            node->setGateInputCount(v.toInt());
        });
    }
}

void PropertiesPanel::populateLatchTriggerProperties(NodeBase* node)
{
    QString type = node->nodeType().toUpper();
    if (type == "LATCH" || qobject_cast<LatchNode*>(node)) {
        QComboBox* domCombo = new QComboBox();
        domCombo->addItem("Reset Dominant", "Reset Dominant");
        domCombo->addItem("Set Dominant", "Set Dominant");

        QString curDom = node->property("dominant").toString();
        if (curDom.isEmpty()) {
            if (auto* latch = qobject_cast<LatchNode*>(node)) {
                curDom = latch->dominance();
            } else {
                curDom = "Reset Dominant";
            }
        }

        int idx = domCombo->findText(curDom);
        if (idx >= 0) domCombo->setCurrentIndex(idx);
        else if (curDom.contains("Set", Qt::CaseInsensitive)) domCombo->setCurrentIndex(1);
        else domCombo->setCurrentIndex(0);

        connect(domCombo, &QComboBox::currentTextChanged, this, [this, node](const QString& text) {
            if (!m_updating) {
                if (auto* latch = qobject_cast<LatchNode*>(node)) {
                    latch->setDominance(text);
                } else {
                    node->setProperty("dominant", text);
                    node->update();
                }
                notifyNodeChanged("dominant", text);
            }
        });
        addTableRow("Dominance", domCombo);
    } else if (type == "EVENT_REC_TRIG" || qobject_cast<EventRecTriggerNode*>(node)) {
        auto* trigNode = qobject_cast<EventRecTriggerNode*>(node);
        int curLvl = trigNode ? trigNode->targetLevel() : node->getProperty("target_level", 0).toInt();
        QString curEdge = trigNode ? trigNode->triggerEdge() : node->getProperty("trigger_edge", "rising").toString();

        QComboBox* lvlCombo = new QComboBox();
        lvlCombo->addItem("All Levels (1, 2, 3)", 0);
        lvlCombo->addItem("Level 1 Only", 1);
        lvlCombo->addItem("Level 2 Only", 2);
        lvlCombo->addItem("Level 3 Only", 3);
        int lIdx = lvlCombo->findData(curLvl);
        if (lIdx >= 0) lvlCombo->setCurrentIndex(lIdx);
        else lvlCombo->setCurrentIndex(0);

        connect(lvlCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, node, lvlCombo, trigNode](int idx) {
            if (!m_updating && idx >= 0) {
                int lvl = lvlCombo->itemData(idx).toInt();
                if (trigNode) trigNode->setTargetLevel(lvl);
                else node->setProperty("target_level", lvl);
                node->update();
                notifyNodeChanged("target_level", lvl);
            }
        });
        addTableRow("Target Level", lvlCombo);

        QComboBox* edgeCombo = new QComboBox();
        edgeCombo->addItem("Rising Edge (0 -> 1)", "rising");
        edgeCombo->addItem("Falling Edge (1 -> 0)", "falling");
        edgeCombo->addItem("Both Edges (Any)", "both");
        int eIdx = edgeCombo->findData(curEdge.toLower());
        if (eIdx >= 0) edgeCombo->setCurrentIndex(eIdx);
        else edgeCombo->setCurrentIndex(0);

        connect(edgeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, node, edgeCombo, trigNode](int idx) {
            if (!m_updating && idx >= 0) {
                QString edge = edgeCombo->itemData(idx).toString();
                if (trigNode) trigNode->setTriggerEdge(edge);
                else node->setProperty("trigger_edge", edge);
                node->update();
                notifyNodeChanged("trigger_edge", edge);
            }
        });
        addTableRow("Trigger Edge", edgeCombo);
    } else {
        addTableRow("Trigger / Latch", node->nodeType());
    }
}

void PropertiesPanel::populatePidProperties(PidNode* node)
{
    DspPlotWidget* plot = new DspPlotWidget();
    plot->setPidStepResponse(node->kp(), node->ki(), node->kd(), node->sampleTimeMs() / 1000.0, node->minOutput(), node->maxOutput());

    auto updatePlot = [node, plot]() {
        plot->setPidStepResponse(node->kp(), node->ki(), node->kd(), node->sampleTimeMs() / 1000.0, node->minOutput(), node->maxOutput());
    };

    QDoubleSpinBox* kpSpin = new QDoubleSpinBox(); kpSpin->setRange(-10000, 10000); kpSpin->setValue(node->kp());
    connect(kpSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, updatePlot](double v) {
        if (!m_updating) { node->setKp(v); notifyNodeChanged("kp", v); updatePlot(); }
    });
    addBoundTableRow("Kp (Proportional)", "kp", kpSpin);

    QDoubleSpinBox* kiSpin = new QDoubleSpinBox(); kiSpin->setRange(-10000, 10000); kiSpin->setValue(node->ki());
    connect(kiSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, updatePlot](double v) {
        if (!m_updating) { node->setKi(v); notifyNodeChanged("ki", v); updatePlot(); }
    });
    addBoundTableRow("Ki (Integral)", "ki", kiSpin);

    QDoubleSpinBox* kdSpin = new QDoubleSpinBox(); kdSpin->setRange(-10000, 10000); kdSpin->setValue(node->kd());
    connect(kdSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, updatePlot](double v) {
        if (!m_updating) { node->setKd(v); notifyNodeChanged("kd", v); updatePlot(); }
    });
    addBoundTableRow("Kd (Derivative)", "kd", kdSpin);

    QSpinBox* tsSpin = new QSpinBox(); tsSpin->setRange(1, 10000); tsSpin->setSuffix(" ms"); tsSpin->setValue(node->sampleTimeMs());
    connect(tsSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, node, updatePlot](int v) {
        if (!m_updating) { node->setSampleTimeMs(v); notifyNodeChanged("sample_time_ms", v); updatePlot(); }
    });
    addBoundTableRow("Sample Time", "sample_time_ms", tsSpin);

    QDoubleSpinBox* minOut = new QDoubleSpinBox(); minOut->setRange(-1000000, 1000000); minOut->setValue(node->minOutput());
    connect(minOut, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, updatePlot](double v) {
        if (!m_updating) { node->setMinOutput(v); notifyNodeChanged("min_output", v); updatePlot(); }
    });
    addBoundTableRow("Min Output", "min_output", minOut);

    QDoubleSpinBox* maxOut = new QDoubleSpinBox(); maxOut->setRange(-1000000, 1000000); maxOut->setValue(node->maxOutput());
    connect(maxOut, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, updatePlot](double v) {
        if (!m_updating) { node->setMaxOutput(v); notifyNodeChanged("max_output", v); updatePlot(); }
    });
    addBoundTableRow("Max Output", "max_output", maxOut);

    addPlotTableRow(plot, 140);
}

void PropertiesPanel::populateOvercurrentProperties(OvercurrentNode* node)
{
    DspPlotWidget* plot = new DspPlotWidget();
    auto updatePlot = [node, plot]() {
        plot->setOvercurrentData(node->pickup(), node->timeDial(), node->curveType(),
                                node->paramA(), node->paramB(), node->paramP());
    };

    QDoubleSpinBox* pSpin = new QDoubleSpinBox(); pSpin->setRange(0.01, 10000); pSpin->setSuffix(" A"); pSpin->setValue(node->pickup());
    connect(pSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, updatePlot](double v) {
        if (!m_updating) { node->setPickup(v); notifyNodeChanged("pickup", v); updatePlot(); }
    });
    addBoundTableRow("Pickup Current", "pickup", pSpin, [node, updatePlot](const QVariant& v) {
        node->setPickup(v.toDouble()); updatePlot();
    });

    QDoubleSpinBox* tdSpin = new QDoubleSpinBox(); tdSpin->setRange(0.01, 100); tdSpin->setValue(node->timeDial());
    connect(tdSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, updatePlot](double v) {
        if (!m_updating) { node->setTimeDial(v); notifyNodeChanged("time_dial", v); updatePlot(); }
    });
    addBoundTableRow("Time Dial", "time_dial", tdSpin, [node, updatePlot](const QVariant& v) {
        node->setTimeDial(v.toDouble()); updatePlot();
    });

    QComboBox* cCombo = new QComboBox();
    cCombo->addItems(QStringList()
        << "IEC Standard Inverse"
        << "IEC Very Inverse"
        << "IEC Extremely Inverse"
        << "IEEE Moderately Inverse"
        << "IEEE Very Inverse"
        << "IEEE Extremely Inverse"
        << "IEEE Short-Time Inverse"
        << "IEEE Long-Time Inverse"
        << "Custom");
    int cIdx = cCombo->findText(node->curveType());
    if (cIdx >= 0) cCombo->setCurrentIndex(cIdx);
    else cCombo->setCurrentText(node->curveType());
    connect(cCombo, &QComboBox::currentTextChanged, this, [this, node, updatePlot](const QString& c) {
        if (!m_updating) {
            node->setCurveType(c);
            notifyNodeChanged("curve_type", c);
            updatePlot();
            scheduleUpdateProperties();
        }
    });
    addTableRow("Curve Type", cCombo);

    if (node->curveType().compare("Custom", Qt::CaseInsensitive) == 0) {
        QDoubleSpinBox* aSpin = new QDoubleSpinBox(); aSpin->setRange(0.0001, 1000.0); aSpin->setDecimals(4); aSpin->setValue(node->paramA());
        connect(aSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, updatePlot](double v) {
            if (!m_updating) { node->setParamA(v); notifyNodeChanged("param_a", v); updatePlot(); }
        });
        addBoundTableRow("Curve Coeff A", "param_a", aSpin, [node, updatePlot](const QVariant& v) {
            node->setParamA(v.toDouble()); updatePlot();
        });

        QDoubleSpinBox* bSpin = new QDoubleSpinBox(); bSpin->setRange(0.0, 100.0); bSpin->setDecimals(4); bSpin->setValue(node->paramB());
        connect(bSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, updatePlot](double v) {
            if (!m_updating) { node->setParamB(v); notifyNodeChanged("param_b", v); updatePlot(); }
        });
        addBoundTableRow("Curve Coeff B", "param_b", bSpin, [node, updatePlot](const QVariant& v) {
            node->setParamB(v.toDouble()); updatePlot();
        });

        QDoubleSpinBox* pCoeffSpin = new QDoubleSpinBox(); pCoeffSpin->setRange(0.001, 10.0); pCoeffSpin->setDecimals(4); pCoeffSpin->setValue(node->paramP());
        connect(pCoeffSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, updatePlot](double v) {
            if (!m_updating) { node->setParamP(v); notifyNodeChanged("param_p", v); updatePlot(); }
        });
        addBoundTableRow("Curve Exponent p", "param_p", pCoeffSpin, [node, updatePlot](const QVariant& v) {
            node->setParamP(v.toDouble()); updatePlot();
        });
    }

    QDoubleSpinBox* rstSpin = new QDoubleSpinBox(); rstSpin->setRange(0.0, 600.0); rstSpin->setSuffix(" s"); rstSpin->setValue(node->resetTimeS());
    connect(rstSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node](double v) {
        if (!m_updating) { node->setResetTimeS(v); notifyNodeChanged("reset_time_s", v); }
    });
    addBoundTableRow("Reset Time", "reset_time_s", rstSpin, [node](const QVariant& v) {
        node->setResetTimeS(v.toDouble());
    });

    updatePlot();
    addPlotTableRow(plot, 140);
}

void PropertiesPanel::populateDiff87Properties(Diff87Node* node)
{
    DspPlotWidget* plot = new DspPlotWidget();
    auto updatePlot = [node, plot]() {
        plot->setDiff87Data(node->o87p(), node->slp1(), node->slp2(), node->irs1());
    };

    QSpinBox* inCount = new QSpinBox(); inCount->setRange(2, 30); inCount->setValue(node->inputCount());
    connect(inCount, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, node](int v) {
        if (!m_updating) {
            node->setInputCount(v);
            notifyNodeChanged("input_count", v);
            scheduleUpdateProperties();
        }
    });
    addBoundTableRow("Input Count (2..30)", "input_count", inCount, [node](const QVariant& v) {
        node->setInputCount(v.toInt());
    });

    QDoubleSpinBox* pk = new QDoubleSpinBox(); pk->setRange(0.05, 5.0); pk->setSingleStep(0.05); pk->setValue(node->o87p());
    connect(pk, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, updatePlot](double v) {
        if (!m_updating) { node->setO87p(v); notifyNodeChanged("o87p", v); updatePlot(); }
    });
    addBoundTableRow("Pickup (O87P pu)", "o87p", pk, [node, updatePlot](const QVariant& v) {
        node->setO87p(v.toDouble()); updatePlot();
    });

    QDoubleSpinBox* s1 = new QDoubleSpinBox(); s1->setRange(0.0, 1.0); s1->setSingleStep(0.05); s1->setValue(node->slp1());
    connect(s1, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, updatePlot](double v) {
        if (!m_updating) { node->setSlp1(v); notifyNodeChanged("slp1", v); updatePlot(); }
    });
    addBoundTableRow("Slope 1 (SLP1 pu)", "slp1", s1, [node, updatePlot](const QVariant& v) {
        node->setSlp1(v.toDouble()); updatePlot();
    });

    QDoubleSpinBox* irs = new QDoubleSpinBox(); irs->setRange(0.5, 10.0); irs->setSingleStep(0.1); irs->setValue(node->irs1());
    connect(irs, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, updatePlot](double v) {
        if (!m_updating) { node->setIrs1(v); notifyNodeChanged("irs1", v); updatePlot(); }
    });
    addBoundTableRow("Knee Point (IRS1 pu)", "irs1", irs, [node, updatePlot](const QVariant& v) {
        node->setIrs1(v.toDouble()); updatePlot();
    });

    QDoubleSpinBox* s2 = new QDoubleSpinBox(); s2->setRange(0.0, 1.5); s2->setSingleStep(0.05); s2->setValue(node->slp2());
    connect(s2, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, updatePlot](double v) {
        if (!m_updating) { node->setSlp2(v); notifyNodeChanged("slp2", v); updatePlot(); }
    });
    addBoundTableRow("Slope 2 (SLP2 pu)", "slp2", s2, [node, updatePlot](const QVariant& v) {
        node->setSlp2(v.toDouble()); updatePlot();
    });

    updatePlot();
    addPlotTableRow(plot, 140);
}

void PropertiesPanel::populateDist21Properties(Dist21Node* node)
{
    DspPlotWidget* plot = new DspPlotWidget();
    auto updatePlot = [node, plot]() {
        plot->setDist21Data(node->reach(), node->lineAngle(), node->offset(), node->offsetAngle());
    };

    QDoubleSpinBox* reach = new QDoubleSpinBox(); reach->setRange(0.1, 1000.0); reach->setSuffix(" Ohm"); reach->setValue(node->reach());
    connect(reach, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, updatePlot](double v) {
        if (!m_updating) { node->setReach(v); notifyNodeChanged("reach", v); updatePlot(); }
    });
    addBoundTableRow("Reach (Zone 1)", "reach", reach, [node, updatePlot](const QVariant& v) {
        node->setReach(v.toDouble()); updatePlot();
    });

    QDoubleSpinBox* ang = new QDoubleSpinBox(); ang->setRange(0, 90); ang->setSuffix(" deg"); ang->setValue(node->lineAngle());
    connect(ang, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, updatePlot](double v) {
        if (!m_updating) { node->setLineAngle(v); notifyNodeChanged("line_angle", v); updatePlot(); }
    });
    addBoundTableRow("Line Angle", "line_angle", ang, [node, updatePlot](const QVariant& v) {
        node->setLineAngle(v.toDouble()); updatePlot();
    });

    QDoubleSpinBox* off = new QDoubleSpinBox(); off->setRange(-1000.0, 1000.0); off->setSuffix(" Ohm"); off->setValue(node->offset());
    connect(off, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, updatePlot](double v) {
        if (!m_updating) { node->setOffset(v); notifyNodeChanged("offset", v); updatePlot(); }
    });
    addBoundTableRow("Offset", "offset", off, [node, updatePlot](const QVariant& v) {
        node->setOffset(v.toDouble()); updatePlot();
    });

    QDoubleSpinBox* offAng = new QDoubleSpinBox(); offAng->setRange(0, 90); offAng->setSuffix(" deg"); offAng->setValue(node->offsetAngle());
    connect(offAng, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, updatePlot](double v) {
        if (!m_updating) { node->setOffsetAngle(v); notifyNodeChanged("offset_angle", v); updatePlot(); }
    });
    addBoundTableRow("Offset Angle", "offset_angle", offAng, [node, updatePlot](const QVariant& v) {
        node->setOffsetAngle(v.toDouble()); updatePlot();
    });

    QDoubleSpinBox* vThresh = new QDoubleSpinBox(); vThresh->setRange(0.0, 2.0); vThresh->setSingleStep(0.05); vThresh->setValue(node->prefaultVThreshold());
    connect(vThresh, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node](double v) {
        if (!m_updating) { node->setPrefaultVThreshold(v); notifyNodeChanged("prefault_v_threshold", v); }
    });
    addBoundTableRow("Prefault V Thresh", "prefault_v_threshold", vThresh, [node](const QVariant& v) {
        node->setPrefaultVThreshold(v.toDouble());
    });

    QSpinBox* dly = new QSpinBox(); dly->setRange(0, 10000); dly->setSuffix(" ms"); dly->setValue(node->prefaultDurationMs());
    connect(dly, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, node](int v) {
        if (!m_updating) { node->setPrefaultDurationMs(v); notifyNodeChanged("prefault_duration_ms", v); }
    });
    addBoundTableRow("Prefault Duration", "prefault_duration_ms", dly, [node](const QVariant& v) {
        node->setPrefaultDurationMs(v.toInt());
    });

    updatePlot();
    addPlotTableRow(plot, 140);
}

void PropertiesPanel::populatePhasorProperties(NodeBase* node)
{
    if (auto* ph1 = qobject_cast<Phasor1PNode*>(node)) {
        QSpinBox* spc = new QSpinBox();
        spc->setRange(4, 256);
        spc->setValue(ph1->samplesPerCycle());
        connect(spc, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, ph1](int v) {
            if (!m_updating) {
                ph1->setSamplesPerCycle(v);
                notifyNodeChanged("samples_per_cycle", v);
            }
        });
        addBoundTableRow("Samples Per Cycle", "samples_per_cycle", spc, [ph1](const QVariant& v) {
            ph1->setSamplesPerCycle(v.toInt());
        });

        QCheckBox* ssCheck = new QCheckBox("Self-Referenced");
        ssCheck->setChecked(ph1->selfSync());
        connect(ssCheck, &QCheckBox::toggled, this, [this, ph1](bool b) {
            if (!m_updating) {
                ph1->setSelfSync(b);
                notifyNodeChanged("self_sync", b);
            }
        });
        addBoundTableRow("Self Sync", "self_sync", ssCheck, [ph1](const QVariant& v) {
            ph1->setSelfSync(v.toBool());
        });
    } else if (auto* ph3 = qobject_cast<Phasor3PNode*>(node)) {
        QSpinBox* spc = new QSpinBox();
        spc->setRange(4, 256);
        spc->setValue(ph3->samplesPerCycle());
        connect(spc, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, ph3](int v) {
            if (!m_updating) {
                ph3->setSamplesPerCycle(v);
                notifyNodeChanged("samples_per_cycle", v);
            }
        });
        addBoundTableRow("Samples Per Cycle", "samples_per_cycle", spc, [ph3](const QVariant& v) {
            ph3->setSamplesPerCycle(v.toInt());
        });

        QCheckBox* ssCheck = new QCheckBox("Self-Referenced");
        ssCheck->setChecked(ph3->selfSync());
        connect(ssCheck, &QCheckBox::toggled, this, [this, ph3](bool b) {
            if (!m_updating) {
                ph3->setSelfSync(b);
                notifyNodeChanged("self_sync", b);
            }
        });
        addBoundTableRow("Self Sync", "self_sync", ssCheck, [ph3](const QVariant& v) {
            ph3->setSelfSync(v.toBool());
        });
    }
}

void PropertiesPanel::populateFreqEstProperties(FreqEstNode* node)
{
    QDoubleSpinBox* nom = new QDoubleSpinBox(); nom->setRange(10, 1000); nom->setSuffix(" Hz"); nom->setValue(node->nominalFreqHz());
    connect(nom, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node](double v) { if (!m_updating) { node->setNominalFreqHz(v); notifyNodeChanged("nominal_freq_hz", v); } });
    addBoundTableRow("Nominal Freq", "nominal_freq_hz", nom);

    QDoubleSpinBox* hyst = new QDoubleSpinBox(); hyst->setRange(0.001, 10.0); hyst->setDecimals(3); hyst->setValue(node->hysteresis());
    connect(hyst, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node](double v) { if (!m_updating) { node->setHysteresis(v); notifyNodeChanged("hysteresis", v); } });
    addBoundTableRow("Hysteresis", "hysteresis", hyst);

    QDoubleSpinBox* mn = new QDoubleSpinBox(); mn->setRange(10.0, 200.0); mn->setSuffix(" Hz"); mn->setValue(node->minFreqHz());
    connect(mn, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node](double v) { if (!m_updating) { node->setMinFreqHz(v); notifyNodeChanged("min_freq_hz", v); } });
    addBoundTableRow("Min Freq", "min_freq_hz", mn);

    QDoubleSpinBox* mx = new QDoubleSpinBox(); mx->setRange(10.0, 500.0); mx->setSuffix(" Hz"); mx->setValue(node->maxFreqHz());
    connect(mx, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node](double v) { if (!m_updating) { node->setMaxFreqHz(v); notifyNodeChanged("max_freq_hz", v); } });
    addBoundTableRow("Max Freq", "max_freq_hz", mx);

    QDoubleSpinBox* alpha = new QDoubleSpinBox(); alpha->setRange(0.01, 1.0); alpha->setDecimals(3); alpha->setValue(node->filterAlpha());
    connect(alpha, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node](double v) { if (!m_updating) { node->setFilterAlpha(v); notifyNodeChanged("filter_alpha", v); } });
    addBoundTableRow("Filter Alpha", "filter_alpha", alpha);
}

void PropertiesPanel::populatePhaseCompProperties(PhaseCompNode* node)
{
    QSpinBox* compSpin = new QSpinBox();
    compSpin->setRange(1, 12);
    compSpin->setValue(node->compensation());
    connect(compSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, node](int v) {
        if (!m_updating) {
            node->setCompensation(v);
            notifyNodeChanged("compensation", v);
        }
    });
    addBoundTableRow("Compensation (1..12)", "compensation", compSpin, [node](const QVariant& v) {
        node->setCompensation(v.toInt());
    });
}

void PropertiesPanel::populateI2CProperties(I2CNode* node)
{
    int numI2c = m_boardProfile.features().i2cDevices;
    if (numI2c <= 0) numI2c = 4;
    QStringList i2cItems;
    for (int i = 0; i < numI2c; ++i) {
        i2cItems << QString("i2c_%1").arg(i);
    }
    QComboBox* busCombo = new QComboBox();
    busCombo->addItems(i2cItems);
    int currentBus = node->property("bus").toInt();
    busCombo->setCurrentIndex(currentBus >= 0 && currentBus < i2cItems.size() ? currentBus : 0);
    connect(busCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, node](int i) { if (!m_updating) { node->setProperty("bus", i); notifyNodeChanged("bus", i); } });
    addTableRow("I2C Device", busCombo);

    QLineEdit* devEdit = new QLineEdit(node->devAddr());
    connect(devEdit, &QLineEdit::textChanged, this, [this, node](const QString& t) { if (!m_updating) { node->setDevAddr(t); notifyNodeChanged("devAddr", t); } });
    addTableRow("Device Addr", devEdit);

    QSpinBox* regSpin = new QSpinBox(); regSpin->setRange(0, 255); regSpin->setValue(node->reg());
    connect(regSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, node](int v) { if (!m_updating) { node->setReg(v); notifyNodeChanged("reg", v); } });
    addBoundTableRow("Register Offset", "reg", regSpin, [node](const QVariant& v) {
        node->setReg(v.toInt());
    });

    QComboBox* spdCombo = new QComboBox(); spdCombo->addItems(QStringList() << "100 kHz (Standard)" << "400 kHz (Fast)" << "1 MHz (Fast+)");
    spdCombo->setCurrentText(node->speed());
    connect(spdCombo, &QComboBox::currentTextChanged, this, [this, node](const QString& s) { if (!m_updating) { node->setSpeed(s); notifyNodeChanged("speed", s); } });
    addTableRow("Bus Speed", spdCombo);

    QSpinBox* pollSpin = new QSpinBox(); pollSpin->setRange(1, 10000); pollSpin->setSuffix(" ms"); pollSpin->setValue(node->pollRateMs());
    connect(pollSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, node](int v) { if (!m_updating) { node->setPollRateMs(v); notifyNodeChanged("pollRateMs", v); } });
    addBoundTableRow("Poll Rate", "pollRateMs", pollSpin, [node](const QVariant& v) {
        node->setPollRateMs(v.toInt());
    });
}

void PropertiesPanel::populateSpiProperties(SpiNode* node)
{
    int numSpi = m_boardProfile.features().spiDevices;
    if (numSpi <= 0) numSpi = 4;
    QStringList spiItems;
    for (int i = 0; i < numSpi; ++i) {
        spiItems << QString("spi_%1").arg(i);
    }
    QComboBox* busCombo = new QComboBox();
    busCombo->addItems(spiItems);
    int currentBus = node->property("bus").toInt();
    busCombo->setCurrentIndex(currentBus >= 0 && currentBus < spiItems.size() ? currentBus : 0);
    connect(busCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, node](int i) { if (!m_updating) { node->setProperty("bus", i); notifyNodeChanged("bus", i); } });
    addTableRow("SPI Device", busCombo);

    QSpinBox* csSpin = new QSpinBox(); csSpin->setRange(0, 64); csSpin->setValue(node->csPin());
    connect(csSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, node](int v) { if (!m_updating) { node->setCsPin(v); notifyNodeChanged("csPin", v); } });
    addBoundTableRow("CS GPIO Pin", "csPin", csSpin, [node](const QVariant& v) {
        node->setCsPin(v.toInt());
    });

    QComboBox* spdCombo = new QComboBox(); spdCombo->addItems(QStringList() << "1 MHz" << "4 MHz" << "8 MHz" << "16 MHz" << "25 MHz");
    spdCombo->setCurrentText(node->speed());
    connect(spdCombo, &QComboBox::currentTextChanged, this, [this, node](const QString& s) { if (!m_updating) { node->setSpeed(s); notifyNodeChanged("speed", s); } });
    addTableRow("Clock Speed", spdCombo);

    QComboBox* modeCombo = new QComboBox(); modeCombo->addItems(QStringList() << "Mode 0 (CPOL=0, CPHA=0)" << "Mode 1 (CPOL=0, CPHA=1)" << "Mode 2 (CPOL=1, CPHA=0)" << "Mode 3 (CPOL=1, CPHA=1)");
    modeCombo->setCurrentIndex(node->mode());
    connect(modeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, node](int i) { if (!m_updating) { node->setMode(i); notifyNodeChanged("mode", i); } });
    addTableRow("SPI Mode", modeCombo);

    QSpinBox* pollSpin = new QSpinBox(); pollSpin->setRange(1, 10000); pollSpin->setSuffix(" ms"); pollSpin->setValue(node->pollRateMs());
    connect(pollSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, node](int v) { if (!m_updating) { node->setPollRateMs(v); notifyNodeChanged("pollRateMs", v); } });
    addBoundTableRow("Poll Rate", "pollRateMs", pollSpin, [node](const QVariant& v) {
        node->setPollRateMs(v.toInt());
    });
}

void PropertiesPanel::populateVariableProperties(NodeBase* node)
{
    QLineEdit* varEdit = new QLineEdit(node->property("variableName").toString());
    connect(varEdit, &QLineEdit::textChanged, this, [this, node](const QString& t) { if (!m_updating) { node->setProperty("variableName", t); notifyNodeChanged("variableName", t); } });
    addTableRow("Variable Name", varEdit);

    QComboBox* typeCombo = new QComboBox(); typeCombo->addItems(QStringList() << "Boolean" << "Integer" << "Float" << "Double");
    typeCombo->setCurrentText(node->property("dataType").toString());
    connect(typeCombo, &QComboBox::currentTextChanged, this, [this, node](const QString& t) { if (!m_updating) { node->setProperty("dataType", t); notifyNodeChanged("dataType", t); } });
    addTableRow("Data Type", typeCombo);

    QLineEdit* valEdit = new QLineEdit(node->property("initialValue").toString());
    connect(valEdit, &QLineEdit::textChanged, this, [this, node](const QString& t) { if (!m_updating) { node->setProperty("initialValue", t); notifyNodeChanged("initialValue", t); } });
    addBoundTableRow("Initial Value", "initialValue", valEdit, [node](const QVariant& v) {
        node->setProperty("initialValue", v);
    });

    QCheckBox* retCheck = new QCheckBox("Retentive");
    retCheck->setChecked(node->property("retentive").toBool());
    connect(retCheck, &QCheckBox::toggled, this, [this, node](bool c) { if (!m_updating) { node->setProperty("retentive", c); notifyNodeChanged("retentive", c); } });
    addBoundTableRow("Retentive", "retentive", retCheck, [node](const QVariant& v) {
        node->setProperty("retentive", v.toBool());
    });
}

void PropertiesPanel::populateModuleProperties(ModuleNode* node)
{
    if (!node) return;

    QLineEdit* aliasEdit = new QLineEdit(node->alias());
    aliasEdit->setPlaceholderText("e.g. L1, FEEDER2, PH_A");
    connect(aliasEdit, &QLineEdit::textChanged, this, [this, node](const QString& text) {
        if (!m_updating && node) {
            node->setAlias(text);
            notifyNodeChanged("alias", text);
        }
    });
    addTableRow("Alias", aliasEdit);

    // Dimensions (Width and Height)
    QSizeF minSize = node->minimumSize();
    qreal curWidth = node->boundingRect().width();
    qreal curHeight = node->boundingRect().height();

    QDoubleSpinBox* wSpin = new QDoubleSpinBox();
    wSpin->setRange(minSize.width(), 5000.0);
    wSpin->setSingleStep(20.0);
    wSpin->setDecimals(0);
    wSpin->setSuffix(" px");
    wSpin->setValue(curWidth);
    connect(wSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node](double v) {
        if (!m_updating && node) {
            node->setCustomSize(v, node->boundingRect().height());
            notifyNodeChanged("width", v);
        }
    });
    addTableRow("Width", wSpin);

    QDoubleSpinBox* hSpin = new QDoubleSpinBox();
    hSpin->setRange(minSize.height(), 5000.0);
    hSpin->setSingleStep(20.0);
    hSpin->setDecimals(0);
    hSpin->setSuffix(" px");
    hSpin->setValue(curHeight);
    connect(hSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node](double v) {
        if (!m_updating && node) {
            node->setCustomSize(node->boundingRect().width(), v);
            notifyNodeChanged("height", v);
        }
    });
    addTableRow("Height", hSpin);

    QPushButton* resetBtn = new QPushButton("Reset to Minimum Size");
    connect(resetBtn, &QPushButton::clicked, this, [this, node]() {
        if (!m_updating && node) {
            node->resetToMinimumSize();
            notifyNodeChanged("width", node->boundingRect().width());
            notifyNodeChanged("height", node->boundingRect().height());
            scheduleUpdateProperties();
        }
    });
    addTableRow("Dimensions", resetBtn);

    ModuleDefinition* def = node->definition();
    if (!def) return;

    QList<VariableDefinition*> params = def->parameters();
    if (params.isEmpty()) {
        addTableRow("Parameters", "None");
    } else {
        for (VariableDefinition* param : params) {
            if (!param) continue;
            QString pName = param->name();
            DataType dt = param->dataType();
            QString typeStr = dataTypeToString(dt);

            // Literal value: use instance override if present, else default value
            QVariant litVal = node->instanceOverrides().contains(pName)
                ? node->instanceOverrides().value(pName)
                : param->defaultValue();

            QString tip = QString("Parameter: %1\nType: %2\nDefault: %3").arg(pName, typeStr, param->defaultValue().toString());
            if (!param->description().isEmpty()) {
                tip += QString("\nDescription: %1").arg(param->description());
            }

            auto onLiteralChanged = [this, node, pName](const QVariant& v) {
                if (!m_updating) {
                    node->setParameterOverride(pName, v);
                    node->setProperty(pName.toUtf8().constData(), v);
                    notifyNodeChanged(pName, v);
                }
            };

            if (dt == DataType::Boolean) {
                QCheckBox* chk = new QCheckBox();
                chk->setChecked(litVal.toBool());
                chk->setToolTip(tip);
                connect(chk, &QCheckBox::toggled, this, [this, node, pName](bool checked) {
                    if (!m_updating) {
                        node->setParameterOverride(pName, checked);
                        node->setProperty(pName.toUtf8().constData(), checked);
                        notifyNodeChanged(pName, checked);
                    }
                });
                addBoundTableRow(pName, pName, chk, onLiteralChanged);
            } else if (dt == DataType::Integer) {
                QSpinBox* sb = new QSpinBox();
                sb->setRange(-1000000000, 1000000000);
                sb->setValue(litVal.toInt());
                sb->setToolTip(tip);
                connect(sb, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, node, pName](int val) {
                    if (!m_updating) {
                        node->setParameterOverride(pName, val);
                        node->setProperty(pName.toUtf8().constData(), val);
                        notifyNodeChanged(pName, val);
                    }
                });
                addBoundTableRow(pName, pName, sb, onLiteralChanged);
            } else if (dt == DataType::Float) {
                QDoubleSpinBox* dsb = new QDoubleSpinBox();
                dsb->setRange(-1e12, 1e12);
                dsb->setDecimals(4);
                dsb->setValue(litVal.toDouble());
                dsb->setToolTip(tip);
                connect(dsb, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, pName](double val) {
                    if (!m_updating) {
                        node->setParameterOverride(pName, val);
                        node->setProperty(pName.toUtf8().constData(), val);
                        notifyNodeChanged(pName, val);
                    }
                });
                addBoundTableRow(pName, pName, dsb, onLiteralChanged);
            } else {
                QLineEdit* le = new QLineEdit(litVal.toString());
                le->setToolTip(tip);
                connect(le, &QLineEdit::textChanged, this, [this, node, pName](const QString& text) {
                    if (!m_updating) {
                        node->setParameterOverride(pName, text);
                        node->setProperty(pName.toUtf8().constData(), text);
                        notifyNodeChanged(pName, text);
                    }
                });
                addBoundTableRow(pName, pName, le, onLiteralChanged);
            }
        }
    }
}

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
        typeCombo->addItems({"Lowpass", "Highpass", "Bandpass", "Notch", "Custom"});
        typeCombo->setCurrentText(biq->filterType());
        connect(typeCombo, &QComboBox::currentTextChanged, this, [this, biq](const QString& text) {
            if (!m_updating) { biq->setFilterType(text); notifyNodeChanged("filter_type", text); }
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
            connect(spin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, biq, prop, setter, updatePlot](double v) {
                if (!m_updating) { (biq->*setter)(v); notifyNodeChanged(prop, v); updatePlot(); }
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
        typeCombo->addItems({"Lowpass", "Highpass", "Bandpass", "Bandstop", "Moving Average", "Custom"});
        typeCombo->setCurrentText(fir->filterType());
        connect(typeCombo, &QComboBox::currentTextChanged, this, [this, fir, updatePlot](const QString& text) {
            if (!m_updating) { fir->setFilterType(text); notifyNodeChanged("filter_type", text); updatePlot(); }
        });
        addTableRow("Filter Type", typeCombo);

        QComboBox* winCombo = new QComboBox();
        winCombo->addItems({"Hamming", "Hann", "Blackman", "Rectangular"});
        winCombo->setCurrentText(fir->windowType());
        connect(winCombo, &QComboBox::currentTextChanged, this, [this, fir, updatePlot](const QString& text) {
            if (!m_updating) { fir->setWindowType(text); notifyNodeChanged("window_type", text); updatePlot(); }
        });
        addTableRow("Window Function", winCombo);

        QSpinBox* tapsSpin = new QSpinBox();
        tapsSpin->setRange(2, 128);
        tapsSpin->setValue(fir->taps());
        connect(tapsSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, fir, updatePlot](int v) {
            if (!m_updating) { fir->setTaps(v); notifyNodeChanged("taps", v); updatePlot(); }
        });
        addBoundTableRow("Taps Count", "taps", tapsSpin);

        QDoubleSpinBox* cut1Spin = new QDoubleSpinBox();
        cut1Spin->setRange(0.1, m_scanRateHz / 2.0);
        cut1Spin->setSuffix(" Hz");
        cut1Spin->setValue(fir->cutoffHz());
        connect(cut1Spin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, fir, updatePlot](double v) {
            if (!m_updating) { fir->setCutoffHz(v); notifyNodeChanged("cutoff_hz", v); updatePlot(); }
        });
        addBoundTableRow("Cutoff Freq (fc)", "cutoff_hz", cut1Spin);

        QDoubleSpinBox* cut2Spin = new QDoubleSpinBox();
        cut2Spin->setRange(0.1, m_scanRateHz / 2.0);
        cut2Spin->setSuffix(" Hz");
        cut2Spin->setValue(fir->cutoff2Hz());
        connect(cut2Spin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, fir, updatePlot](double v) {
            if (!m_updating) { fir->setCutoff2Hz(v); notifyNodeChanged("cutoff2_hz", v); updatePlot(); }
        });
        addBoundTableRow("Secondary Freq (fc2)", "cutoff2_hz", cut2Spin);

        QLineEdit* coeffEdit = new QLineEdit(fir->coefficients());
        coeffEdit->setPlaceholderText("h[0], h[1], ...");
        connect(coeffEdit, &QLineEdit::textChanged, this, [this, fir, updatePlot](const QString& t) {
            if (!m_updating) { fir->setCoefficients(t); notifyNodeChanged("coefficients", t); updatePlot(); }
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
        connect(synthBtn, &QPushButton::clicked, this, [this, fir, coeffEdit, updatePlot]() {
            fir->designFilter(m_scanRateHz);
            coeffEdit->setText(fir->coefficients());
            notifyNodeChanged("coefficients", fir->coefficients());
            updatePlot();
        });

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

    } else if (auto* rate = qobject_cast<RateLimiterNode*>(node)) {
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

void PropertiesPanel::populateCustomNodeProperties(CustomNode* node)
{
    if (!node) return;
    const CustomNodeDefinition& def = node->definition();

    if (!def.category.isEmpty()) {
        addTableRow("Category", def.category);
    }
    if (!def.bspFunction.isEmpty()) {
        addTableRow("BSP Function", QString("%1 (0x%2)").arg(def.bspFunction).arg(def.functionId, 2, 16, QChar('0')));
    }
    if (!def.targetHardware.isEmpty()) {
        addTableRow("Target HW", def.targetHardware);
    }

    for (const auto& prop : def.properties) {
        QString label = prop.label.isEmpty() ? prop.key : prop.label;
        QString key = prop.key;
        QString type = prop.type.toLower();

        if (type == "bool" || type == "boolean") {
            QCheckBox* chk = new QCheckBox();
            chk->setChecked(node->customProperty(key).toBool());
            connect(chk, &QCheckBox::toggled, this, [this, node, key](bool checked) {
                if (!m_updating) {
                    node->setCustomProperty(key, checked);
                    notifyNodeChanged(key, checked);
                }
            });
            addBoundTableRow(label, key, chk, [node, key](const QVariant& v) {
                node->setCustomProperty(key, v.toBool());
            });
        } else if (type == "int" || type == "integer") {
            QSpinBox* sb = new QSpinBox();
            int minV = static_cast<int>(prop.minVal);
            int maxV = static_cast<int>(prop.maxVal);
            sb->setRange(minV, maxV);
            if (!prop.unit.isEmpty()) {
                sb->setSuffix(" " + prop.unit);
            }
            sb->setValue(node->customProperty(key).toInt());
            connect(sb, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, node, key](int val) {
                if (!m_updating) {
                    node->setCustomProperty(key, val);
                    notifyNodeChanged(key, val);
                }
            });
            addBoundTableRow(label, key, sb);
        } else if (type == "float" || type == "double") {
            QDoubleSpinBox* dsb = new QDoubleSpinBox();
            double minV = prop.minVal;
            double maxV = prop.maxVal;
            dsb->setRange(minV, maxV);
            dsb->setDecimals(3);
            if (!prop.unit.isEmpty()) {
                dsb->setSuffix(" " + prop.unit);
            }
            dsb->setValue(node->customProperty(key).toDouble());
            connect(dsb, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, node, key](double val) {
                if (!m_updating) {
                    node->setCustomProperty(key, val);
                    notifyNodeChanged(key, val);
                }
            });
            addBoundTableRow(label, key, dsb);
        } else if (type == "enum" && !prop.enumOptions.isEmpty()) {
            QComboBox* cb = new QComboBox();
            for (const QString& opt : prop.enumOptions) {
                cb->addItem(opt);
            }
            cb->setCurrentText(node->customProperty(key).toString());
            connect(cb, &QComboBox::currentTextChanged, this, [this, node, key](const QString& text) {
                if (!m_updating) {
                    node->setCustomProperty(key, text);
                    notifyNodeChanged(key, text);
                }
            });
            addTableRow(label, cb);
        } else {
            QLineEdit* le = new QLineEdit(node->customProperty(key).toString());
            connect(le, &QLineEdit::textChanged, this, [this, node, key](const QString& text) {
                if (!m_updating) {
                    node->setCustomProperty(key, text);
                    notifyNodeChanged(key, text);
                }
            });
            addBoundTableRow(label, key, le);
        }
    }
}

void PropertiesPanel::populateCodeBlockProperties(CodeBlockNode* node)
{
    const auto& theme = ThemeManager::instance()->currentTheme();
    auto* editBtn = new QPushButton(tr("Open Code Block Editor..."), this);
    editBtn->setStyleSheet(QString(
        "background-color: %1; color: #ffffff; font-weight: bold; padding: 5px 12px; border-radius: 3px; font-size: 11px; border: none;"
    ).arg(theme.primaryAccent.name()));
    connect(editBtn, &QPushButton::clicked, this, [node, this]() {
        node->openCodeBlockEditor();
        updateProperties();
    });
    addTableRow(tr("Code Editor"), editBtn);

    QVariantList ins = node->inputsList();
    QStringList inSummary;
    for (const auto& item : ins) {
        QVariantMap m = item.toMap();
        inSummary << QString("%1 (%2)").arg(m.value("name").toString(), m.value("type").toString());
    }
    addTableRow(tr("Declared Inputs"), inSummary.isEmpty() ? tr("(none)") : inSummary.join(", "));

    QVariantList outs = node->outputsList();
    QStringList outSummary;
    for (const auto& item : outs) {
        QVariantMap m = item.toMap();
        outSummary << QString("%1 (%2)").arg(m.value("name").toString(), m.value("type").toString());
    }
    addTableRow(tr("Declared Outputs"), outSummary.isEmpty() ? tr("(none)") : outSummary.join(", "));

    QString codeText = node->code().trimmed();
    QStringList lines = codeText.split('\n');
    QStringList previewLines;
    for (const QString& line : lines) {
        QString trimmed = line.trimmed();
        if (!trimmed.isEmpty() && !trimmed.startsWith("//")) {
            previewLines << trimmed;
            if (previewLines.size() >= 3) break;
        }
    }
    if (previewLines.isEmpty() && !lines.isEmpty()) {
        previewLines << lines.first().trimmed();
    }
    addTableRow(tr("Code Snippet"), previewLines.join("; "));

    // In-scope variables summary
    if (VariableManager::instance()) {
        QString circ;
        QString mod;
        if (node->graph()) {
            circ = node->graph()->name();
        }
        if (circ.isEmpty()) circ = VariableManager::instance()->activeCircuit();
        mod = VariableManager::instance()->activeModule();
        QList<VariableDefinition*> vars = VariableManager::instance()->getVisibleVariables(circ, mod);
        QStringList varNames;
        for (VariableDefinition* vd : vars) {
            if (vd && !vd->name().isEmpty()) {
                varNames << vd->name();
            }
        }
        QString varSummary = varNames.isEmpty() ? tr("(none)") :
            QString("%1 in scope (%2)").arg(varNames.size()).arg(varNames.join(", "));
        addTableRow(tr("In-Scope Variables"), varSummary);
    }
}

void PropertiesPanel::populateGenericProperties()
{
    if (!m_currentNode) return;

    auto* cnode = qobject_cast<CustomNode*>(m_currentNode);

    QVariantMap props = m_currentNode->properties();
    for (auto it = props.begin(); it != props.end(); ++it) {
        QString key = it.key();
        if (key == "title" || key == "nodeId" || key == "nodeType" ||
            key == "address" || key == "alias" || key == "debounceMs" ||
            key == "mode" || key == "outputType" || key == "channel" ||
            key == "safe_state" || key == "raw_min" || key == "raw_max" ||
            key == "rawMin" || key == "rawMax" || key == "scaleMin" || key == "scaleMax" ||
            key == "scale_min" || key == "scale_max" || key == "units" ||
            key == "clamp" || key == "inverted" || key == "initial_value" ||
            key == "initialValue" || key == "register_mode" || key == "registerMode" ||
            key == "retentive" || key == "tag_name" || key == "tagName" ||
            key == "data_type" || key == "tagDataType" || key == "dataType" || key == "value") {
            continue;
        }

        if (cnode) {
            bool isCustomProp = false;
            for (const auto& cp : cnode->definition().properties) {
                if (cp.key == key) {
                    isCustomProp = true;
                    break;
                }
            }
            if (isCustomProp) continue;
        }

        // Check if key is already an item in column 0
        bool exists = false;
        for (int r = 0; r < m_propertiesTable->rowCount(); ++r) {
            if (m_propertiesTable->item(r, 0) && m_propertiesTable->item(r, 0)->text().compare(key, Qt::CaseInsensitive) == 0) {
                exists = true;
                break;
            }
        }
        if (exists) continue;

        QLineEdit* valEdit = new QLineEdit(m_currentNode->getRawProperty(key).toString());
        connect(valEdit, &QLineEdit::textChanged, this, [this, key](const QString& text) {
            if (!m_updating && m_currentNode) {
                m_currentNode->setProperty(key.toUtf8().constData(), text);
                notifyNodeChanged(key, text);
            }
        });
        addBoundTableRow(key, key, valEdit);
        m_propertyRows[key] = m_propertiesTable->rowCount() - 1;
    }
}

void PropertiesPanel::populatePinSummary()
{
    if (!m_currentNode) return;

    // Inputs summary
    QStringList inPins;
    for (NodePin* p : m_currentNode->inputPins()) {
        inPins.append(QString("%1 [%2]").arg(p->name(), dataTypeToString(p->dataType())));
    }
    addTableRow("Input Pins", inPins.isEmpty() ? "None" : inPins.join(", "));

    // Outputs summary
    QStringList outPins;
    for (NodePin* p : m_currentNode->outputPins()) {
        outPins.append(QString("%1 [%2]").arg(p->name(), dataTypeToString(p->dataType())));
    }
    addTableRow("Output Pins", outPins.isEmpty() ? "None" : outPins.join(", "));
}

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
