#include "stdafx.h"
#include "LogicElementsIDE.h"
#include "src/controllers/CompilationController.h"
#include "src/controllers/HardwareController.h"
#include "src/comms/BoardComms.h"
#include "src/boards/BoardPanel.h"
#include "src/boards/BoardMatch.h"
#include "src/models/ProjectModel.h"
#include "src/panels/ConsolePanel.h"
#include "src/dialogs/BoardWindow.h"
#include "src/utils/FormatBytes.h"
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>

void LogicElementsIDE::compileCircuit()
{
    if (m_compilationController) {
        CompileResult res = m_compilationController->compileCircuit();
        m_latestBinary = m_compilationController->latestBinary();
        m_latestCHeader = m_compilationController->latestCHeader();
    }
    updateBoardWindow();
}

void LogicElementsIDE::openBoardWindow()
{
    if (!m_boardWindow) return;
    updateBoardWindow();
    m_boardWindow->show();
    m_boardWindow->raise();
    m_boardWindow->activateWindow();
}

void LogicElementsIDE::startSlot(int slot)
{
    if (!m_comms || !m_comms->isConnected()) {
        if (m_consolePanel) m_consolePanel->logWarning(tr("Can't start a slot: no board is connected."));
        return;
    }
    const int running = m_comms->lastProfile().activeSlot();
    QWidget* parent = m_boardWindow && m_boardWindow->isVisible() ? static_cast<QWidget*>(m_boardWindow) : this;
    QMessageBox box(parent);
    box.setObjectName("startSlotDialog");
    box.setWindowTitle(tr("Start Slot %1").arg(slot));
    box.setIcon(QMessageBox::Warning);
    box.setText(tr("Start the program in slot %1?").arg(slot));
    box.setInformativeText(tr("The board stops the program in slot %1 and runs the one in slot %2 at once. Its outputs can change.")
                               .arg(running).arg(slot));
    QPushButton* start = box.addButton(tr("Start Slot %1").arg(slot), QMessageBox::AcceptRole);
    QPushButton* cancel = box.addButton(QMessageBox::Cancel);
    box.setDefaultButton(cancel);
    box.setEscapeButton(cancel);
    box.exec();
    if (box.clickedButton() != start) return;
    if (m_consolePanel) m_consolePanel->logInfo(tr("Asking the board to start the program in slot %1...").arg(slot));
    m_comms->activateSlot(static_cast<quint8>(slot));
}

void LogicElementsIDE::updateBoardWindow()
{
    if (!m_boardWindow && !m_boardButton) return;
    BoardWindow::State state;
    const BoardProfile project = m_boardPanel ? m_boardPanel->currentProfile() : BoardProfile();
    state.projectBoard = project.name();
    if (m_comms) {
        state.port = m_comms->currentPortName();
        state.link = m_comms->isConnected() ? BoardLink::Connected
                   : m_comms->isPortOpen() ? BoardLink::Waiting
                   : BoardLink::Closed;
        state.uploading = m_comms->isUploading();
    }

    const CompileStats stats = m_projectModel ? m_projectModel->compileStats() : CompileStats();
    state.compiled = stats.valid;
    state.compileFailed = stats.valid && !stats.succeeded;
    state.outdated = m_boardPanel && m_boardPanel->statisticsOutdated();
    if (stats.valid && stats.succeeded) {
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

        // What the last compile needs, against what the board says it has
        if (stats.valid && stats.succeeded) {
            const BoardLimits limits = connected.limits();
            const auto needs = [&](int used, int has, const QString& what) {
                if (has >= 0 && used > has) state.problems << tr("The program uses %1 %2. The board has %3.").arg(used).arg(what).arg(has);
            };
            needs(stats.din, limits.digitalInputs, tr("digital inputs"));
            needs(stats.dout, limits.digitalOutputs, tr("digital outputs"));
            needs(stats.ain, limits.analogInputs, tr("analog inputs"));
            if (limits.slotSizeBytes > 0 && stats.programBytes > limits.slotSizeBytes) {
                state.problems << tr("The program has %1. A slot of the board holds %2.")
                                      .arg(LogicElements::formatBytes(stats.programBytes), LogicElements::formatBytes(limits.slotSizeBytes));
            }
            if (limits.workspaceBytes > 0 && stats.workspaceBytes > limits.workspaceBytes) {
                state.problems << tr("The program needs %1 of memory. The board has %2.")
                                      .arg(LogicElements::formatBytes(stats.workspaceBytes), LogicElements::formatBytes(limits.workspaceBytes));
            }
        }
    }
    if (m_boardWindow) m_boardWindow->showState(state);

    if (m_boardButton) {
        QString text;
        switch (state.link) {
        case BoardLink::Closed: text = tr("Connect && Upload"); break;
        case BoardLink::Waiting: text = tr("Connecting on %1...").arg(state.port); break;
        case BoardLink::Connected:
            text = state.port.isEmpty() ? state.connectedBoard : tr("%1 on %2").arg(state.connectedBoard, state.port);
            if (!state.problems.isEmpty() || !state.differences.isEmpty()) text = "\u26a0 " + text;
            break;
        }
        m_boardButton->setText(text);
    }
}

