#pragma once

#include <QtWidgets/QWidget>
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QTabWidget>
#include "../BoardProfile.h"

class DigitalInputsPage : public QWidget
{
    Q_OBJECT

public:
    explicit DigitalInputsPage(QWidget* parent = nullptr);
    ~DigitalInputsPage() override = default;

    void populateInputsTable(const BoardProfile& profile);
    void saveInputs(BoardProfile& profile);
    QTableWidget* inputsTable() const { return m_inputsTable; }

private:
    void setupUI();
    QTableWidget* m_inputsTable;
};

class DigitalOutputsPage : public QWidget
{
    Q_OBJECT

public:
    explicit DigitalOutputsPage(QWidget* parent = nullptr);
    ~DigitalOutputsPage() override = default;

    void populateOutputsTable(const BoardProfile& profile);
    void saveOutputs(BoardProfile& profile);
    QTableWidget* outputsTable() const { return m_outputsTable; }

private:
    void setupUI();
    QTableWidget* m_outputsTable;
};

class AnalogIoPage : public QWidget
{
    Q_OBJECT

public:
    explicit AnalogIoPage(QWidget* parent = nullptr);
    ~AnalogIoPage() override = default;

    void populateAnalogsTable(const BoardProfile& profile);
    void populateAnalogOutputsTable(const BoardProfile& profile);
    void saveAnalogs(BoardProfile& profile);
    void saveAnalogOutputs(BoardProfile& profile);

    QTabWidget* tabWidget() const { return m_tabWidget; }
    QTableWidget* analogInputsTable() const { return m_analogsTable; }
    QTableWidget* analogOutputsTable() const { return m_analogOutputsTable; }

private:
    void setupUI();
    QTabWidget* m_tabWidget;
    QTableWidget* m_analogsTable;
    QTableWidget* m_analogOutputsTable;
};
