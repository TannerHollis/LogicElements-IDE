#include "stdafx.h"
#include "CodeBlockEditorDialog.h"
#include "CodeBlockTextEdit.h"
#include "../styles/ThemeManager.h"
#include "../variables/VariableManager.h"
#include "../variables/VariableDefinition.h"
#include "../panels/ElementDocDialog.h"
#include "le_compiler.h"
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QSplitter>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QGroupBox>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonDocument>


CodeBlockEditorDialog::CodeBlockEditorDialog(const QString& code,
                                             const QVariantList& inputs,
                                             const QVariantList& outputs,
                                             QWidget* parent,
                                             const QString& activeCircuit,
                                             const QString& activeModule,
                                             const QString& blockTitle)
    : QDialog(parent)
    , m_blockTitle(blockTitle)
    , m_activeCircuit(activeCircuit)
    , m_activeModule(activeModule)
{
    QString displayTitle = m_blockTitle.trimmed().isEmpty() ? tr("HDL BLOCK") : m_blockTitle.trimmed();
    setWindowTitle(tr("HDL Block Editor - %1").arg(displayTitle));
    resize(1020, 680);
    setupUI();
    populateIo(inputs, outputs);
    populateVariables();
    m_codeEditor->setPlainText(code);
}

QString CodeBlockEditorDialog::blockTitle() const
{
    if (m_titleEdit) {
        QString t = m_titleEdit->text().trimmed();
        return t.isEmpty() ? tr("HDL BLOCK") : t;
    }
    return m_blockTitle.trimmed().isEmpty() ? tr("HDL BLOCK") : m_blockTitle.trimmed();
}

void CodeBlockEditorDialog::setBlockTitle(const QString& title)
{
    m_blockTitle = title;
    if (m_titleEdit) {
        m_titleEdit->setText(title);
    }
    QString display = title.trimmed().isEmpty() ? tr("HDL BLOCK") : title.trimmed();
    setWindowTitle(tr("HDL Block Editor - %1").arg(display));
}

void CodeBlockEditorDialog::setActiveScope(const QString& activeCircuit, const QString& activeModule)
{
    m_activeCircuit = activeCircuit;
    m_activeModule = activeModule;
    populateVariables();
}

