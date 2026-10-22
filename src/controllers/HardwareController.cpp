#include "stdafx.h"
#include "HardwareController.h"
#include "CompilationController.h"
#include "../comms/BoardComms.h"
#include "../boards/BoardPanel.h"
#include "../panels/ConsolePanel.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../nodes/NodeBase.h"
#include "../nodes/NodePin.h"
#include "../styles/ThemeManager.h"
#include <QtWidgets/QWidget>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QProgressBar>
#include <QtWidgets/QLabel>
#include <QtWidgets/QTextEdit>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QApplication>
#include <QtGui/QAction>
#include <QtGui/QTextCursor>
#include <QtCore/QProcess>
#include <QtCore/QDir>
#include <QtCore/QFile>

HardwareController::HardwareController(QWidget* window, QObject* parent)
    : QObject(parent)
    , m_parentWindow(window)
{
}

void HardwareController::setContext(BoardComms* comms,
                                    BoardPanel* boardPanel,
                                    ConsolePanel* consolePanel,
                                    CompilationController* compilationController,
                                    QComboBox* portCombo,
                                    QComboBox* slotCombo,
                                    QPushButton* connectBtn,
                                    QPushButton* queryBoardBtn,
                                    QPushButton* uploadBtn,
                                    QPushButton* runBtn,
                                    QPushButton* stopBtn,
                                    QPushButton* resetBtn,
                                    QAction* monitorAction,
                                    QProgressBar* uploadProgressBar,
                                    QLabel* boardStatusLabel,
                                    QLabel* statusLabel,
                                    QTextEdit* terminalOutput,
                                    QLineEdit* terminalInput)
{
    m_comms = comms;
    m_boardPanel = boardPanel;
    m_consolePanel = consolePanel;
    m_compilationController = compilationController;
    m_portCombo = portCombo;
    m_slotCombo = slotCombo;
    m_connectBtn = connectBtn;
    m_queryBoardBtn = queryBoardBtn;
    m_uploadBtn = uploadBtn;
    m_runBtn = runBtn;
    m_stopBtn = stopBtn;
    m_resetBtn = resetBtn;
    m_monitorAction = monitorAction;
    m_uploadProgressBar = uploadProgressBar;
    m_boardStatusLabel = boardStatusLabel;
    m_statusLabel = statusLabel;
    m_terminalOutput = terminalOutput;
    m_terminalInput = terminalInput;
}

void HardwareController::updateHardwareToolbarState(bool connected)
{
    if (m_portCombo) m_portCombo->setEnabled(!connected);
    if (m_queryBoardBtn) m_queryBoardBtn->setEnabled(connected);
    if (m_uploadBtn) m_uploadBtn->setEnabled(connected);
    if (m_runBtn) m_runBtn->setEnabled(connected);
    if (m_stopBtn) m_stopBtn->setEnabled(connected);
    if (m_resetBtn) m_resetBtn->setEnabled(connected);
    if (m_monitorAction) m_monitorAction->setEnabled(connected);
}

void HardwareController::refreshPorts()
{
    if (!m_portCombo) return;
    m_portCombo->clear();
    if (qApp && (qApp->arguments().contains("--test") || qApp->arguments().contains("-t") || qApp->arguments().contains("--self-test"))) {
        m_portCombo->addItem("No COM ports");
        return;
    }
    QStringList ports = BoardComms::availablePorts();
    if (ports.isEmpty()) {
        m_portCombo->addItem("No COM ports");
    } else {
        for (const QString& p : ports) {
            m_portCombo->addItem(p);
        }
    }
}

void HardwareController::connectOrDisconnect()
{
    if (!m_comms) return;
    if (m_comms->isConnected()) {
        m_comms->disconnectFromPort();
    } else {
        if (!m_portCombo) return;
        QString port = m_portCombo->currentText();
        if (port.isEmpty() || port.contains("No COM")) {
            if (m_parentWindow) QMessageBox::information(m_parentWindow, "Connect", "No serial port available.");
            return;
        }
        m_comms->connectToPort(port, 115200);
    }
}

void HardwareController::queryBoard()
{
    if (!m_comms || !m_comms->isConnected()) {
        if (m_consolePanel) m_consolePanel->logWarning("Cannot query board: Not connected.");
        return;
    }
    if (m_consolePanel) m_consolePanel->logInfo("Querying board capabilities over UART (LE_CMD_GET_CAPS)...");
    m_comms->queryCapabilities();
}

