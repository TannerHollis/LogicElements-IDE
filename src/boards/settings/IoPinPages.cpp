#include "stdafx.h"
#include "IoPinPages.h"
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QApplication>

// =============================================================================
// DigitalInputsPage
// =============================================================================

DigitalInputsPage::DigitalInputsPage(QWidget* parent)
    : QWidget(parent)
    , m_inputsTable(nullptr)
{
    setupUI();
}

void DigitalInputsPage::setupUI()
{
    QVBoxLayout* inLayout = new QVBoxLayout(this);
    inLayout->setSpacing(8);
    inLayout->setContentsMargins(6, 6, 6, 6);

    QLabel* inNote = new QLabel("Assign aliases and software debounce filtering (ms) for inputs:", this);
    inNote->setStyleSheet("color: #aaaaaa; font-style: italic; font-size: 11px;");
    inNote->setWordWrap(true);
    inLayout->addWidget(inNote);

    m_inputsTable = new QTableWidget(this);
    m_inputsTable->setColumnCount(3);
    m_inputsTable->setHorizontalHeaderLabels(QStringList() << "Input" << "Alias" << "Debounce");
    m_inputsTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_inputsTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_inputsTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_inputsTable->verticalHeader()->setVisible(false);
    m_inputsTable->setStyleSheet("QTableWidget { background-color: #252526; color: #e0e0e0; gridline-color: #3e3e42; border: 1px solid #3e3e42; }"
                                 "QHeaderView::section { background-color: #2d2d30; color: #ffffff; padding: 4px; border: 1px solid #3e3e42; }");
    inLayout->addWidget(m_inputsTable, 1);
}

void DigitalInputsPage::populateInputsTable(const BoardProfile& profile)
{
    if (!m_inputsTable) return;
    m_inputsTable->setRowCount(0);
    int numInputs = profile.limits().digitalInputs;
    m_inputsTable->setRowCount(numInputs);

    for (int i = 0; i < numInputs; ++i) {
        QString addr = QString("%I%1").arg(i);
        PinInfo pin = profile.getPinInfo(addr);

        // Col 0: Input (Standard Board Name / Hardware Pin)
        QString boardName = QString("Input %1").arg(i);
        if (!pin.pin.isEmpty() && !pin.pin.startsWith("P_IN") && !pin.pin.startsWith("SIM_IN")) {
            boardName = QString("%1 (%2)").arg(boardName, pin.pin);
        }
        QTableWidgetItem* chItem = new QTableWidgetItem(boardName);
        chItem->setFlags(chItem->flags() & ~Qt::ItemIsEditable);
        chItem->setTextAlignment(Qt::AlignCenter);
        m_inputsTable->setItem(i, 0, chItem);

        // Col 1: Circuit Alias (editable)
        QTableWidgetItem* aliasItem = new QTableWidgetItem(pin.alias);
        m_inputsTable->setItem(i, 1, aliasItem);

        // Col 2: Debounce (ms) (editable spin box)
        QSpinBox* debounceSpin = new QSpinBox();
        debounceSpin->setRange(0, 1000);
        debounceSpin->setSuffix(" ms");
        debounceSpin->setValue(pin.debounceMs > 0 ? pin.debounceMs : 20);
        m_inputsTable->setCellWidget(i, 2, debounceSpin);
    }
}

void DigitalInputsPage::saveInputs(BoardProfile& profile)
{
    if (!m_inputsTable) return;
    if (QWidget* fw = QApplication::focusWidget()) {
        fw->clearFocus();
    }
    m_inputsTable->setCurrentCell(-1, -1);

    for (int i = 0; i < m_inputsTable->rowCount(); ++i) {
        QString addr = QString("%I%1").arg(i);
        QTableWidgetItem* aliasItem = m_inputsTable->item(i, 1);
        QString alias = aliasItem ? aliasItem->text().trimmed() : "";
        profile.setPinAlias(addr, alias);

        QSpinBox* spin = qobject_cast<QSpinBox*>(m_inputsTable->cellWidget(i, 2));
        int debounce = spin ? spin->value() : 20;
        profile.setPinDebounce(addr, debounce);
    }
}

