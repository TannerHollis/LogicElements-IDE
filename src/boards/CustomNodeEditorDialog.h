#pragma once

#include <QtGui/QColor>
#include <QtWidgets/QWidget>
#include "../nodes/CustomNodeDefinition.h"
#include <QtWidgets/QDialog>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QLabel>
#include <QtWidgets/QTextEdit>

class CustomNodeEditorDialog : public QDialog
{
    Q_OBJECT

public:
    explicit CustomNodeEditorDialog(const CustomNodeDefinition& def = CustomNodeDefinition(), QWidget* parent = nullptr);
    ~CustomNodeEditorDialog() override = default;

    CustomNodeDefinition definition() const { return m_definition; }

    void accept() override;

private slots:
    void onAddInputPin();
    void onRemoveInputPin();
    void onAddOutputPin();
    void onRemoveOutputPin();
    void onAddProperty();
    void onRemoveProperty();
    void onChooseColor();
    void onImportJson();
    void onExportJson();

private:
    void setupUI();
    void loadFromDefinition();
    void saveToDefinition();

    CustomNodeDefinition m_definition;

    // General fields
    QLineEdit* m_typeIdEdit;
    QLineEdit* m_displayNameEdit;
    QLineEdit* m_categoryEdit;
    QTextEdit* m_descriptionEdit;
    QPushButton* m_colorBtn;
    QColor m_selectedColor;

    // Execution / Codegen fields
    QSpinBox* m_opcodeSpin;
    QSpinBox* m_fnIdSpin;
    QLineEdit* m_cFuncEdit;
    QLineEdit* m_cHeaderEdit;

    // Pins
    QTableWidget* m_inputsTable;
    QTableWidget* m_outputsTable;

    // Properties
    QTableWidget* m_propertiesTable;
};