void HardwareController::runPLC()
{
    if (m_comms && m_comms->isConnected()) {
        m_comms->startPLC();
        if (m_consolePanel) m_consolePanel->logInfo("Sent RUN command to PLC scan loop.");
    }
}

void HardwareController::stopPLC()
{
    if (m_comms && m_comms->isConnected()) {
        m_comms->stopPLC();
        if (m_consolePanel) m_consolePanel->logInfo("Sent STOP command to PLC scan loop.");
    }
}

void HardwareController::resetPLC()
{
    if (m_comms && m_comms->isConnected()) {
        m_comms->resetPLC();
        if (m_consolePanel) m_consolePanel->logInfo("Sent RESET command to clear process image.");
    }
}

void HardwareController::toggleLiveMonitoring(bool enabled)
{
    if (!m_comms) return;
    if (enabled && !m_comms->isConnected()) {
        if (m_parentWindow) QMessageBox::information(m_parentWindow, "Telemetry", "Connect to microcontroller first to stream live telemetry.");
        if (m_monitorAction) m_monitorAction->setChecked(false);
        return;
    }
    m_comms->setLiveMonitoringEnabled(enabled, 100);
    if (m_consolePanel) m_consolePanel->logInfo(enabled ? "Live telemetry monitoring STARTED." : "Live telemetry monitoring STOPPED.");
}

void HardwareController::sendTerminalCommand()
{
    if (!m_terminalInput || !m_comms) return;
    QString cmd = m_terminalInput->text().trimmed();
    if (cmd.isEmpty()) return;

    m_comms->sendCliCommand(cmd);
    m_terminalInput->clear();
}

int HardwareController::resolveTargetSlot(int requestedSlot) const
{
    int activeSlot = -1;
    int numSlots = 2;
    if (m_boardPanel) {
        activeSlot = m_boardPanel->currentProfile().activeSlot();
        numSlots = m_boardPanel->currentProfile().limits().configSlots;
    } else if (m_comms) {
        activeSlot = m_comms->lastProfile().activeSlot();
        numSlots = m_comms->lastProfile().limits().configSlots;
    }
    if (numSlots <= 0) numSlots = 1;

    if (requestedSlot >= 0) {
        return requestedSlot;
    }

    // Auto mode (-1): Select a safe non-running slot if multiple slots exist
    if (numSlots > 1) {
        return (activeSlot >= 0) ? ((activeSlot + 1) % numSlots) : 1;
    }
    return (activeSlot >= 0) ? activeSlot : 0;
}

bool HardwareController::isTargetSlotRunning(int requestedSlot) const
{
    int activeSlot = -1;
    if (m_boardPanel) {
        activeSlot = m_boardPanel->currentProfile().activeSlot();
    } else if (m_comms) {
        activeSlot = m_comms->lastProfile().activeSlot();
    }
    if (activeSlot < 0) return false;
    return (resolveTargetSlot(requestedSlot) == activeSlot);
}