// =============================================================================
// DigitalOutputsPage
// =============================================================================

DigitalOutputsPage::DigitalOutputsPage(QWidget* parent)
    : QWidget(parent)
    , m_outputsTable(nullptr)
{
    setupUI();
}

void DigitalOutputsPage::setupUI()
{
    QVBoxLayout* outLayout = new QVBoxLayout(this);
    outLayout->setSpacing(8);
    outLayout->setContentsMargins(6, 6, 6, 6);

    QLabel* outNote = new QLabel("Assign aliases for outputs:", this);
    outNote->setStyleSheet("color: #aaaaaa; font-style: italic; font-size: 11px;");
    outNote->setWordWrap(true);
    outLayout->addWidget(outNote);

    m_outputsTable = new QTableWidget(this);
    m_outputsTable->setColumnCount(2);
    m_outputsTable->setHorizontalHeaderLabels(QStringList() << "Output" << "Alias");
    m_outputsTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_outputsTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_outputsTable->verticalHeader()->setVisible(false);
    m_outputsTable->setStyleSheet("QTableWidget { background-color: #252526; color: #e0e0e0; gridline-color: #3e3e42; border: 1px solid #3e3e42; }"
                                  "QHeaderView::section { background-color: #2d2d30; color: #ffffff; padding: 4px; border: 1px solid #3e3e42; }");
    outLayout->addWidget(m_outputsTable, 1);
}

void DigitalOutputsPage::populateOutputsTable(const BoardProfile& profile)
{
    if (!m_outputsTable) return;
    m_outputsTable->setRowCount(0);
    int numOutputs = profile.limits().digitalOutputs;
    m_outputsTable->setRowCount(numOutputs);

    for (int i = 0; i < numOutputs; ++i) {
        QString addr = QString("%Q%1").arg(i);
        PinInfo pin = profile.getPinInfo(addr);

        // Col 0: Output (Standard Board Name / Hardware Pin)
        QString boardName = QString("Output %1").arg(i);
        if (!pin.pin.isEmpty() && !pin.pin.startsWith("P_OUT") && !pin.pin.startsWith("SIM_OUT")) {
            boardName = QString("%1 (%2)").arg(boardName, pin.pin);
        }
        QTableWidgetItem* chItem = new QTableWidgetItem(boardName);
        chItem->setFlags(chItem->flags() & ~Qt::ItemIsEditable);
        chItem->setTextAlignment(Qt::AlignCenter);
        m_outputsTable->setItem(i, 0, chItem);

        // Col 1: Circuit Alias (editable)
        QTableWidgetItem* aliasItem = new QTableWidgetItem(pin.alias);
        m_outputsTable->setItem(i, 1, aliasItem);
    }
}

void DigitalOutputsPage::saveOutputs(BoardProfile& profile)
{
    if (!m_outputsTable) return;
    if (QWidget* fw = QApplication::focusWidget()) {
        fw->clearFocus();
    }
    m_outputsTable->setCurrentCell(-1, -1);

    for (int i = 0; i < m_outputsTable->rowCount(); ++i) {
        QString addr = QString("%Q%1").arg(i);
        QTableWidgetItem* aliasItem = m_outputsTable->item(i, 1);
        QString alias = aliasItem ? aliasItem->text().trimmed() : "";
        profile.setPinAlias(addr, alias);
    }
}

// =============================================================================
// AnalogIoPage
// =============================================================================

AnalogIoPage::AnalogIoPage(QWidget* parent)
    : QWidget(parent)
    , m_tabWidget(nullptr)
    , m_analogsTable(nullptr)
    , m_analogOutputsTable(nullptr)
{
    setupUI();
}

