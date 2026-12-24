#pragma once

#include <QtCore/QString>
#include <QtWidgets/QWidget>
#include <QtWidgets/QDialog>

class ModuleDefinition;
class QRadioButton;
class QLineEdit;
class QLabel;

class ModuleEditChoiceDialog : public QDialog
{
    Q_OBJECT

public:
    enum class Choice {
        EditAllLinked,
        BreakLinkAndFork
    };

    explicit ModuleEditChoiceDialog(ModuleDefinition* module, int instanceCount, QWidget* parent = nullptr);
    ~ModuleEditChoiceDialog();

    Choice choice() const;
    QString newModuleName() const;

private slots:
    void onSelectionChanged();

private:
    void setupUI();

    ModuleDefinition* m_module;
    int m_instanceCount;

    QRadioButton* m_editAllRadio;
    QRadioButton* m_breakLinkRadio;
    QLineEdit* m_newModuleNameEdit;
    QLabel* m_nameLabel;
};