void LogicElementsIDE::uploadCircuit()
{
    if (m_hardwareController) {
        m_hardwareController->uploadCircuit();
    }
}

void LogicElementsIDE::onRefreshPortsClicked()
{
    if (m_hardwareController) {
        m_hardwareController->refreshPorts();
    }
}

void LogicElementsIDE::onConnectClicked()
{
    if (m_hardwareController) {
        m_hardwareController->connectOrDisconnect();
    }
}

void LogicElementsIDE::onQueryBoardClicked()
{
    if (m_hardwareController) {
        m_hardwareController->queryBoard();
    }
}

void LogicElementsIDE::onRunClicked()
{
    if (m_hardwareController) {
        m_hardwareController->runPLC();
    }
}

void LogicElementsIDE::onStopClicked()
{
    if (m_hardwareController) {
        m_hardwareController->stopPLC();
    }
}

void LogicElementsIDE::onResetClicked()
{
    if (m_hardwareController) {
        m_hardwareController->resetPLC();
    }
}

void LogicElementsIDE::onToggleLiveMonitoring(bool checked)
{
    if (m_hardwareController) {
        m_hardwareController->toggleLiveMonitoring(checked);
    }
}

void LogicElementsIDE::onSendTerminalCommand()
{
    if (m_hardwareController) {
        m_hardwareController->sendTerminalCommand();
    }
}

void LogicElementsIDE::runSilSimulation()
{
    if (m_hardwareController) {
        m_hardwareController->runSilSimulation();
    }
}

void LogicElementsIDE::onCommsConnected(const QString& port)
{
    if (m_hardwareController) {
        m_hardwareController->onCommsConnected(port);
    }
}

void LogicElementsIDE::onCommsDisconnected()
{
    if (m_hardwareController) {
        m_hardwareController->onCommsDisconnected();
    }
}

void LogicElementsIDE::onCommsError(const QString& error)
{
    if (m_hardwareController) {
        m_hardwareController->onCommsError(error);
    }
}

void LogicElementsIDE::onCapsReceived(const BoardProfile& profile)
{
    if (m_hardwareController) {
        m_hardwareController->onCapsReceived(profile);
    }
    updateBoardWindow();
}

void LogicElementsIDE::onUploadProgress(int percent, const QString& message)
{
    if (m_hardwareController) {
        m_hardwareController->onUploadProgress(percent, message);
    }
    if (percent == 0 && m_boardWindow && !m_boardWindow->state().uploading) updateBoardWindow();
}

void LogicElementsIDE::onUploadFinished(bool success, const QString& message)
{
    if (m_hardwareController) {
        m_hardwareController->onUploadFinished(success, message);
    }
}

void LogicElementsIDE::onProcessImageUpdated(const QByteArray& din, const QByteArray& dout, const QByteArray& boolRegs)
{
    if (m_hardwareController) {
        m_hardwareController->setCurrentScene(m_currentScene);
        m_hardwareController->onProcessImageUpdated(din, dout, boolRegs);
    }
}

void LogicElementsIDE::onCliOutputReceived(const QString& text)
{
    if (m_hardwareController) {
        m_hardwareController->onCliOutputReceived(text);
    }
}