void AnalogIoPage::setupUI()
{
    QVBoxLayout* analogNavLayout = new QVBoxLayout(this);
    analogNavLayout->setContentsMargins(0, 0, 0, 0);
    analogNavLayout->setSpacing(6);

    m_tabWidget = new QTabWidget(this);
    m_tabWidget->setStyleSheet(
        "QTabWidget::pane { border: 1px solid #3e3e42; background-color: #1e1e1e; }"
        "QTabBar::tab { background: #252526; color: #cccccc; border: 1px solid #3e3e42; border-bottom: none; padding: 6px 16px; font-weight: 500; min-height: 20px; }"
        "QTabBar::tab:selected { background: #1e1e1e; color: #ffffff; border-top: 2px solid #007acc; font-weight: bold; }"
        "QTabBar::tab:hover:!selected { background: #2d2d30; color: #ffffff; }"
    );

    // Sub-tab 4A: Analog Inputs
    QWidget* analogsTab = new QWidget(m_tabWidget);
    QVBoxLayout* ainLayout = new QVBoxLayout(analogsTab);
    ainLayout->setSpacing(8);
    ainLayout->setContentsMargins(8, 8, 8, 8);

    QLabel* ainNote = new QLabel("Assign aliases for physical analog inputs (%AIN):", analogsTab);
    ainNote->setStyleSheet("color: #aaaaaa; font-style: italic; font-size: 11px;");
    ainLayout->addWidget(ainNote);

    m_analogsTable = new QTableWidget(analogsTab);
    m_analogsTable->setColumnCount(2);
    m_analogsTable->setHorizontalHeaderLabels(QStringList() << "Analog Input" << "Alias");
    m_analogsTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_analogsTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_analogsTable->verticalHeader()->setVisible(false);
    m_analogsTable->setStyleSheet("QTableWidget { background-color: #252526; color: #e0e0e0; gridline-color: #3e3e42; border: 1px solid #3e3e42; }"
                                  "QHeaderView::section { background-color: #2d2d30; color: #ffffff; padding: 4px; border: 1px solid #3e3e42; }");
    ainLayout->addWidget(m_analogsTable, 1);
    m_tabWidget->addTab(analogsTab, "Analog Inputs");

    // Sub-tab 4B: Analog Outputs
    QWidget* aoutTab = new QWidget(m_tabWidget);
    QVBoxLayout* aoutLayout = new QVBoxLayout(aoutTab);
    aoutLayout->setSpacing(8);
    aoutLayout->setContentsMargins(8, 8, 8, 8);

    QLabel* aoutNote = new QLabel("Assign aliases for physical analog outputs (%AOUT / DAC channels):", aoutTab);
    aoutNote->setStyleSheet("color: #aaaaaa; font-style: italic; font-size: 11px;");
    aoutLayout->addWidget(aoutNote);

    m_analogOutputsTable = new QTableWidget(aoutTab);
    m_analogOutputsTable->setColumnCount(2);
    m_analogOutputsTable->setHorizontalHeaderLabels(QStringList() << "Analog Output" << "Alias");
    m_analogOutputsTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_analogOutputsTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_analogOutputsTable->verticalHeader()->setVisible(false);
    m_analogOutputsTable->setStyleSheet("QTableWidget { background-color: #252526; color: #e0e0e0; gridline-color: #3e3e42; border: 1px solid #3e3e42; }"
                                        "QHeaderView::section { background-color: #2d2d30; color: #ffffff; padding: 4px; border: 1px solid #3e3e42; }");
    aoutLayout->addWidget(m_analogOutputsTable, 1);
    m_tabWidget->addTab(aoutTab, "Analog Outputs");

    analogNavLayout->addWidget(m_tabWidget, 1);
}

