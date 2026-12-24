#include "stdafx.h"
#include "BoardWindow.h"
#include "../styles/ThemeManager.h"
#include <QtWidgets/QBoxLayout>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QProgressBar>
#include <QtWidgets/QPushButton>

namespace {

QLabel* wrapped(QWidget* parent, const QString& objectName)
{
    auto* label = new QLabel(parent);
    label->setObjectName(objectName);
    label->setWordWrap(true);
    label->setTextFormat(Qt::RichText);
    label->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    return label;
}
}

BoardWindow::BoardWindow(QWidget* parent)
    : QDialog(parent)
{
    setObjectName("boardWindow");
    setWindowTitle(tr("Connect & Upload"));
    setModal(false);
    resize(560, 640);

    auto* layout = new QVBoxLayout(this);
    layout->setSpacing(10);

    // 1. The cable
    auto* connection = new QGroupBox(tr("Connection"), this);
    auto* connectionLayout = new QVBoxLayout(connection);
    auto* portRow = new QHBoxLayout;
    portRow->addWidget(new QLabel(tr("Port:"), connection));
    m_portCombo = new QComboBox(connection);
    m_portCombo->setObjectName("portCombo");
    m_portCombo->setMinimumWidth(160);
    m_portCombo->setToolTip(tr("The serial port of the board"));
    portRow->addWidget(m_portCombo, 1);
    m_refreshBtn = new QPushButton(connection);
    m_refreshBtn->setIcon(themedIcon("refresh"));
    m_refreshBtn->setToolTip(tr("Look for serial ports again"));
    m_refreshBtn->setFixedSize(28, 26);
    portRow->addWidget(m_refreshBtn);
    m_connectBtn = new QPushButton(tr("Connect"), connection);
    m_connectBtn->setObjectName("connectButton");
    m_connectBtn->setToolTip(tr("Connect to the board on this port"));
    portRow->addWidget(m_connectBtn);
    connectionLayout->addLayout(portRow);
    m_linkLabel = wrapped(connection, "linkLabel");
    connectionLayout->addWidget(m_linkLabel);
    layout->addWidget(connection);

    // 2. Is it the project's board?
    auto* board = new QGroupBox(tr("Board"), this);
    auto* boardLayout = new QVBoxLayout(board);
    auto* names = new QFormLayout;
    m_projectBoardLabel = new QLabel(board);
    m_projectBoardLabel->setObjectName("projectBoardLabel");
    m_connectedBoardLabel = new QLabel(board);
    m_connectedBoardLabel->setObjectName("connectedBoardLabel");
    m_connectedBoardLabel->setWordWrap(true);
    names->addRow(tr("This project:"), m_projectBoardLabel);
    names->addRow(tr("On the cable:"), m_connectedBoardLabel);
    boardLayout->addLayout(names);
    m_verdictLabel = wrapped(board, "verdictLabel");
    boardLayout->addWidget(m_verdictLabel);
    auto* readRow = new QHBoxLayout;
    readRow->addStretch(1);
    m_readBoardBtn = new QPushButton(tr("Read Board Again"), board);
    m_readBoardBtn->setToolTip(tr("Ask the board again what it is, and which slot it runs"));
    readRow->addWidget(m_readBoardBtn);
    boardLayout->addLayout(readRow);
    layout->addWidget(board);

    // 3. The program
    auto* program = new QGroupBox(tr("Program"), this);
    auto* programLayout = new QHBoxLayout(program);
    m_programLabel = wrapped(program, "programLabel");
    programLayout->addWidget(m_programLabel, 1);
    m_compileBtn = new QPushButton(themedIcon("compile"), tr("Compile"), program);
    m_compileBtn->setToolTip(tr("Compile the circuit (F7)"));
    connect(m_compileBtn, &QPushButton::clicked, this, &BoardWindow::compileRequested);
    programLayout->addWidget(m_compileBtn, 0, Qt::AlignTop);
    layout->addWidget(program);

    // 4. Upload, and start it as a step of its own
    auto* upload = new QGroupBox(tr("Upload"), this);
    auto* uploadLayout = new QVBoxLayout(upload);
    auto* slotRow = new QHBoxLayout;
    slotRow->addWidget(new QLabel(tr("Slot:"), upload));
    m_slotCombo = new QComboBox(upload);
    m_slotCombo->setObjectName("slotCombo");
    m_slotCombo->setToolTip(tr("The slot that the program goes to. The slot that runs can't be chosen."));
    m_slotCombo->addItem(tr("Auto (Safe Slot)"), -1);
    m_slotCombo->setMinimumWidth(170);
    slotRow->addWidget(m_slotCombo, 1);
    m_uploadBtn = new QPushButton(themedIcon("upload"), tr("Upload"), upload);
    m_uploadBtn->setObjectName("uploadButton");
    m_uploadBtn->setToolTip(tr("Compile, check, and store the program in the slot (F5). You choose whether it runs."));
    slotRow->addWidget(m_uploadBtn);
    uploadLayout->addLayout(slotRow);
    m_progress = new QProgressBar(upload);
    m_progress->setRange(0, 100);
    m_progress->setVisible(false);
    uploadLayout->addWidget(m_progress);
    m_uploadNote = wrapped(upload, "uploadNote");
    uploadLayout->addWidget(m_uploadNote);
    auto* startRow = new QHBoxLayout;
    startRow->addStretch(1);
    m_startSlotBtn = new QPushButton(tr("Start Slot"), upload);
    m_startSlotBtn->setObjectName("startSlotButton");
    m_startSlotBtn->setToolTip(tr("Let the board switch to the program in this slot. Its outputs can change at once."));
    connect(m_startSlotBtn, &QPushButton::clicked, this, [this] {
        const int slot = m_slotCombo->currentData().toInt();
        if (slot >= 0) emit startSlotRequested(slot);
    });
    startRow->addWidget(m_startSlotBtn);
    uploadLayout->addLayout(startRow);
    connect(m_slotCombo, &QComboBox::currentIndexChanged, this, [this] { updateStartButton(); });
    layout->addWidget(upload);

    // 5. The program that runs
    auto* control = new QGroupBox(tr("The Program That Runs"), this);
    auto* controlLayout = new QHBoxLayout(control);
    m_runBtn = new QPushButton(themedIcon("run"), tr("Run"), control);
    m_runBtn->setToolTip(tr("Start the program that the board runs"));
    m_stopBtn = new QPushButton(themedIcon("stop"), tr("Stop"), control);
    m_stopBtn->setToolTip(tr("Stop it. The outputs go to their safe states."));
    m_resetBtn = new QPushButton(themedIcon("reset"), tr("Reset"), control);
    m_resetBtn->setToolTip(tr("Clear the inputs, outputs and registers of the program"));
    controlLayout->addWidget(m_runBtn);
    controlLayout->addWidget(m_stopBtn);
    controlLayout->addWidget(m_resetBtn);
    controlLayout->addStretch(1);
    layout->addWidget(control);

    layout->addStretch(1);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::hide);
    layout->addWidget(buttons);

    showState(State{});
}

