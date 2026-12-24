#pragma once

#include <QtWidgets/QDialog>
#include "../circuit/DataType.h"
#include "ModuleForm.h"
#include <QtCore/QString>
#include <QtWidgets/QWidget>

class ModuleDefinition;
class QGroupBox;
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
    void onAccept();

private:
    void setupUI();
    QWidget* makeGeneralTab();
    QGroupBox* makeInfoGroup();
    /// A table of pins with its buttons. A new pin is called after newName, with a number.
    QGroupBox* makePinGroup(const QString& title, const QString& nameTitle, const QString& newName, QTableWidget*& table);
    QWidget* makeParametersTab();

    void loadFromDefinition();
    static void addPinRow(QTableWidget* table, const QString& name, DataType dt, const QString& nodeId = QString());
    void addParameterRow(const QString& name, DataType dt, const QString& defaultValue, const QString& description, const QString& paramId = QString());

    /// What the window contains now
    ModuleForm form() const;
    void showProblem(const ModuleFormProblem& problem);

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