void CodeBlockEditorDialog::setupUI()
{
    const ThemeColors& t = ThemeManager::instance()->currentTheme();
    setStyleSheet(QString(
        "QDialog { background-color: %1; color: %2; }"
        "QTabWidget::pane { border: 1px solid %3; background-color: %4; top: -1px; }"
        "QTabBar::tab { background-color: %5; color: %6; padding: 7px 18px; margin-right: 2px; border: 1px solid %3; border-bottom: none; border-top-left-radius: 3px; border-top-right-radius: 3px; font-weight: bold; font-size: 11px; }"
        "QTabBar::tab:selected { background-color: %4; color: %2; border-top: 2px solid %7; }"
        "QTabBar::tab:hover:!selected { background-color: %5; color: %2; }"
        "QGroupBox { font-weight: bold; border: 1px solid %3; border-radius: 4px; margin-top: 10px; padding-top: 14px; color: %2; font-size: 11px; }"
        "QGroupBox::title { subcontrol-origin: margin; subcontrol-position: top left; left: 8px; padding: 0 4px; }"
        "QLabel { color: %2; font-size: 12px; }"
        "QLineEdit { background-color: %4; color: %2; border: 1px solid %3; border-radius: 3px; padding: 4px 8px; font-size: 12px; }"
        "QLineEdit:focus { border: 1px solid %7; }"
        "QTableWidget { background-color: %4; color: %2; border: 1px solid %3; gridline-color: %3; selection-background-color: %7; selection-color: #FFFFFF; font-size: 11px; }"
        "QHeaderView::section { background-color: %5; color: %6; border: 1px solid %3; padding: 4px 6px; font-weight: bold; font-size: 11px; }"
        "QComboBox { background-color: %5; color: %2; border: 1px solid %3; border-radius: 3px; padding: 3px 8px; font-size: 11px; }"
        "QPushButton { background-color: %5; color: %2; border: 1px solid %3; border-radius: 3px; padding: 5px 14px; font-size: 12px; }"
        "QPushButton:hover { border-color: %7; }"
        "QPushButton:pressed { background-color: %7; color: #FFFFFF; }"
        "QDialogButtonBox QPushButton { min-width: 80px; }"
    ).arg(t.windowBg.name(), t.textPrimary.name(), t.borderColor.name(),
          t.surfaceBg.name(), t.surfaceVariantBg.name(), t.textSecondary.name(), t.primaryAccent.name()));

    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(12, 12, 12, 12);
    mainLayout->setSpacing(10);

    // -------------------------------------------------------------------------
    // Top Bar: Block Title Field
    // -------------------------------------------------------------------------
    auto* titleLayout = new QHBoxLayout();
    titleLayout->setContentsMargins(0, 0, 0, 0);
    titleLayout->setSpacing(8);

    auto* titleLabel = new QLabel(tr("Block Title:"), this);
    titleLabel->setStyleSheet(QString("font-weight: bold; color: %1; font-size: 12px;").arg(t.textPrimary.name()));
    titleLayout->addWidget(titleLabel);

    m_titleEdit = new QLineEdit(this);
    m_titleEdit->setPlaceholderText(tr("HDL BLOCK"));
    m_titleEdit->setText(m_blockTitle.trimmed().isEmpty() ? tr("HDL BLOCK") : m_blockTitle.trimmed());
    connect(m_titleEdit, &QLineEdit::textChanged, this, [this](const QString& text) {
        QString display = text.trimmed().isEmpty() ? tr("HDL BLOCK") : text.trimmed();
        setWindowTitle(tr("HDL Block Editor - %1").arg(display));
    });
    titleLayout->addWidget(m_titleEdit, 1);

    mainLayout->addLayout(titleLayout);

    auto* splitter = new QSplitter(Qt::Horizontal, this);
    splitter->setChildrenCollapsible(false);

    // -------------------------------------------------------------------------
    // Left Pane: TabWidget with [I/O Ports] and [Scoped Variables]
    // -------------------------------------------------------------------------
    m_leftTabs = new QTabWidget(this);
    m_leftTabs->setMinimumWidth(320);

    // Tab 1: I/O Ports
    auto* ioWidget = new QWidget(m_leftTabs);
    auto* ioLayout = new QVBoxLayout(ioWidget);
    ioLayout->setContentsMargins(8, 8, 8, 8);
    ioLayout->setSpacing(10);

    // Inputs Group
    auto* inGroup = new QGroupBox(tr("Inputs"), ioWidget);
    auto* inLayout = new QVBoxLayout(inGroup);
    m_inputsTable = new QTableWidget(0, 2, inGroup);
    m_inputsTable->setHorizontalHeaderLabels({tr("Pin Name"), tr("Data Type")});
    m_inputsTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_inputsTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_inputsTable->verticalHeader()->setVisible(false);
    inLayout->addWidget(m_inputsTable);

    auto* inBtnLayout = new QHBoxLayout();
    auto* addInBtn = new QPushButton(tr("+ Add Input"), inGroup);
    auto* remInBtn = new QPushButton(tr("- Remove"), inGroup);
    connect(addInBtn, &QPushButton::clicked, this, &CodeBlockEditorDialog::onAddInput);
    connect(remInBtn, &QPushButton::clicked, this, &CodeBlockEditorDialog::onRemoveInput);
    inBtnLayout->addWidget(addInBtn);
    inBtnLayout->addWidget(remInBtn);
    inLayout->addLayout(inBtnLayout);
    ioLayout->addWidget(inGroup);

    // Outputs Group
    auto* outGroup = new QGroupBox(tr("Outputs"), ioWidget);
    auto* outLayout = new QVBoxLayout(outGroup);
    m_outputsTable = new QTableWidget(0, 2, outGroup);
    m_outputsTable->setHorizontalHeaderLabels({tr("Pin Name"), tr("Data Type")});
    m_outputsTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_outputsTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_outputsTable->verticalHeader()->setVisible(false);
    outLayout->addWidget(m_outputsTable);

    auto* outBtnLayout = new QHBoxLayout();
    auto* addOutBtn = new QPushButton(tr("+ Add Output"), outGroup);
    auto* remOutBtn = new QPushButton(tr("- Remove"), outGroup);
    connect(addOutBtn, &QPushButton::clicked, this, &CodeBlockEditorDialog::onAddOutput);
    connect(remOutBtn, &QPushButton::clicked, this, &CodeBlockEditorDialog::onRemoveOutput);
    outBtnLayout->addWidget(addOutBtn);
    outBtnLayout->addWidget(remOutBtn);
    outLayout->addLayout(outBtnLayout);
    ioLayout->addWidget(outGroup);

    m_leftTabs->addTab(ioWidget, tr("I/O Ports"));

    // Tab 2: Scoped Variables
    auto* varWidget = new QWidget(m_leftTabs);
    auto* varLayout = new QVBoxLayout(varWidget);
    varLayout->setContentsMargins(8, 8, 8, 8);
    varLayout->setSpacing(8);

    m_varInfoLabel = new QLabel(
        tr("In-scope variables available as compile-time constants:"), varWidget);
    m_varInfoLabel->setWordWrap(true);
    m_varInfoLabel->setStyleSheet(QString("color: %1; font-size: 11px;").arg(t.textSecondary.name()));
    varLayout->addWidget(m_varInfoLabel);

    m_varSearchEdit = new QLineEdit(varWidget);
    m_varSearchEdit->setPlaceholderText(tr("Filter variables..."));
    m_varSearchEdit->setClearButtonEnabled(true);
    connect(m_varSearchEdit, &QLineEdit::textChanged, this, &CodeBlockEditorDialog::onVariableSearchFilter);
    varLayout->addWidget(m_varSearchEdit);

    m_variablesTable = new QTableWidget(0, 4, varWidget);
    m_variablesTable->setHorizontalHeaderLabels({tr("Name"), tr("Scope"), tr("Type"), tr("Value")});
    m_variablesTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_variablesTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_variablesTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_variablesTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    m_variablesTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_variablesTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_variablesTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_variablesTable->verticalHeader()->setVisible(false);
    varLayout->addWidget(m_variablesTable);

    auto* varBtnLayout = new QHBoxLayout();
    varBtnLayout->addStretch();
    auto* refreshBtn = new QPushButton(tr("Refresh"), varWidget);
    connect(refreshBtn, &QPushButton::clicked, this, &CodeBlockEditorDialog::populateVariables);
    varBtnLayout->addWidget(refreshBtn);
    varLayout->addLayout(varBtnLayout);

    m_leftTabs->addTab(varWidget, tr("Scoped Variables"));

    splitter->addWidget(m_leftTabs);

    // -------------------------------------------------------------------------
    // Right Pane: Code Editor + Toolbars
    // -------------------------------------------------------------------------
    auto* editorWidget = new QWidget(this);
    auto* editorLayout = new QVBoxLayout(editorWidget);
    editorLayout->setContentsMargins(0, 0, 0, 0);
    editorLayout->setSpacing(8);

    // Editor top toolbar
    auto* toolLayout = new QHBoxLayout();

    m_docsBtn = new QPushButton(QIcon(":/resources/icons/docs.svg"), tr("Documentation"), editorWidget);
    m_docsBtn->setToolTip(tr("Open the LogicElements HDL Block Guide and technical reference"));
    connect(m_docsBtn, &QPushButton::clicked, this, &CodeBlockEditorDialog::onOpenDocs);
    toolLayout->addWidget(m_docsBtn);

    toolLayout->addStretch();

    m_validateBtn = new QPushButton(tr("Verify Syntax"), editorWidget);
    connect(m_validateBtn, &QPushButton::clicked, this, &CodeBlockEditorDialog::onValidateCode);
    toolLayout->addWidget(m_validateBtn);
    editorLayout->addLayout(toolLayout);

    // Plain text code editor
    m_codeEditor = new CodeBlockTextEdit(editorWidget);
    QFont codeFont("Consolas", 11);
    codeFont.setStyleHint(QFont::Monospace);
    m_codeEditor->setFont(codeFont);
    m_codeEditor->setTabStopDistance(QFontMetricsF(codeFont).horizontalAdvance(' ') * 4);
    m_codeEditor->setLineWrapMode(QPlainTextEdit::NoWrap);

    m_highlighter = new CodeBlockHighlighter(m_codeEditor->document(), t.isDark);
    editorLayout->addWidget(m_codeEditor);

    // Status / Compiler banner
    m_statusLabel = new QLabel(tr("Click 'Verify Syntax' to test compile the HDL block."), editorWidget);
    m_statusLabel->setWordWrap(true);
    editorLayout->addWidget(m_statusLabel);

    splitter->addWidget(editorWidget);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 3);
    mainLayout->addWidget(splitter);

    // Bottom standard dialog button box
    auto* btnBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(btnBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(btnBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    mainLayout->addWidget(btnBox);

    connect(ThemeManager::instance(), &ThemeManager::themeChanged, this, &CodeBlockEditorDialog::applyTheme);
    applyTheme(t);
}

void CodeBlockEditorDialog::applyTheme(const ThemeColors& theme)
{
    // Dialog level styling
    setStyleSheet(QString(
        "QDialog { background-color: %1; color: %2; }"
        "QGroupBox { font-weight: bold; border: 1px solid %3; border-radius: 4px; margin-top: 10px; padding-top: 10px; background-color: %4; }"
        "QGroupBox::title { subcontrol-origin: margin; subcontrol-position: top left; left: 10px; padding: 0 4px; color: %2; }"
        "QTableWidget { background-color: %4; color: %2; gridline-color: %3; border: 1px solid %3; border-radius: 4px; selection-background-color: %7; selection-color: #FFFFFF; }"
        "QHeaderView::section { background-color: %5; color: %6; border: 1px solid %3; padding: 4px 6px; font-weight: bold; font-size: 11px; }"
        "QComboBox { background-color: %5; color: %2; border: 1px solid %3; border-radius: 3px; padding: 3px 8px; font-size: 11px; }"
        "QPushButton { background-color: %5; color: %2; border: 1px solid %3; border-radius: 3px; padding: 5px 14px; font-size: 12px; }"
        "QPushButton:hover { border-color: %7; }"
        "QPushButton:pressed { background-color: %7; color: #FFFFFF; }"
        "QDialogButtonBox QPushButton { min-width: 80px; }"
    ).arg(theme.windowBg.name(), theme.textPrimary.name(), theme.borderColor.name(),
          theme.surfaceBg.name(), theme.surfaceVariantBg.name(), theme.textSecondary.name(), theme.primaryAccent.name()));

    if (m_codeEditor) {
        m_codeEditor->applyTheme(theme);
    }
    if (m_highlighter) {
        m_highlighter->applyTheme(theme);
    }
    if (m_validateBtn) {
        m_validateBtn->setStyleSheet(QString(
            "QPushButton { background-color: %1; color: %2; font-weight: bold; padding: 5px 16px; border-radius: 3px; border: none; font-size: 12px; }"
            "QPushButton:hover { background-color: %3; }"
        ).arg(theme.primaryAccent.name(),
              (theme.primaryAccent.lightness() > 140) ? "#000000" : "#FFFFFF",
              theme.accentHover.name()));
    }
    if (m_statusLabel) {
        m_statusLabel->setStyleSheet(QString(
            "color: %1; background-color: %2; border: 1px solid %3; padding: 6px 10px; border-radius: 4px; font-size: 11px;"
        ).arg(theme.textSecondary.name(), theme.surfaceBg.name(), theme.borderColor.name()));
    }
    if (m_docsBtn) {
        m_docsBtn->setStyleSheet(QString(
            "QPushButton { background-color: %1; color: %2; font-weight: bold; padding: 5px 14px; border-radius: 3px; border: 1px solid %3; font-size: 12px; }"
            "QPushButton:hover { background-color: %4; }"
        ).arg(theme.surfaceBg.name(), theme.textPrimary.name(), theme.borderColor.name(), theme.surfaceVariantBg.name()));
    }
    if (m_varInfoLabel) {
        m_varInfoLabel->setStyleSheet(QString("color: %1; font-size: 11px;").arg(theme.textSecondary.name()));
    }
    if (m_varSearchEdit) {
        m_varSearchEdit->setStyleSheet(QString(
            "QLineEdit { background-color: %1; color: %2; border: 1px solid %3; border-radius: 3px; padding: 4px; font-size: 12px; }"
            "QLineEdit:focus { border: 1px solid %4; }"
        ).arg(theme.surfaceBg.name(), theme.textPrimary.name(), theme.borderColor.name(), theme.primaryAccent.name()));
    }
}

void CodeBlockEditorDialog::onOpenDocs()
{
    HelpManager::openGuide("HDL_BLOCK_GUIDE.md", this);
}

void CodeBlockEditorDialog::populateIo(const QVariantList& inputs, const QVariantList& outputs)
{
    m_inputsTable->setRowCount(0);
    for (const auto& item : inputs) {
        QVariantMap m = item.toMap();
        QString name = m.value("name").toString();
        QString type = m.value("type").toString().toLower();
        if (type.isEmpty()) type = "float";
        int row = m_inputsTable->rowCount();
        m_inputsTable->insertRow(row);
        m_inputsTable->setItem(row, 0, new QTableWidgetItem(name));

        auto* combo = new QComboBox(m_inputsTable);
        combo->addItems({"float", "int", "bool", "complex"});
        combo->setCurrentText(type);
        m_inputsTable->setCellWidget(row, 1, combo);
    }

    m_outputsTable->setRowCount(0);
    for (const auto& item : outputs) {
        QVariantMap m = item.toMap();
        QString name = m.value("name").toString();
        QString type = m.value("type").toString().toLower();
        if (type.isEmpty()) type = "float";
        int row = m_outputsTable->rowCount();
        m_outputsTable->insertRow(row);
        m_outputsTable->setItem(row, 0, new QTableWidgetItem(name));

        auto* combo = new QComboBox(m_outputsTable);
        combo->addItems({"float", "int", "bool", "complex"});
        combo->setCurrentText(type);
        m_outputsTable->setCellWidget(row, 1, combo);
    }
}

void CodeBlockEditorDialog::populateVariables()
{
    m_variablesTable->setRowCount(0);

    const ThemeColors& t = ThemeManager::instance()->currentTheme();
    QStringList inScopeVarNames;
    if (VariableManager::instance()) {
        QList<VariableDefinition*> vars = VariableManager::instance()->getVisibleVariables(m_activeCircuit, m_activeModule);
        for (VariableDefinition* vd : vars) {
            if (!vd || vd->name().trimmed().isEmpty()) continue;
            QString vName = vd->name().trimmed();
            inScopeVarNames.append(vName);

            int row = m_variablesTable->rowCount();
            m_variablesTable->insertRow(row);

            // Column 0: Name
            auto* nameItem = new QTableWidgetItem(vName);
            nameItem->setFont(QFont(font().family(), font().pointSize(), QFont::Bold));
            nameItem->setForeground(t.isDark ? QColor(179, 136, 255) : QColor(106, 27, 154));
            m_variablesTable->setItem(row, 0, nameItem);

            // Column 1: Scope
            QString scopeStr = variableScopeToString(vd->scope());
            if (!vd->scopeTarget().isEmpty()) {
                scopeStr += QString(" (%1)").arg(vd->scopeTarget());
            }
            m_variablesTable->setItem(row, 1, new QTableWidgetItem(scopeStr));

            // Column 2: Data Type
            m_variablesTable->setItem(row, 2, new QTableWidgetItem(dataTypeToString(vd->dataType())));

            // Column 3: Value / Expression
            QVariant val = VariableManager::instance()->resolveVariableValue(vName, m_activeCircuit, m_activeModule);
            QString valStr = val.isValid() ? val.toString() : vd->expression();
            m_variablesTable->setItem(row, 3, new QTableWidgetItem(valStr));
        }
    }

    if (m_leftTabs) {
        m_leftTabs->setTabText(1, QString(tr("Scoped Variables (%1)")).arg(inScopeVarNames.size()));
    }

    if (m_highlighter) {
        m_highlighter->setScopedVariables(inScopeVarNames);
    }
}

void CodeBlockEditorDialog::onVariableSearchFilter(const QString& filter)
{
    QString needle = filter.trimmed().toLower();
    for (int r = 0; r < m_variablesTable->rowCount(); ++r) {
        bool match = false;
        for (int c = 0; c < m_variablesTable->columnCount(); ++c) {
            auto* item = m_variablesTable->item(r, c);
            if (item && item->text().toLower().contains(needle)) {
                match = true;
                break;
            }
        }
        m_variablesTable->setRowHidden(r, !match);
    }
}

void CodeBlockEditorDialog::onAddInput()
{
    int row = m_inputsTable->rowCount();
    m_inputsTable->insertRow(row);
    m_inputsTable->setItem(row, 0, new QTableWidgetItem(QString("in_%1").arg(row)));

    auto* combo = new QComboBox(m_inputsTable);
    combo->addItems({"float", "int", "bool", "complex"});
    m_inputsTable->setCellWidget(row, 1, combo);
}

void CodeBlockEditorDialog::onRemoveInput()
{
    int row = m_inputsTable->currentRow();
    if (row >= 0) {
        m_inputsTable->removeRow(row);
    } else if (m_inputsTable->rowCount() > 0) {
        m_inputsTable->removeRow(m_inputsTable->rowCount() - 1);
    }
}

void CodeBlockEditorDialog::onAddOutput()
{
    int row = m_outputsTable->rowCount();
    m_outputsTable->insertRow(row);
    m_outputsTable->setItem(row, 0, new QTableWidgetItem(QString("out_%1").arg(row)));

    auto* combo = new QComboBox(m_outputsTable);
    combo->addItems({"float", "int", "bool", "complex"});
    m_outputsTable->setCellWidget(row, 1, combo);
}

void CodeBlockEditorDialog::onRemoveOutput()
{
    int row = m_outputsTable->currentRow();
    if (row >= 0) {
        m_outputsTable->removeRow(row);
    } else if (m_outputsTable->rowCount() > 0) {
        m_outputsTable->removeRow(m_outputsTable->rowCount() - 1);
    }
}

void CodeBlockEditorDialog::onValidateCode()
{
    const ThemeColors& t = ThemeManager::instance()->currentTheme();
    QString src = code().trimmed();
    if (src.isEmpty()) {
        m_statusLabel->setText(tr("Code editor is empty."));
        m_statusLabel->setStyleSheet(QString(
            "color: #E57373; background-color: %1; border: 1px solid %2; padding: 6px 10px; border-radius: 4px;"
        ).arg(t.surfaceBg.name(), t.borderColor.name()));
        return;
    }

    QJsonObject cbEl;
    cbEl["name"] = "HDL_VALIDATE";
    cbEl["type"] = "HDL_BLOCK";
    cbEl["code"] = src;

    QJsonArray inArr;
    for (const auto& item : inputs()) {
        QVariantMap m = item.toMap();
        QJsonObject o;
        o["name"] = m.value("name").toString();
        o["type"] = m.value("type").toString();
        inArr.append(o);
    }
    cbEl["inputs"] = inArr;

    QJsonArray outArr;
    for (const auto& item : outputs()) {
        QVariantMap m = item.toMap();
        QJsonObject o;
        o["name"] = m.value("name").toString();
        o["type"] = m.value("type").toString();
        outArr.append(o);
    }
    cbEl["outputs"] = outArr;

    // Attach in-scope variables to validation document and element
    QJsonObject docVars;
    int varCount = 0;
    if (VariableManager::instance()) {
        for (VariableDefinition* vd : VariableManager::instance()->getVisibleVariables(m_activeCircuit, m_activeModule)) {
            if (vd && !vd->name().isEmpty()) {
                QVariant val = VariableManager::instance()->resolveVariableValue(vd->name(), m_activeCircuit, m_activeModule);
                if (vd->dataType() == DataType::Boolean || val.typeId() == QMetaType::Bool) {
                    docVars[vd->name()] = val.toBool() ? 1 : 0;
                } else if (val.typeId() == QMetaType::Double || val.typeId() == QMetaType::Float) {
                    docVars[vd->name()] = val.toDouble();
                } else if (val.typeId() == QMetaType::Int || val.typeId() == QMetaType::LongLong) {
                    docVars[vd->name()] = val.toInt();
                } else {
                    bool ok = false;
                    double d = val.toString().toDouble(&ok);
                    if (ok && !val.toString().contains('.')) docVars[vd->name()] = static_cast<int>(d);
                    else if (ok) docVars[vd->name()] = d;
                    else docVars[vd->name()] = val.toString();
                }
                varCount++;
            }
        }
    }
    cbEl["variables"] = docVars;

    QJsonObject doc;
    doc["name"] = "ValidationTest";
    QJsonArray elems;
    elems.append(cbEl);
    QJsonArray nets;

    // Provide virtual drivers for declared input pins so standalone validation
    // does not generate false-positive 0-input or unconnected warnings.
    int drvIdx = 0;
    for (const auto& item : inputs()) {
        QVariantMap m = item.toMap();
        QString inName = m.value("name").toString().trimmed();
        QString inType = m.value("type").toString().trimmed().toLower();
        if (inName.isEmpty()) continue;

        int arrLen = 0;
        int bpos = inType.indexOf('[');
        if (bpos != -1) {
            int ep = inType.indexOf(']', bpos);
            if (ep != -1) {
                arrLen = inType.mid(bpos + 1, ep - bpos - 1).trimmed().toInt();
            }
        }

        auto addDriver = [&](const QString& portName, const QString& typeStr) {
            QString drvName = QString("_vd_%1").arg(drvIdx++);
            QJsonObject drv;
            drv["name"] = drvName;
            if (typeStr.contains("bool")) {
                drv["type"] = "DIGITALINPUT";
                drv["address"] = QString("%%I%1").arg(drvIdx);
            } else if (typeStr.contains("int")) {
                drv["type"] = "INTREGISTER";
                drv["initialValue"] = 0;
            } else if (typeStr.contains("complex")) {
                drv["type"] = "COMPLEXREGISTER";
                drv["initialValue"] = 0.0;
            } else {
                drv["type"] = "ANALOGINPUT";
                drv["channel"] = drvIdx;
            }
            elems.append(drv);

            QJsonObject net;
            QJsonObject outObj;
            outObj["name"] = drvName;
            outObj["port"] = "out";
            net["output"] = outObj;

            QJsonArray inList;
            QJsonObject inTarget;
            inTarget["name"] = "HDL_VALIDATE";
            inTarget["port"] = portName;
            inList.append(inTarget);
            net["inputs"] = inList;

            nets.append(net);
        };

        if (arrLen > 0) {
            for (int k = 0; k < arrLen; ++k) {
                addDriver(QString("%1_%2").arg(inName).arg(k), inType);
            }
        } else {
            addDriver(inName, inType);
        }
    }

    doc["elements"] = elems;
    doc["nets"] = nets;
    if (!docVars.isEmpty()) {
        doc["variables"] = docVars;
    }

    QByteArray jsonBytes = QJsonDocument(doc).toJson(QJsonDocument::Compact);

    le_compiler_options_t opts = le_compiler_options_init(LE_OPT_NONE);
    opts.eliminate_dead_code = 0;
    le_compile_result_t res;
    int rc = le_compile_json_ex(jsonBytes.constData(), nullptr, &opts, &res);

    if (rc == 0 && res.success == 1) {
        QString varNote = (varCount > 0) ? QString(" [%1 scoped variable%2 bound]").arg(varCount).arg(varCount == 1 ? "" : "s") : QString();
        QString warnStr = (res.warnings && res.warnings[0] != '\0') ? QString::fromUtf8(res.warnings).trimmed() : QString();
        if (!warnStr.isEmpty()) {
            m_statusLabel->setText(QString("Syntax valid with warnings: Lowers to %1 hardware instructions (%2 bytes binary)%3.\n%4")
                .arg(res.instruction_count).arg(res.binary_size).arg(varNote).arg(warnStr));
            m_statusLabel->setStyleSheet(QString(
                "color: %1; background-color: %2; border: 1px solid %3; padding: 6px 10px; border-radius: 4px; font-weight: bold;"
            ).arg(t.isDark ? "#ffb900" : "#d97706", t.surfaceBg.name(), t.borderColor.name()));
        } else {
            m_statusLabel->setText(QString("Syntax valid: Lowers to %1 hardware instructions (%2 bytes binary)%3.")
                .arg(res.instruction_count).arg(res.binary_size).arg(varNote));
            m_statusLabel->setStyleSheet(QString(
                "color: %1; background-color: %2; border: 1px solid %3; padding: 6px 10px; border-radius: 4px; font-weight: bold;"
            ).arg(t.isDark ? "#81C784" : "#2E7D32", t.surfaceBg.name(), t.borderColor.name()));
        }
    } else {
        QString err = (res.error_message && res.error_message[0] != '\0')
            ? QString::fromUtf8(res.error_message)
            : tr("Unknown compilation error");
        m_statusLabel->setText(QString("[ERROR] Compilation error: %1").arg(err));
        m_statusLabel->setStyleSheet(QString(
            "color: %1; background-color: %2; border: 1px solid %3; padding: 6px 10px; border-radius: 4px;"
        ).arg(t.isDark ? "#f44336" : "#d32f2f", t.surfaceBg.name(), t.borderColor.name()));
    }

    le_compile_result_free(&res);
}

QString CodeBlockEditorDialog::code() const
{
    return m_codeEditor ? m_codeEditor->toPlainText() : QString();
}

QVariantList CodeBlockEditorDialog::inputs() const
{
    QVariantList list;
    if (!m_inputsTable) return list;
    for (int r = 0; r < m_inputsTable->rowCount(); ++r) {
        auto* nameItem = m_inputsTable->item(r, 0);
        auto* typeCombo = qobject_cast<QComboBox*>(m_inputsTable->cellWidget(r, 1));
        if (nameItem && typeCombo) {
            QString name = nameItem->text().trimmed();
            QString type = typeCombo->currentText();
            if (!name.isEmpty()) {
                list.append(QVariantMap{{"name", name}, {"type", type}});
            }
        }
    }
    return list;
}

QVariantList CodeBlockEditorDialog::outputs() const
{
    QVariantList list;
    if (!m_outputsTable) return list;
    for (int r = 0; r < m_outputsTable->rowCount(); ++r) {
        auto* nameItem = m_outputsTable->item(r, 0);
        auto* typeCombo = qobject_cast<QComboBox*>(m_outputsTable->cellWidget(r, 1));
        if (nameItem && typeCombo) {
            QString name = nameItem->text().trimmed();
            QString type = typeCombo->currentText();
            if (!name.isEmpty()) {
                list.append(QVariantMap{{"name", name}, {"type", type}});
            }
        }
    }
    return list;
}
