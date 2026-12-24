#include "stdafx.h"
#include "CodeBlockEditorDialog.h"
#include "CodeBlockAssist.h"
#include "CodeBlockFindBar.h"
#include "CodeBlockTextEdit.h"
#include "../styles/ThemeManager.h"
#include "../variables/VariableManager.h"
#include "../variables/VariableDefinition.h"
#include "../panels/ElementDocDialog.h"
#include "le_compiler.h"
#include "../settings/AppSettings.h"
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QSplitter>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QToolButton>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonDocument>


CodeBlockEditorDialog::CodeBlockEditorDialog(const QString& code,
                                             const QVariantList& inputs,
                                             const QVariantList& outputs,
                                             QWidget* parent,
                                             const QString& activeCircuit,
                                             const QString& activeModule,
                                             const QString& blockTitle,
                                             const VariableManager* variables)
    : QDialog(parent)
    , m_blockTitle(blockTitle)
    , m_activeCircuit(activeCircuit)
    , m_activeModule(activeModule)
    , m_variables(variables)
{
    QString displayTitle = m_blockTitle.trimmed().isEmpty() ? tr("HDL BLOCK") : m_blockTitle.trimmed();
    setWindowTitle(tr("HDL Block Editor - %1").arg(displayTitle));
    resize(1080, 720);
    setupUI();
    populateIo(inputs, outputs);
    populateVariables();
    m_codeEditor->setPlainText(code);
    portsChanged();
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

QWidget* CodeBlockEditorDialog::createPortSection(const QString& title, QTableWidget*& table,
                                                  void (CodeBlockEditorDialog::*add)(), void (CodeBlockEditorDialog::*remove)())
{
    auto* section = new QWidget(this);
    auto* layout = new QVBoxLayout(section);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    auto* head = new QHBoxLayout();
    head->setContentsMargins(12, 6, 6, 4);
    head->setSpacing(0);
    auto* label = new QLabel(title, section);
    label->setProperty("role", "heading");
    head->addWidget(label, 1);
    const auto button = [&](const QString& text, const QString& tip, void (CodeBlockEditorDialog::*slot)()) {
        auto* b = new QToolButton(section);
        b->setText(text);
        b->setToolTip(tip);
        b->setProperty("tool", true);
        connect(b, &QToolButton::clicked, this, slot);
        head->addWidget(b);
    };
    button(tr("Add"), tr("Add a pin"), add);
    button(tr("Remove"), tr("Remove the selected pin, or else the last one"), remove);
    layout->addLayout(head);

    table = new QTableWidget(0, 2, section);
    table->setHorizontalHeaderLabels({tr("Pin Name"), tr("Data Type")});
    table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Fixed);
    table->horizontalHeader()->resizeSection(1, 110);
    table->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    table->verticalHeader()->setVisible(false);
    table->verticalHeader()->setDefaultSectionSize(32);
    table->setShowGrid(false);
    connect(table, &QTableWidget::itemChanged, this, &CodeBlockEditorDialog::portsChanged);
    layout->addWidget(table, 1);
    return section;
}