void AnalogIoPage::populateAnalogsTable(const BoardProfile& profile)
{
    if (!m_analogsTable) return;
    m_analogsTable->setRowCount(0);
    int numAin = profile.limits().analogInputs;
    m_analogsTable->setRowCount(numAin);

    for (int i = 0; i < numAin; ++i) {
        QString addr = QString("AIN%1").arg(i);
        PinInfo pin = profile.getPinInfo(addr);

        // Col 0: Analog Input (Standard Board Name / Hardware Pin)
        QString boardName = QString("Analog %1").arg(i);
        if (!pin.pin.isEmpty() && !pin.pin.startsWith("P_AIN") && !pin.pin.startsWith("SIM_AIN")) {
            boardName = QString("%1 (%2)").arg(boardName, pin.pin);
        }
        QTableWidgetItem* chItem = new QTableWidgetItem(boardName);
        chItem->setFlags(chItem->flags() & ~Qt::ItemIsEditable);
        chItem->setTextAlignment(Qt::AlignCenter);
        m_analogsTable->setItem(i, 0, chItem);

        // Col 1: Circuit Alias (editable)
        QTableWidgetItem* aliasItem = new QTableWidgetItem(pin.alias);
        m_analogsTable->setItem(i, 1, aliasItem);
    }
}

void AnalogIoPage::populateAnalogOutputsTable(const BoardProfile& profile)
{
    if (!m_analogOutputsTable) return;
    m_analogOutputsTable->setRowCount(0);
    int numAout = profile.limits().analogOutputs;
    if (numAout <= 0) numAout = 16;
    m_analogOutputsTable->setRowCount(numAout);

    for (int i = 0; i < numAout; ++i) {
        QString addr = QString("AOUT%1").arg(i);
        PinInfo pin = profile.getPinInfo(addr);

        // Col 0: Analog Output (Standard Board Name / Hardware Pin)
        QString boardName = QString("Analog Out %1").arg(i);
        if (!pin.pin.isEmpty() && !pin.pin.startsWith("P_AOUT") && !pin.pin.startsWith("SIM_AOUT")) {
            boardName = QString("%1 (%2)").arg(boardName, pin.pin);
        }
        QTableWidgetItem* chItem = new QTableWidgetItem(boardName);
        chItem->setFlags(chItem->flags() & ~Qt::ItemIsEditable);
        chItem->setTextAlignment(Qt::AlignCenter);
        m_analogOutputsTable->setItem(i, 0, chItem);

        // Col 1: Circuit Alias (editable)
        QTableWidgetItem* aliasItem = new QTableWidgetItem(pin.alias);
        m_analogOutputsTable->setItem(i, 1, aliasItem);
    }
}

void AnalogIoPage::saveAnalogs(BoardProfile& profile)
{
    if (!m_analogsTable) return;
    if (QWidget* fw = QApplication::focusWidget()) {
        fw->clearFocus();
    }
    m_analogsTable->setCurrentCell(-1, -1);

    for (int i = 0; i < m_analogsTable->rowCount(); ++i) {
        QString addr = QString("AIN%1").arg(i);
        QTableWidgetItem* aliasItem = m_analogsTable->item(i, 1);
        QString alias = aliasItem ? aliasItem->text().trimmed() : "";
        profile.setPinAlias(addr, alias);
    }
}

void AnalogIoPage::saveAnalogOutputs(BoardProfile& profile)
{
    if (!m_analogOutputsTable) return;
    if (QWidget* fw = QApplication::focusWidget()) {
        fw->clearFocus();
    }
    m_analogOutputsTable->setCurrentCell(-1, -1);

    for (int i = 0; i < m_analogOutputsTable->rowCount(); ++i) {
        QString addr = QString("AOUT%1").arg(i);
        QTableWidgetItem* aliasItem = m_analogOutputsTable->item(i, 1);
        QString alias = aliasItem ? aliasItem->text().trimmed() : "";
        profile.setPinAlias(addr, alias);
    }
}