void HardwareController::uploadCircuit()
{
    if (!m_comms || !m_comms->isConnected()) {
        if (m_parentWindow) QMessageBox::warning(m_parentWindow, "Upload", "Target microcontroller is not connected. Please select a serial port and connect first.");
        return;
    }

    if (!m_compilationController) return;
    m_compilationController->compileCircuit();
    const QByteArray& binary = m_compilationController->latestBinary();
    if (binary.isEmpty()) {
        if (m_consolePanel) m_consolePanel->logError("Upload aborted: compile produced no binary.");
        return;
    }

    int targetSlot = -1;
    if (m_slotCombo) {
        targetSlot = m_slotCombo->currentData().toInt();
    }

    // Prevent immediate upload to a slot that is currently running:
    // Warn the user and require explicit confirmation via OK or Cancel.
    int resolvedSlot = resolveTargetSlot(targetSlot);
    if (isTargetSlotRunning(targetSlot)) {
        if (m_parentWindow) {
            QMessageBox::StandardButton reply = QMessageBox::warning(
                m_parentWindow,
                tr("Warning: Upload to Running Slot"),
                QString(tr("Slot %1 is currently running on the microcontroller.\n\n"
                           "Uploading to a running slot will overwrite the active configuration and stop execution.\n\n"
                           "Click OK to proceed with uploading to Slot %1, or Cancel to abort."))
                    .arg(resolvedSlot),
                QMessageBox::Ok | QMessageBox::Cancel,
                QMessageBox::Cancel
            );
            if (reply != QMessageBox::Ok) {
                if (m_consolePanel) {
                    m_consolePanel->logWarning(QString(tr("Upload cancelled by user: Slot %1 is currently running.")).arg(resolvedSlot));
                }
                return;
            }
        } else {
            // Non-interactive context: prevent immediate upload to running slot without confirmation
            if (m_consolePanel) {
                m_consolePanel->logWarning(QString(tr("Upload aborted: Slot %1 is currently running and confirmation is unavailable.")).arg(resolvedSlot));
            }
            return;
        }

        if (m_consolePanel) {
            m_consolePanel->logInfo(QString(tr("User confirmed upload to running Slot %1. Stopping PLC and uploading...")).arg(resolvedSlot));
        }
        m_comms->stopPLC();
        targetSlot = resolvedSlot;
    }

    if (m_uploadProgressBar) {
        m_uploadProgressBar->setValue(0);
        m_uploadProgressBar->setVisible(true);
    }
    m_comms->uploadProgram(binary, targetSlot);
}

void HardwareController::runSilSimulation()
{
    if (!m_compilationController) return;
    m_compilationController->compileCircuit();
    const QByteArray& binary = m_compilationController->latestBinary();
    if (binary.isEmpty()) {
        if (m_consolePanel) m_consolePanel->logError("SIL Simulation aborted: circuit compilation failed or produced no binary.");
        return;
    }

    QString cliPath = BoardComms::findCliExecutable();
    if (cliPath.isEmpty() || !QFile::exists(cliPath)) {
        if (m_consolePanel) m_consolePanel->logError("SIL Simulation aborted: canonical LogicElements CLI 'le.exe' not found.");
        return;
    }

    QString tempBinPath = QDir::temp().filePath("le_sil_sim.lebin");
    QFile f(tempBinPath);
    if (!f.open(QIODevice::WriteOnly)) {
        if (m_consolePanel) m_consolePanel->logError(QString("SIL Simulation aborted: cannot write temporary binary '%1'.").arg(tempBinPath));
        return;
    }
    f.write(binary);
    f.close();

    if (m_consolePanel) {
        m_consolePanel->logInfo(QString("Starting Software-In-The-Loop (SIL) Desktop Simulation (50 cycles)..."));
    }

    QProcess* proc = new QProcess(this);
    connect(proc, &QProcess::readyReadStandardOutput, this, [this, proc]() {
        QString out = QString::fromUtf8(proc->readAllStandardOutput());
        QStringList lines = out.split('\n', Qt::SkipEmptyParts);
        for (const QString& line : lines) {
            if (m_consolePanel) m_consolePanel->logInfo(QString("[SIL Sim] %1").arg(line.trimmed()));
        }
    });
    connect(proc, &QProcess::readyReadStandardError, this, [this, proc]() {
        QString err = QString::fromUtf8(proc->readAllStandardError());
        QStringList lines = err.split('\n', Qt::SkipEmptyParts);
        for (const QString& line : lines) {
            if (m_consolePanel) m_consolePanel->logError(QString("[SIL Sim] %1").arg(line.trimmed()));
        }
    });
    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this, [this, proc, tempBinPath](int exitCode) {
        if (exitCode == 0) {
            if (m_consolePanel) m_consolePanel->logInfo("Software-In-The-Loop (SIL) simulation completed successfully.");
        } else {
            if (m_consolePanel) m_consolePanel->logWarning(QString("Software-In-The-Loop (SIL) simulation exited with code %1.").arg(exitCode));
        }
        QFile::remove(tempBinPath);
        proc->deleteLater();
    });

    QStringList args;
    args << "sim" << tempBinPath << "50";
    proc->setWorkingDirectory(QFileInfo(cliPath).absolutePath());
    proc->start(cliPath, args);
}