QString BoardWindow::list(const QStringList& items)
{
    QString html;
    for (const QString& item : items) html += "<br>&nbsp;&nbsp;•&nbsp;" + item.toHtmlEscaped();
    return html;
}

void BoardWindow::showState(const State& state)
{
    m_state = state;
    const auto& theme = ThemeManager::instance()->currentTheme();
    const QString muted = theme.textSecondary.name();
    const QString red = theme.error().name(), amber = theme.warning().name(), green = theme.success().name();
    const bool connected = state.link == BoardLink::Connected;

    // Connection
    QString link;
    switch (state.link) {
    case BoardLink::Closed:
        link = QString("<span style='color:%1'>●</span> %2").arg(muted, tr("Not connected. Choose the port of the board and click Connect."));
        break;
    case BoardLink::Waiting:
        link = QString("<span style='color:%1'>●</span> %2").arg(amber, tr("Waiting for the board on %1 to answer...").arg(state.port.toHtmlEscaped()));
        break;
    case BoardLink::Connected:
        link = QString("<span style='color:%1'>●</span> %2").arg(green, state.port.isEmpty() ? tr("Connected.") : tr("Connected on %1.").arg(state.port.toHtmlEscaped()));
        break;
    }
    m_linkLabel->setText(link);

    // Board
    m_projectBoardLabel->setText(state.projectBoard);
    if (!connected) {
        m_connectedBoardLabel->setText(QString("<span style='color:%1'>%2</span>").arg(muted, tr("Nothing yet")));
        m_verdictLabel->setText(QString("<span style='color:%1'>%2</span>").arg(muted,
            tr("When the board answers, it is compared with the board of this project.")));
    } else {
        QString details = state.connectedBoard.toHtmlEscaped();
        QStringList facts;
        if (!state.firmware.isEmpty()) facts << tr("firmware %1").arg(state.firmware.toHtmlEscaped());
        if (state.slotCount == 1) facts << tr("one slot");
        else if (state.slotCount > 1) facts << tr("%1 slots, slot %2 runs").arg(state.slotCount).arg(state.runningSlot);
        if (!facts.isEmpty()) details += QString(" <span style='color:%1'>(%2)</span>").arg(muted, facts.join(", "));
        m_connectedBoardLabel->setText(details);

        QString verdict;
        if (!state.problems.isEmpty()) {
            verdict += QString("<p style='color:%1; margin:0'><b>%2</b>%3</p>").arg(red, tr("The program can't go on this board:"), list(state.problems));
        }
        if (!state.differences.isEmpty()) {
            verdict += QString("<p style='color:%1; margin:0'><b>%2</b>%3</p>").arg(amber, tr("This may be the wrong board. Upload asks you to confirm:"), list(state.differences));
        }
        if (verdict.isEmpty()) {
            verdict = QString("<span style='color:%1'><b>%2</b></span>").arg(green, tr("It's the board of this project."));
        }
        m_verdictLabel->setText(verdict);
    }

    // Program
    QString program;
    if (!state.compiled) {
        program = QString("<span style='color:%1'>%2</span>").arg(muted, tr("Not compiled yet. Upload compiles the circuit first."));
    } else if (state.compileFailed) {
        program = QString("<span style='color:%1'><b>%2</b></span>").arg(red, tr("The last compile failed. Fix the circuit, or see the log."));
    } else if (state.outdated) {
        program = QString("<span style='color:%1'><b>* %2</b></span><br>%3").arg(amber,
            tr("The circuit has changed since the last compile. Upload compiles it again."), state.program.toHtmlEscaped());
    } else {
        program = state.program.toHtmlEscaped();
    }
    m_programLabel->setText(program);

    // Upload
    QString note;
    if (!connected) {
        note = tr("Connect a board to upload.");
    } else if (state.slotCount <= 1) {
        note = tr("This board has one slot. An upload replaces its program: the board stops for a moment, and then runs the new one.");
    } else {
        note = tr("Upload stores the program. The board keeps running slot %1 until you start another slot here.").arg(state.runningSlot);
    }
    if (connected && !state.problems.isEmpty()) note = tr("Upload is blocked until the program fits the board.");
    m_uploadNote->setText(QString("<span style='color:%1'>%2</span>").arg(muted, note.toHtmlEscaped()));
    m_uploadBtn->setEnabled(connected && state.problems.isEmpty() && !state.uploading);
    m_connectBtn->setEnabled(!state.uploading);
    updateStartButton();
}

void BoardWindow::updateStartButton()
{
    const int slot = m_slotCombo->currentData().toInt();
    const bool connected = m_state.link == BoardLink::Connected;
    const bool other = slot >= 0 && slot != m_state.runningSlot;
    m_startSlotBtn->setText(slot >= 0 ? tr("Start Slot %1").arg(slot) : tr("Start Slot"));
    m_startSlotBtn->setVisible(m_state.slotCount > 1);
    m_startSlotBtn->setEnabled(connected && other && !m_state.uploading);
    m_startSlotBtn->setToolTip(slot < 0 ? tr("Choose a slot first")
                               : tr("Let the board switch to the program in slot %1. Its outputs can change at once.").arg(slot));
}
