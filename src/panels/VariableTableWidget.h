#pragma once

#include <QtWidgets/QTableWidget>
#include <QtCore/QObject>
#include <QtGui/QKeyEvent>

class VariableDefinition;

/**
 * @brief High-density spreadsheet table widget for PLC variables with TSV clipboard and keyboard navigation.
 */
class VariableTableWidget : public QTableWidget
{
    Q_OBJECT

public:
    explicit VariableTableWidget(QWidget* parent = nullptr);
    ~VariableTableWidget() override = default;

    // Excel-style clipboard TSV support
    void copyToClipboard();
    void pasteFromClipboard();

signals:
    void cellNavigationRequested(int row, int col);
    void deleteSelectedRequested();

protected:
    void keyPressEvent(QKeyEvent* event) override;
};

/**
 * @brief Lightweight stub for backward compatibility.
 */
class VariableCard : public QObject
{
    Q_OBJECT

public:
    explicit VariableCard(VariableDefinition* v, QObject* parent = nullptr)
        : QObject(parent), m_var(v) {}
    ~VariableCard() override = default;

    VariableDefinition* variable() const { return m_var; }

private:
    VariableDefinition* m_var;
};
