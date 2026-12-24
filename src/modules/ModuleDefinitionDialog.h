#pragma once

#include <QtWidgets/QDialog>
#include "../circuit/DataType.h"
#include <QtCore/QString>
#include <QtWidgets/QWidget>

class ModuleDefinition;
class QLineEdit;
class QTextEdit;
class QTableWidget;
class QPushButton;
class QTabWidget;

class ModuleDefinitionDialog : public QDialog
{
    Q_OBJECT

public:
    explicit ModuleDefinitionDialog(ModuleDefinition* definition, QWidget* parent = nullptr);
    ~ModuleDefinitionDialog();

    void setCurrentTab(int index);
    bool validateAndSave();

private slots:
    void onAddInput();
    void onDeleteInput();
    void onMoveInputUp();
    void onMoveInputDown();

    void onAddOutput();
    void onDeleteOutput();
    void onMoveOutputUp();
    void onMoveOutputDown();

    void onAddParameter();
    void onDeleteParameter();

    void onAccept();

private:
    void setupUI();
    void loadFromDefinition();
    void addInputRow(const QString& name, DataType dt, const QString& nodeId = QString());
    void addOutputRow(const QString& name, DataType dt, const QString& nodeId = QString());
    void addParameterRow(const QString& name, DataType dt, const QString& defaultValue, const QString& description, const QString& paramId = QString());
    void moveTableRow(QTableWidget* table, int row, bool up);

    ModuleDefinition* m_definition;

    QTabWidget* m_tabs;

    // General
    QLineEdit* m_idEdit;
    QLineEdit* m_nameEdit;
    QTextEdit* m_descriptionEdit;

    // Boundary Ports
    QTableWidget* m_inputsTable;
    QTableWidget* m_outputsTable;

    // Parameters
    QTableWidget* m_paramsTable;
};
