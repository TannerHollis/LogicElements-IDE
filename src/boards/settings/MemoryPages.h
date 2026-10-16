#pragma once

#include <QtWidgets/QWidget>
#include <QtWidgets/QTableWidget>

class ProjectModel;

class RegistersPage : public QWidget
{
    Q_OBJECT

public:
    explicit RegistersPage(QWidget* parent = nullptr);
    ~RegistersPage() override = default;

    void populateRegistersTable(ProjectModel* model);
    void saveRegisterSettings();
    QTableWidget* registersTable() const { return m_registersTable; }

private:
    void setupUI();
    QTableWidget* m_registersTable;
};

class VariablesPage : public QWidget
{
    Q_OBJECT

public:
    explicit VariablesPage(QWidget* parent = nullptr);
    ~VariablesPage() override = default;

    void populateVariablesTable();
    void saveVariableSettings();
    QTableWidget* variablesTable() const { return m_variablesTable; }

public slots:
    void onAddVariableClicked();
    void onRemoveVariableClicked();

private:
    void setupUI();
    QTableWidget* m_variablesTable;
};

class TagsPage : public QWidget
{
    Q_OBJECT

public:
    explicit TagsPage(QWidget* parent = nullptr);
    ~TagsPage() override = default;

    void populateTagsTable(ProjectModel* model);
    QTableWidget* tagsTable() const { return m_tagsTable; }

private:
    void setupUI();
    QTableWidget* m_tagsTable;
};
