#pragma once

#include <QtWidgets/QDialog>
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QLabel>
#include <QtWidgets/QComboBox>
#include <QtCore/QVariantList>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QTabWidget>
#include <QtCore/QTimer>
#include <QtCore/QPointer>

#include "CodeBlockTextEdit.h"
#include "../styles/ThemeManager.h"

class CodeBlockAssist;
class VariableManager;
class QToolButton;

class CodeBlockEditorDialog : public QDialog
{
    Q_OBJECT

public:
    explicit CodeBlockEditorDialog(const QString& code,
                                   const QVariantList& inputs,
                                   const QVariantList& outputs,
                                   QWidget* parent = nullptr,
                                   const QString& activeCircuit = QString(),
                                   const QString& activeModule = QString(),
                                   const QString& blockTitle = QString(),
                                   const VariableManager* variables = nullptr);
    ~CodeBlockEditorDialog() override = default;

    QString blockTitle() const;
    void setBlockTitle(const QString& title);
    QLineEdit* titleEdit() const { return m_titleEdit; }

    QString code() const;
    QVariantList inputs() const;
    QVariantList outputs() const;
    QString statusMessage() const { return m_statusLabel ? m_statusLabel->text() : QString(); }
    CodeBlockTextEdit* editor() const { return m_codeEditor; }
    CodeBlockAssist* assist() const { return m_assist; }
    /// The ports and variables that the code can use.
    Hdl::Context codeContext() const;

    void setActiveScope(const QString& activeCircuit, const QString& activeModule);

    static bool validateCodeSnippet(const QString& code,
                                    const QVariantList& inputs,
                                    const QVariantList& outputs,
                                    const QString& activeCircuit = QString(),
                                    const QString& activeModule = QString(),
                                    QString* outStatusText = nullptr,
                                    bool* outHasWarnings = nullptr,
                                    int* outInstructionCount = nullptr,
                                    int* outBinarySize = nullptr,
                                    const VariableManager* variables = nullptr);

public slots:
    void onValidateCode();
    void onFormatCode();
    void applyTheme(const ThemeColors& theme);
    void onAddInput();
    void onRemoveInput();
    void onAddOutput();
    void onRemoveOutput();
    void onVariableSearchFilter(const QString& filter);

private slots:
    void onOpenDocs();

private:
    void setupUI();
    QWidget* makeTopBar();
    QWidget* makeVariablesTab();
    QWidget* makeEditorPane();
    QWidget* makeFooter();
    /// Compile the code, underline what is wrong with it, and say so below it.
    void checkCode();
    void checkWhileTyping();
    void portsChanged();
    void showStatus(const QString& text, const char* role);
    QWidget* createPortSection(const QString& title, QTableWidget*& table, void (CodeBlockEditorDialog::*add)(), void (CodeBlockEditorDialog::*remove)());
    void addPortRow(QTableWidget* table, const QString& name, const QString& type);
    void populateIo(const QVariantList& inputs, const QVariantList& outputs);
    void populateVariables();

    QTabWidget* m_leftTabs{nullptr};
    QTableWidget* m_inputsTable{nullptr};
    QTableWidget* m_outputsTable{nullptr};
    QTableWidget* m_variablesTable{nullptr};
    QLineEdit* m_varSearchEdit{nullptr};
    QLabel* m_varInfoLabel{nullptr};
    CodeBlockTextEdit* m_codeEditor{nullptr};
    CodeBlockHighlighter* m_highlighter{nullptr};
    QLabel* m_statusLabel{nullptr};
    CodeBlockAssist* m_assist{nullptr};
    QTimer m_checkTimer;

    QLineEdit* m_titleEdit{nullptr};
    QString m_blockTitle;
    QString m_activeCircuit;
    QString m_activeModule;
    QPointer<const VariableManager> m_variables;
};

using HdlBlockEditorDialog = CodeBlockEditorDialog;