void HardwareController::onCommsConnected(const QString& port)
{
    updateHardwareToolbarState(true);
    if (m_connectBtn) {
        m_connectBtn->setText("Disconnect");
        const auto& theme = ThemeManager::instance()->currentTheme();
        m_connectBtn->setStyleSheet(QString("background-color: %1; color: %2; border: 1px solid %3; font-weight: bold;")
            .arg(theme.surfaceVariantBg.name(), theme.textPrimary.name(), theme.primaryAccent.name()));
    }
    if (m_boardStatusLabel && m_boardPanel) {
        m_boardStatusLabel->setText(QString("Board: %1 | Connected (%2)").arg(m_boardPanel->currentProfile().name(), port));
    }
    if (m_consolePanel) {
        m_consolePanel->logInfo(QString("Connected to target device on %1 @ 115200 baud.").arg(port));
    }
}

void HardwareController::onCommsDisconnected()
{
    updateHardwareToolbarState(false);
    if (m_connectBtn) {
        m_connectBtn->setText("Connect");
        m_connectBtn->setStyleSheet("");
    }
    if (m_monitorAction) {
        m_monitorAction->setChecked(false);
    }
    if (m_boardStatusLabel && m_boardPanel) {
        m_boardStatusLabel->setText(QString("Board: %1 | Disconnected").arg(m_boardPanel->currentProfile().name()));
    }
    if (m_consolePanel) {
        m_consolePanel->logInfo("Serial port disconnected.");
    }
}

void HardwareController::onCommsError(const QString& error)
{
    if (m_consolePanel) {
        m_consolePanel->logError(QString("Serial Comms Error: %1").arg(error));
    }
}

void HardwareController::onCapsReceived(const BoardProfile& profile)
{
    if (m_boardPanel) {
        m_boardPanel->showDiscoveredBoard(profile);
    }
    emit customNodesSyncRequested(profile);

    // Update target slot selector in Hardware Toolbar
    if (m_slotCombo) {
        int currentChoice = m_slotCombo->currentData().toInt();
        m_slotCombo->blockSignals(true);
        m_slotCombo->clear();
        m_slotCombo->addItem("Auto (Safe Slot)", -1);

        int numSlots = profile.limits().configSlots;
        if (numSlots <= 0) numSlots = 2;
        int active = profile.activeSlot();

        for (int i = 0; i < numSlots; ++i) {
            if (i == active) {
                m_slotCombo->addItem(QString("Slot %1 (Active)").arg(i), i);
            } else {
                m_slotCombo->addItem(QString("Slot %1").arg(i), i);
            }
        }

        int idx = m_slotCombo->findData(currentChoice);
        if (idx >= 0) {
            m_slotCombo->setCurrentIndex(idx);
        } else {
            m_slotCombo->setCurrentIndex(0);
        }
        m_slotCombo->blockSignals(false);
    }

    if (m_consolePanel) {
        m_consolePanel->logInfo(QString("Discovered target hardware on serial: %1 (v%2, DIN:%3, DOUT:%4, AIN:%5, Floats:%6, Active Slot:%7)")
                                .arg(profile.name()).arg(profile.firmwareVersion())
                                .arg(profile.limits().digitalInputs).arg(profile.limits().digitalOutputs)
                                .arg(profile.limits().analogInputs).arg(profile.limits().floats)
                                .arg(profile.activeSlot()));
    }
}

void HardwareController::onUploadProgress(int percent, const QString& message)
{
    if (m_uploadProgressBar) {
        m_uploadProgressBar->setValue(percent);
    }
    if (m_statusLabel) {
        m_statusLabel->setText(message);
    }
    if (m_consolePanel) {
        m_consolePanel->logInfo(message);
    }
}

void HardwareController::onUploadFinished(bool success, const QString& message)
{
    if (m_uploadProgressBar) {
        m_uploadProgressBar->setVisible(false);
    }
    if (m_consolePanel) {
        if (success) {
            m_consolePanel->logInfo(QString("[SUCCESS] %1").arg(message));
        } else {
            m_consolePanel->logError(QString("[FAILED] %1").arg(message));
        }
    }
    if (m_parentWindow && m_parentWindow->isVisible()) {
        if (success) {
            QMessageBox::information(m_parentWindow, "Upload Complete", message);
        } else {
            QMessageBox::critical(m_parentWindow, "Upload Error", message);
        }
    }
}

