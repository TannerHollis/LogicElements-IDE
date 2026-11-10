#pragma once

#include <QtWidgets/QDialog>
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QLabel>
#include <QtWidgets/QComboBox>
#include <QtCore/QVariantList>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QTabWidget>

#include "CodeBlockTextEdit.h"
#include "../styles/ThemeManager.h"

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
                                   const QString& blockTitle = QString());
    ~CodeBlockEditorDialog() override = default;

    QString blockTitle() const;
    void setBlockTitle(const QString& title);
    QLineEdit* titleEdit() const { return m_titleEdit; }

    QString code() const;
    QVariantList inputs() const;
    QVariantList outputs() const;
    QString statusMessage() const { return m_statusLabel ? m_statusLabel->text() : QString(); }

    void setActiveScope(const QString& activeCircuit, const QString& activeModule);

    static bool validateCodeSnippet(const QString& code,
                                    const QVariantList& inputs,
                                    const QVariantList& outputs,
                                    const QString& activeCircuit = QString(),
                                    const QString& activeModule = QString(),
                                    QString* outStatusText = nullptr,
                                    bool* outHasWarnings = nullptr,
                                    int* outInstructionCount = nullptr,
                                    int* outBinarySize = nullptr);

public slots:
    void onValidateCode();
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
    QPushButton* m_validateBtn{nullptr};
    QPushButton* m_docsBtn{nullptr};

    QLineEdit* m_titleEdit{nullptr};
    QString m_blockTitle;
    QString m_activeCircuit;
    QString m_activeModule;
};

using HdlBlockEditorDialog = CodeBlockEditorDialog;
