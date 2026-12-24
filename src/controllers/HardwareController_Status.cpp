#include "stdafx.h"
#include "HardwareController.h"
#include "ToolBarManager.h"
#include "../boards/BoardPanel.h"
#include "../comms/BoardComms.h"
#include "../models/ProjectModel.h"
#include "../utils/FormatBytes.h"
#include <QtCore/QLocale>
#include <QtGui/QAction>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>

void HardwareController::openBoardWindow()
{
    updateBoardWindow();
    m_boardWindow->show();
    m_boardWindow->raise();
    m_boardWindow->activateWindow();
}

void HardwareController::updateHardwareToolbarState(bool connected)
{
    m_boardWindow->portCombo()->setEnabled(!connected);
    m_boardWindow->readBoardButton()->setEnabled(connected);
    m_boardWindow->slotCombo()->setEnabled(connected);
    m_boardWindow->uploadButton()->setEnabled(connected);
    m_boardWindow->runButton()->setEnabled(connected);
    m_boardWindow->stopButton()->setEnabled(connected);
    m_boardWindow->resetButton()->setEnabled(connected);
    if (m_toolBars) m_toolBars->monitorAction()->setEnabled(connected);
}

void HardwareController::updateBoardStatus()
{
    if (!m_toolBars || !m_panels.board) return;
    const BoardProfile project = m_panels.board->currentProfile();
    QString state = tr("Disconnected");
    if (isConnected()) {
        const BoardProfile& connected = m_comms->lastProfile();
        state = BoardMatch::sameName(project, connected) ? tr("Connected (%1)").arg(m_comms->currentPortName())
                                                         : tr("Connected to %1 (%2)").arg(connected.name(), m_comms->currentPortName());
    } else if (m_comms && m_comms->isPortOpen()) {
        state = tr("Connecting (%1)...").arg(m_comms->currentPortName());
    }
    m_toolBars->boardStatusLabel()->setText(tr("Board: %1 | %2").arg(project.name(), state));
}

void HardwareController::updateBoardWindow()
{
    const BoardWindow::State state = boardWindowState();
    m_boardWindow->showState(state);
    if (m_toolBars) m_toolBars->boardButton()->setText(boardButtonText(state));
}

BoardWindow::State HardwareController::boardWindowState() const
{
    BoardWindow::State state;
    const BoardProfile project = m_panels.board ? m_panels.board->currentProfile() : BoardProfile();
    state.projectBoard = project.name();
    if (m_comms) {
        state.port = m_comms->currentPortName();
        state.link = m_comms->isConnected() ? BoardLink::Connected
                   : m_comms->isPortOpen() ? BoardLink::Waiting
                   : BoardLink::Closed;
        state.uploading = m_comms->isUploading();
    }

    const CompileStats stats = m_projectModel ? m_projectModel->compileStats() : CompileStats();
    const bool hasProgram = stats.valid && stats.succeeded;
    state.compiled = stats.valid;
    state.compileFailed = stats.valid && !stats.succeeded;
    state.outdated = m_panels.board && m_panels.board->statisticsOutdated();
    if (hasProgram) {
        state.program = tr("Compiled %1 for %2: %3 instructions, %4, CRC 0x%5.")
                            .arg(QLocale().toString(stats.compiledAt, QLocale::ShortFormat), stats.boardName)
                            .arg(stats.instructions)
                            .arg(LogicElements::formatBytes(stats.programBytes))
                            .arg(QString("%1").arg(stats.crc32, 8, 16, QChar('0')).toUpper());
    }

    if (state.link == BoardLink::Connected) {
        const BoardProfile& connected = m_comms->lastProfile();
        state.connectedBoard = connected.name();
        state.firmware = connected.firmwareVersion();
        state.slotCount = qMax(1, connected.limits().configSlots);
        state.runningSlot = connected.activeSlot();
        const BoardMatch match = BoardMatch::compare(project, connected);
        state.problems = match.problems;
        state.differences = match.differences;
        if (hasProgram) state.problems << shortages(stats, connected.limits());
    }
    return state;
}

/** What the last compile needs, against what the board says it has */
QStringList HardwareController::shortages(const CompileStats& program, const BoardLimits& board)
{
    QStringList found;
    const auto needs = [&found](int used, int has, const QString& what) {
        if (has >= 0 && used > has) found << tr("The program uses %1 %2. The board has %3.").arg(used).arg(what).arg(has);
    };
    needs(program.din, board.digitalInputs, tr("digital inputs"));
    needs(program.dout, board.digitalOutputs, tr("digital outputs"));
    needs(program.ain, board.analogInputs, tr("analog inputs"));
    if (board.slotSizeBytes > 0 && program.programBytes > board.slotSizeBytes) {
        found << tr("The program has %1. A slot of the board holds %2.")
                     .arg(LogicElements::formatBytes(program.programBytes), LogicElements::formatBytes(board.slotSizeBytes));
    }
    if (board.workspaceBytes > 0 && program.workspaceBytes > board.workspaceBytes) {
        found << tr("The program needs %1 of memory. The board has %2.")
                     .arg(LogicElements::formatBytes(program.workspaceBytes), LogicElements::formatBytes(board.workspaceBytes));
    }
    return found;
}

QString HardwareController::boardButtonText(const BoardWindow::State& state)
{
    if (state.link == BoardLink::Closed) return tr("Connect && Upload");
    if (state.link == BoardLink::Waiting) return tr("Connecting on %1...").arg(state.port);
    const QString text = state.port.isEmpty() ? state.connectedBoard : tr("%1 on %2").arg(state.connectedBoard, state.port);
    const bool warn = !state.problems.isEmpty() || !state.differences.isEmpty();
    return warn ? "\u26a0 " + text : text;
}
