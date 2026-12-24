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
#include "le_addr.h"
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
    if (m_slotCombo) m_slotCombo->setEnabled(connected);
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
        m_portCombo->addItem("No serial ports");
        return;
    }
    QStringList ports = BoardComms::availablePorts();
    if (ports.isEmpty()) {
        m_portCombo->addItem("No serial ports");
    } else {
        for (const QString& p : ports) {
            m_portCombo->addItem(p, p);
        }
    }
}

void HardwareController::connectOrDisconnect()
{
    if (!m_comms) return;
    if (m_comms->isPortOpen()) { // also while it waits for an answer
        m_comms->disconnectFromPort();
    } else {
        if (!m_portCombo) return;
        const QString port = m_portCombo->currentData().toString();
        if (port.isEmpty()) {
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

void HardwareController::pulseOutput(const QString& address, float seconds)
{
    if (!m_comms || !m_consolePanel) return;
    PinKind kind;
    int channel = 0;
    if (!BoardProfile::parsePinAddress(address, &kind, &channel) || kind != PinKind::DigitalOutput) {
        m_consolePanel->logWarning(tr("Pulse not sent: '%1' isn't a digital output.").arg(address));
        return;
    }
    if (!m_comms->isConnected()) {
        m_consolePanel->logWarning(tr("Pulse not sent: no board is connected."));
        return;
    }
    const QString output = BoardProfile::pinAddress(kind, channel);
    if (!confirmPulse(output, seconds)) return;
    if (!m_comms->isConnected()) return; // the cable can come off while the question is open
    m_comms->pulseRegister(LE_ADDR_MAKE_DOUT(static_cast<quint16>(channel)), static_cast<quint32>(seconds * 1000.0f));
    m_consolePanel->logInfo(tr("Sent a pulse of %1 s to %2.").arg(seconds).arg(output));
}

bool HardwareController::confirmPulse(const QString& output, float seconds) const
{
    QMessageBox box(m_parentWindow);
    box.setObjectName("pulseDialog");
    box.setWindowTitle(tr("Pulse"));
    box.setIcon(QMessageBox::Warning);
    box.setText(tr("Turn on %1 of the board for %2 s?").arg(output).arg(seconds));
    box.setInformativeText(tr("The output goes on at once, whatever the running program says, and past every interlock in it. "
                              "Make sure that whatever it switches may move or trip.") + "\n\n" +
                           tr("Stopping the program ends the pulse."));
    QPushButton* pulse = box.addButton(tr("Pulse"), QMessageBox::AcceptRole);
    QPushButton* cancel = box.addButton(QMessageBox::Cancel);
    box.setDefaultButton(cancel);
    box.setEscapeButton(cancel);
    box.exec();
    return box.clickedButton() == pulse;
}

void HardwareController::onPulseRefused()
{
    if (m_consolePanel) m_consolePanel->logWarning(tr("The board refused the pulse. Its program has to run, because a stopped one keeps its outputs as they are."));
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
    if (requestedSlot >= 0) return requestedSlot;
    return BoardComms::safeSlot(m_comms ? m_comms->lastProfile() : BoardProfile());
}

bool HardwareController::isTargetSlotRunning(int requestedSlot) const
{
    // Only the connected board knows which slot runs. The one in the config of the project means nothing.
    return m_comms && m_comms->isConnected() && resolveTargetSlot(requestedSlot) == m_comms->lastProfile().activeSlot();
}

void HardwareController::updateBoardStatus()
{
    if (!m_boardStatusLabel || !m_boardPanel) return;
    QString state = tr("Disconnected");
    if (m_comms && m_comms->isConnected()) {
        const BoardProfile& connected = m_comms->lastProfile();
        state = BoardMatch::sameName(m_boardPanel->currentProfile(), connected)
            ? tr("Connected (%1)").arg(m_comms->currentPortName())
            : tr("Connected to %1 (%2)").arg(connected.name(), m_comms->currentPortName());
    } else if (m_comms && m_comms->isPortOpen()) {
        state = tr("Connecting (%1)...").arg(m_comms->currentPortName());
    }
    m_boardStatusLabel->setText(tr("Board: %1 | %2").arg(m_boardPanel->currentProfile().name(), state));
}

// Note: uploadCircuit() and runSilSimulation() are implemented in HardwareController_Upload.cpp.

void HardwareController::onCommsConnecting(const QString& port)
{
    if (m_portCombo) m_portCombo->setEnabled(false);
    if (m_connectBtn) {
        m_connectBtn->setText(tr("Cancel"));
        m_connectBtn->setToolTip(tr("Stop waiting for an answer"));
    }
    updateBoardStatus();
    if (m_consolePanel) m_consolePanel->logInfo(tr("Opened %1. Waiting for the board to answer...").arg(port));
}

void HardwareController::onNoAnswer(const QString& port)
{
    const QString message = tr("Nothing on %1 answered as a LogicElements board.").arg(port);
    if (m_consolePanel) m_consolePanel->logError(message);
    if (m_parentWindow && m_parentWindow->isVisible()) {
        QMessageBox::warning(m_parentWindow, tr("Connect"),
                             message + tr("\n\nCheck that this is the right port, that the board has power, and that it has the LogicElements firmware."));
    }
}

void HardwareController::onCommsConnected(const QString& port)
{
    updateHardwareToolbarState(true);
    if (m_connectBtn) {
        m_connectBtn->setText("Disconnect");
        m_connectBtn->setToolTip(tr("Close the connection to the board"));
        const auto& theme = ThemeManager::instance()->currentTheme();
        m_connectBtn->setStyleSheet(QString("background-color: %1; color: %2; border: 1px solid %3; font-weight: bold;")
            .arg(theme.surfaceVariantBg.name(), theme.textPrimary.name(), theme.primaryAccent.name()));
    }
    updateBoardStatus();
    if (m_consolePanel) {
        m_consolePanel->logInfo(QString("Connected to target device on %1 @ 115200 baud.").arg(port));
    }
}

void HardwareController::onCommsDisconnected()
{
    updateHardwareToolbarState(false);
    if (m_connectBtn) {
        m_connectBtn->setText("Connect");
        m_connectBtn->setToolTip(tr("Connect to target microcontroller"));
        m_connectBtn->setStyleSheet("");
    }
    if (m_monitorAction) {
        m_monitorAction->setChecked(false);
    }
    if (m_boardPanel) m_boardPanel->clearLiveBoard();
    updateBoardStatus();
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
    updateBoardStatus();

    // Update target slot selector in Hardware Toolbar
    if (m_slotCombo) {
        int currentChoice = m_slotCombo->currentData().toInt();
        m_slotCombo->blockSignals(true);
        m_slotCombo->clear();
        m_slotCombo->addItem("Auto (Safe Slot)", -1);

        int numSlots = profile.limits().configSlots;
        if (numSlots <= 0) numSlots = 1;
        int active = profile.activeSlot();

        for (int i = 0; i < numSlots; ++i) {
            if (i == active) {
                m_slotCombo->addItem(QString("Slot %1 (Running)").arg(i), i);
                if (numSlots > 1) m_slotCombo->setItemData(i + 1, 0, Qt::UserRole - 1); // can't be chosen
            } else {
                m_slotCombo->addItem(QString("Slot %1").arg(i), i);
            }
        }

        int idx = (currentChoice == active && numSlots > 1) ? 0 : m_slotCombo->findData(currentChoice);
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
        if (m_boardPanel) {
            for (const QString& difference : BoardMatch::compare(m_boardPanel->currentProfile(), profile).differences) {
                m_consolePanel->logWarning(difference);
            }
        }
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
