#pragma once

#include <QtWidgets/QDialog>
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QPlainTextEdit>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QLabel>
#include <QtWidgets/QComboBox>
#include <QtCore/QVariantList>
#include <QtGui/QSyntaxHighlighter>
#include <QtGui/QTextCharFormat>
#include <QtCore/QRegularExpression>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QTabWidget>

#include <QtGui/QKeyEvent>

class CodeBlockHighlighter : public QSyntaxHighlighter
{
    Q_OBJECT
public:
    explicit CodeBlockHighlighter(QTextDocument* parent = nullptr, bool isDark = true);
    void setScopedVariables(const QStringList& varNames);
    void setDarkMode(bool isDark);

protected:
    void highlightBlock(const QString& text) override;

private:
    void setupRules();

    bool m_isDark{true};
    QStringList m_scopedVars;
    struct HighlightingRule {
        QRegularExpression pattern;
        QTextCharFormat format;
    };
    QVector<HighlightingRule> m_highlightingRules;
    QVector<HighlightingRule> m_variableRules;
    QTextCharFormat m_commentFormat;
};

/**
 * @class CodeBlockTextEdit
 * @brief Plain text editor with smart auto-indentation and tab handling for C code blocks.
 */
class CodeBlockTextEdit : public QPlainTextEdit
{
    Q_OBJECT
public:
    explicit CodeBlockTextEdit(QWidget* parent = nullptr);
    ~CodeBlockTextEdit() override = default;

    void handleReturn();
    void handleTab();
    void handleBacktab();
    bool handleClosingBrace();
    bool handleAutoClose(QKeyEvent* e);
    bool handleTypeThrough(QKeyEvent* e);
    bool handleBackspace();

protected:
    void keyPressEvent(QKeyEvent* e) override;
};

class CodeBlockEditorDialog : public QDialog
{
    Q_OBJECT

public:
    explicit CodeBlockEditorDialog(const QString& code,
                                   const QVariantList& inputs,
                                   const QVariantList& outputs,
                                   QWidget* parent = nullptr,
                                   const QString& activeCircuit = QString(),
                                   const QString& activeModule = QString());
    ~CodeBlockEditorDialog() override = default;

    QString code() const;
    QVariantList inputs() const;
    QVariantList outputs() const;
    QString statusMessage() const { return m_statusLabel ? m_statusLabel->text() : QString(); }

    void setActiveScope(const QString& activeCircuit, const QString& activeModule);

public slots:
    void onValidateCode();

private slots:
    void onAddInput();
    void onRemoveInput();
    void onAddOutput();
    void onRemoveOutput();
    void onVariableSearchFilter(const QString& filter);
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
    CodeBlockTextEdit* m_codeEditor{nullptr};
    CodeBlockHighlighter* m_highlighter{nullptr};
    QLabel* m_statusLabel{nullptr};
    QPushButton* m_validateBtn{nullptr};

    QString m_activeCircuit;
    QString m_activeModule;
};