void CodeBlockEditorDialog::setupUI()
{
    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    // -------------------------------------------------------------------------
    // Top Bar: Block Title Field and Commands
    // -------------------------------------------------------------------------
    auto* bar = new QFrame(this);
    bar->setObjectName("bar");
    auto* barLayout = new QHBoxLayout(bar);
    barLayout->setContentsMargins(12, 6, 8, 6);
    barLayout->setSpacing(4);

    auto* titleLabel = new QLabel(tr("Block title"), bar);
    titleLabel->setProperty("role", "muted");
    barLayout->addWidget(titleLabel);

    m_titleEdit = new QLineEdit(bar);
    m_titleEdit->setPlaceholderText(tr("HDL BLOCK"));
    m_titleEdit->setMinimumWidth(260);
    m_titleEdit->setText(m_blockTitle.trimmed().isEmpty() ? tr("HDL BLOCK") : m_blockTitle.trimmed());
    connect(m_titleEdit, &QLineEdit::textChanged, this, [this](const QString& text) {
        QString display = text.trimmed().isEmpty() ? tr("HDL BLOCK") : text.trimmed();
        setWindowTitle(tr("HDL Block Editor - %1").arg(display));
    });
    barLayout->addSpacing(4);
    barLayout->addWidget(m_titleEdit);
    barLayout->addStretch(1);

    const auto command = [&](const QString& text, const QString& tip, void (CodeBlockEditorDialog::*slot)()) {
        auto* b = new QToolButton(bar);
        b->setText(text);
        b->setToolTip(tip);
        b->setProperty("tool", true);
        connect(b, &QToolButton::clicked, this, slot);
        barLayout->addWidget(b);
        return b;
    };
    command(tr("Format"), tr("Lay out the code: indentation, spaces, and line breaks (Shift+Alt+F)"), &CodeBlockEditorDialog::onFormatCode);
    command(tr("Verify"), tr("Compile the code and show its size (F7)"), &CodeBlockEditorDialog::onValidateCode)->setShortcut(Qt::Key_F7);
    auto* docs = command(tr("Documentation"), tr("Open the LogicElements HDL Block Guide and technical reference"), &CodeBlockEditorDialog::onOpenDocs);
    docs->setIcon(themedIcon("docs"));
    docs->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    mainLayout->addWidget(bar);

    auto* splitter = new QSplitter(Qt::Horizontal, this);
    splitter->setChildrenCollapsible(false);
    splitter->setHandleWidth(1);

    // -------------------------------------------------------------------------
    // Left Pane: TabWidget with [I/O Ports] and [Scoped Variables]
    // -------------------------------------------------------------------------
    m_leftTabs = new QTabWidget(this);
    m_leftTabs->setMinimumWidth(300);

    // Tab 1: I/O Ports
    auto* ports = new QSplitter(Qt::Vertical, m_leftTabs);
    ports->setChildrenCollapsible(false);
    ports->setHandleWidth(1);
    ports->addWidget(createPortSection(tr("Inputs"), m_inputsTable, &CodeBlockEditorDialog::onAddInput, &CodeBlockEditorDialog::onRemoveInput));
    ports->addWidget(createPortSection(tr("Outputs"), m_outputsTable, &CodeBlockEditorDialog::onAddOutput, &CodeBlockEditorDialog::onRemoveOutput));
    m_leftTabs->addTab(ports, tr("I/O Ports"));

    // Tab 2: Scoped Variables
    auto* varWidget = new QWidget(m_leftTabs);
    auto* varLayout = new QVBoxLayout(varWidget);
    varLayout->setContentsMargins(0, 8, 0, 0);
    varLayout->setSpacing(8);

    m_varInfoLabel = new QLabel(tr("The code can use these as constants."), varWidget);
    m_varInfoLabel->setWordWrap(true);
    m_varInfoLabel->setProperty("role", "muted");
    m_varInfoLabel->setContentsMargins(12, 0, 12, 0);
    varLayout->addWidget(m_varInfoLabel);

    auto* filterLayout = new QHBoxLayout();
    filterLayout->setContentsMargins(12, 0, 6, 0);
    filterLayout->setSpacing(4);
    m_varSearchEdit = new QLineEdit(varWidget);
    m_varSearchEdit->setPlaceholderText(tr("Filter variables"));
    m_varSearchEdit->setClearButtonEnabled(true);
    connect(m_varSearchEdit, &QLineEdit::textChanged, this, &CodeBlockEditorDialog::onVariableSearchFilter);
    filterLayout->addWidget(m_varSearchEdit, 1);
    auto* refreshBtn = new QToolButton(varWidget);
    refreshBtn->setText(tr("Refresh"));
    refreshBtn->setProperty("tool", true);
    connect(refreshBtn, &QToolButton::clicked, this, &CodeBlockEditorDialog::populateVariables);
    filterLayout->addWidget(refreshBtn);
    varLayout->addLayout(filterLayout);

    m_variablesTable = new QTableWidget(0, 4, varWidget);
    m_variablesTable->setHorizontalHeaderLabels({tr("Name"), tr("Scope"), tr("Type"), tr("Value")});
    m_variablesTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_variablesTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_variablesTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_variablesTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    m_variablesTable->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_variablesTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_variablesTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_variablesTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_variablesTable->verticalHeader()->setVisible(false);
    m_variablesTable->setShowGrid(false);
    varLayout->addWidget(m_variablesTable, 1);
    m_leftTabs->addTab(varWidget, tr("Scoped Variables"));

    splitter->addWidget(m_leftTabs);

    // -------------------------------------------------------------------------
    // Right Pane: Code Editor
    // -------------------------------------------------------------------------
    auto* editorWidget = new QWidget(this);
    auto* editorLayout = new QVBoxLayout(editorWidget);
    editorLayout->setContentsMargins(0, 0, 0, 0);
    editorLayout->setSpacing(0);

    m_codeEditor = new CodeBlockTextEdit(editorWidget);
    QFont codeFont;
    codeFont.setFamilies({"Cascadia Mono", "Consolas", "monospace"});
    codeFont.setStyleHint(QFont::Monospace);
    codeFont.setPointSizeF(std::clamp(AppSettings::value("codeEditor/fontSize", 11.0).toDouble(), 6.0, 32.0));
    m_codeEditor->setFont(codeFont);
    m_codeEditor->setTabStopDistance(QFontMetricsF(codeFont).horizontalAdvance(' ') * 4);
    m_highlighter = new CodeBlockHighlighter(m_codeEditor->document(), ThemeManager::instance()->currentTheme().isDark);
    m_assist = new CodeBlockAssist(m_codeEditor, [this] { return codeContext(); });
    connect(m_codeEditor, &CodeBlockTextEdit::formatRequested, this, &CodeBlockEditorDialog::onFormatCode);

    editorLayout->addWidget(new CodeBlockFindBar(m_codeEditor, editorWidget));
    editorLayout->addWidget(m_codeEditor, 1);

    m_statusLabel = new QLabel(tr("The code is checked while you type. Press Ctrl+Space to see what you can write."), editorWidget);
    m_statusLabel->setObjectName("strip");
    m_statusLabel->setWordWrap(true);
    m_statusLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    editorLayout->addWidget(m_statusLabel);

    splitter->addWidget(editorWidget);
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({330, 750});
    mainLayout->addWidget(splitter, 1);

    // -------------------------------------------------------------------------
    // Bottom: OK and Cancel
    // -------------------------------------------------------------------------
    auto* foot = new QFrame(this);
    foot->setObjectName("foot");
    auto* footLayout = new QHBoxLayout(foot);
    footLayout->setContentsMargins(12, 8, 12, 8);
    auto* btnBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, foot);
    setPrimary(btnBox->button(QDialogButtonBox::Ok));
    connect(btnBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(btnBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    footLayout->addWidget(btnBox);
    mainLayout->addWidget(foot);

    m_checkTimer.setSingleShot(true);
    m_checkTimer.setInterval(600); // ms after typing
    connect(&m_checkTimer, &QTimer::timeout, this, &CodeBlockEditorDialog::checkWhileTyping);
    connect(m_codeEditor, &QPlainTextEdit::textChanged, &m_checkTimer, qOverload<>(&QTimer::start));

    connect(ThemeManager::instance(), &ThemeManager::themeChanged, this, &CodeBlockEditorDialog::applyTheme);
    applyTheme(ThemeManager::instance()->currentTheme());
    m_codeEditor->setFocus();
}

void CodeBlockEditorDialog::applyTheme(const ThemeColors& theme)
{
    // The sheet of the application styles the rest.
    if (m_codeEditor) {
        m_codeEditor->applyTheme(theme);
    }
    if (m_highlighter) {
        m_highlighter->applyTheme(theme);
    }
    if (m_variablesTable) {
        for (int row = 0; row < m_variablesTable->rowCount(); ++row) {
            if (auto* item = m_variablesTable->item(row, 0)) item->setForeground(CodeColors::of(theme).variable);
        }
    }
}

void CodeBlockEditorDialog::onOpenDocs()
{
    HelpManager::openGuide("HDL_BLOCK_GUIDE.md", this);
}

// Note: Port and variable table management (populateIo, populateVariables, onVariableSearchFilter,
// onAddInput, onRemoveInput, onAddOutput, onRemoveOutput, inputs, outputs)
// have been decomposed into CodeBlockEditorDialog_Ports.cpp.

QString CodeBlockEditorDialog::code() const
{
    return m_codeEditor ? m_codeEditor->toPlainText() : QString();
}