void HardwareController::onProcessImageUpdated(const QByteArray& din, const QByteArray& dout, const QByteArray& boolRegs)
{
    if (!m_currentScene) return;

    for (QGraphicsItem* item : m_currentScene->items()) {
        NodeBase* node = dynamic_cast<NodeBase*>(item);
        if (!node) continue;
        QString type = node->nodeType().toUpper();

        if (type == "INPUT" || type == "DIGITALINPUT") {
            QString addr = node->getProperty("address").toString().trimmed();
            while (addr.startsWith('%')) addr = addr.mid(1).trimmed();
            int idx = -1;
            if (addr.startsWith("I", Qt::CaseInsensitive) && addr.length() > 1 && addr[1].isDigit()) {
                idx = addr.mid(1).toInt();
            } else if (addr.startsWith("Input ", Qt::CaseInsensitive)) {
                idx = addr.mid(6).trimmed().split(' ').first().toInt();
            } else if (addr.startsWith("DIN", Qt::CaseInsensitive)) {
                idx = addr.mid(3).toInt();
            }
            if (idx >= 0) {
                int byteIdx = idx / 8;
                int bitIdx = idx % 8;
                if (byteIdx < din.size()) {
                    bool active = (din.at(byteIdx) & (1 << bitIdx)) != 0;
                    NodePin* outPin = node->getPinByName("Out", PinType::Output);
                    if (outPin) outPin->setSignalActive(active);
                }
            }
        } else if (type == "OUTPUT" || type == "DIGITALOUTPUT") {
            QString addr = node->getProperty("address").toString().trimmed();
            while (addr.startsWith('%')) addr = addr.mid(1).trimmed();
            int idx = -1;
            if (addr.startsWith("Q", Qt::CaseInsensitive) && addr.length() > 1 && addr[1].isDigit()) {
                idx = addr.mid(1).toInt();
            } else if (addr.startsWith("Output ", Qt::CaseInsensitive)) {
                idx = addr.mid(7).trimmed().split(' ').first().toInt();
            } else if (addr.startsWith("DOUT", Qt::CaseInsensitive)) {
                idx = addr.mid(4).toInt();
            }
            if (idx >= 0) {
                int byteIdx = idx / 8;
                int bitIdx = idx % 8;
                if (byteIdx < dout.size()) {
                    bool active = (dout.at(byteIdx) & (1 << bitIdx)) != 0;
                    NodePin* inPin = node->getPinByName("In", PinType::Input);
                    if (inPin) inPin->setSignalActive(active);
                }
            }
        } else if (type == "BOOLREGISTER") {
            QString addr = node->getProperty("address").toString().trimmed();
            while (addr.startsWith('%')) addr = addr.mid(1).trimmed();
            int idx = -1;
            if (addr.startsWith("M", Qt::CaseInsensitive) && addr.length() > 1 && addr[1].isDigit()) {
                idx = addr.mid(1).toInt();
            } else if (addr.startsWith("Bool Reg ", Qt::CaseInsensitive)) {
                idx = addr.mid(9).trimmed().split(' ').first().toInt();
            } else if (addr.startsWith("BOOL", Qt::CaseInsensitive)) {
                idx = addr.mid(4).toInt();
            } else if (!addr.isEmpty() && addr[0].isDigit()) {
                idx = addr.toInt();
            }
            if (idx >= 0) {
                int byteIdx = idx / 8;
                int bitIdx = idx % 8;
                if (byteIdx < boolRegs.size()) {
                    bool active = (boolRegs.at(byteIdx) & (1 << bitIdx)) != 0;
                    NodePin* outPin = node->getPinByName("Out", PinType::Output);
                    if (outPin) outPin->setSignalActive(active);
                }
            }
        }
    }
}

void HardwareController::onCliOutputReceived(const QString& text)
{
    if (m_terminalOutput) {
        if (text == "\b") {
            QTextCursor cur = m_terminalOutput->textCursor();
            cur.deletePreviousChar();
            m_terminalOutput->setTextCursor(cur);
        } else {
            m_terminalOutput->moveCursor(QTextCursor::End);
            m_terminalOutput->insertPlainText(text);
            m_terminalOutput->ensureCursorVisible();
        }
    }
}
