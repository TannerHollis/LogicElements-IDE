#include "stdafx.h"
#include "HardwareController.h"
#include "CompilationController.h"
#include "SheetController.h"
#include "ToolBarManager.h"
#include "../boards/BoardPanel.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../comms/BoardComms.h"
#include "../models/ProjectModel.h"
#include "../nodes/NodeBase.h"
#include "../nodes/NodePin.h"
#include "../panels/ConsolePanel.h"
#include "../panels/PropertiesPanel.h"
#include "../styles/ThemeManager.h"
#include "../utils/TestRun.h"
#include "le_addr.h"
#include <QtGui/QAction>
#include <QtGui/QTextCursor>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QProgressBar>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QTextEdit>

HardwareController::HardwareController(QWidget* window, BoardComms* comms, ProjectModel* project, const IdePanels& panels,
                                       CompilationController* compilation, SheetController* sheets, ToolBarManager* toolBars, QObject* parent)
    : QObject(parent)
    , m_parentWindow(window)
    , m_comms(comms)
    , m_projectModel(project)
    , m_panels(panels)
    , m_compilation(compilation)
    , m_sheets(sheets)
    , m_toolBars(toolBars)
    , m_boardWindow(std::make_unique<BoardWindow>(window))
{
    connectBoardWindow();
    if (m_comms) connectComms();
    connectPanels();
    updateHardwareToolbarState(false);
}

HardwareController::~HardwareController() = default;

void HardwareController::connectBoardWindow()
{
    const BoardWindow* w = m_boardWindow.get();
    connect(w->refreshButton(), &QPushButton::clicked, this, &HardwareController::refreshPorts);
    connect(w->connectButton(), &QPushButton::clicked, this, &HardwareController::connectOrDisconnect);
    connect(w->readBoardButton(), &QPushButton::clicked, this, &HardwareController::queryBoard);
    connect(w->uploadButton(), &QPushButton::clicked, this, &HardwareController::uploadCircuit);
    connect(w->runButton(), &QPushButton::clicked, this, &HardwareController::runPLC);
    connect(w->stopButton(), &QPushButton::clicked, this, &HardwareController::stopPLC);
    connect(w->resetButton(), &QPushButton::clicked, this, &HardwareController::resetPLC);
    connect(w, &BoardWindow::startSlotRequested, this, &HardwareController::startSlot);
    if (m_compilation) {
        connect(w, &BoardWindow::compileRequested, m_compilation, &CompilationController::compileCircuit);
        connect(m_compilation, &CompilationController::compilationFinished, this, &HardwareController::updateBoardWindow);
        connect(m_compilation, &CompilationController::usageSynced, this, &HardwareController::updateBoardWindow);
    }
}

void HardwareController::connectComms()
{
    connect(m_comms, &BoardComms::connecting, this, &HardwareController::onCommsConnecting);
    connect(m_comms, &BoardComms::noAnswer, this, &HardwareController::onNoAnswer);
    connect(m_comms, &BoardComms::connected, this, &HardwareController::onCommsConnected);
    connect(m_comms, &BoardComms::disconnected, this, &HardwareController::onCommsDisconnected);
    connect(m_comms, &BoardComms::commsError, this, &HardwareController::onCommsError);
    connect(m_comms, &BoardComms::capsReceived, this, &HardwareController::onCapsReceived);
    connect(m_comms, &BoardComms::pulseRefused, this, &HardwareController::onPulseRefused);
    connect(m_comms, &BoardComms::uploadProgress, this, &HardwareController::onUploadProgress);
    connect(m_comms, &BoardComms::uploadFinished, this, &HardwareController::onUploadFinished);
    connect(m_comms, &BoardComms::slotActivated, this, [this](bool success, quint8, const QString& message) { onSlotActivated(success, message); });
    connect(m_comms, &BoardComms::timingReportReceived, this, &HardwareController::onTimingReport);
    connect(m_comms, &BoardComms::processImageUpdated, this, &HardwareController::onProcessImageUpdated);
    connect(m_comms, &BoardComms::cliOutputReceived, this, &HardwareController::onCliOutputReceived);
}

void HardwareController::connectPanels()
{
    if (m_panels.properties) connect(m_panels.properties, &PropertiesPanel::pulseRequested, this, &HardwareController::pulseOutput);
    if (m_panels.board) {
        connect(m_panels.board, &BoardPanel::switchSlotRequested, this, [this](int slot) {
            if (isConnected()) startSlot(slot);
            else logWarning("Cannot switch slot: Target microcontroller not connected.");
        });
        connect(m_panels.board, &BoardPanel::queryTimingRequested, this, &HardwareController::queryTiming);
    }
}

void HardwareController::shutDown()
{
    if (!m_comms) return;
    m_comms->disconnect(this);
    m_comms->setLiveMonitoringEnabled(false);
    if (m_comms->isConnected()) m_comms->disconnectFromPort();
}

bool HardwareController::isConnected() const { return m_comms && m_comms->isConnected(); }
void HardwareController::logInfo(const QString& message) const { if (m_panels.console) m_panels.console->logInfo(message); }
void HardwareController::logWarning(const QString& message) const { if (m_panels.console) m_panels.console->logWarning(message); }
void HardwareController::logError(const QString& message) const { if (m_panels.console) m_panels.console->logError(message); }

// --- What the user asks for

void HardwareController::refreshPorts()
{
    m_boardWindow->portCombo()->clear();
    if (isTestRun()) {
        m_boardWindow->portCombo()->addItem("No serial ports");
        return;
    }
    const QStringList ports = BoardComms::availablePorts();
    if (ports.isEmpty()) {
        m_boardWindow->portCombo()->addItem("No serial ports");
    } else {
        for (const QString& p : ports) {
            m_boardWindow->portCombo()->addItem(p, p);
        }
    }
}

void HardwareController::connectOrDisconnect()
{
    if (!m_comms) return;
    if (m_comms->isPortOpen()) { // also while it waits for an answer
        m_comms->disconnectFromPort();
    } else {
        const QString port = m_boardWindow->portCombo()->currentData().toString();
        if (port.isEmpty()) {
            if (m_parentWindow) QMessageBox::information(m_parentWindow, "Connect", "No serial port available.");
            return;
        }
        m_comms->connectToPort(port, 115200);
    }
}

void HardwareController::queryBoard()
{
    if (!isConnected()) {
        logWarning("Cannot query board: Not connected.");
        return;
    }
    logInfo("Querying board capabilities over UART (LE_CMD_GET_CAPS)...");
    m_comms->queryCapabilities();
}

void HardwareController::queryTiming()
{
    if (!isConnected()) {
        logWarning("Cannot query timing: Target board not connected.");
        return;
    }
    logInfo("Measuring live execution timing on microcontroller...");
    m_comms->queryTiming();
}

void HardwareController::runPLC()
{
    if (!isConnected()) return;
    m_comms->startPLC();
    logInfo("Sent RUN command to PLC scan loop.");
}

void HardwareController::stopPLC()
{
    if (!isConnected()) return;
    m_comms->stopPLC();
    logInfo("Sent STOP command to PLC scan loop.");
}

void HardwareController::resetPLC()
{
    if (!isConnected()) return;
    m_comms->resetPLC();
    logInfo("Sent RESET command to clear process image.");
}

void HardwareController::pulseOutput(const QString& address, float seconds)
{
    PinKind kind;
    int channel = 0;
    if (!BoardProfile::parsePinAddress(address, &kind, &channel) || kind != PinKind::DigitalOutput) {
        logWarning(tr("Pulse not sent: '%1' isn't a digital output.").arg(address));
        return;
    }
    if (!isConnected()) {
        logWarning(tr("Pulse not sent: no board is connected."));
        return;
    }
    const QString output = BoardProfile::pinAddress(kind, channel);
    if (!confirmPulse(output, seconds)) return;
    if (!m_comms->isConnected()) return; // the cable can come off while the question is open
    m_comms->pulseRegister(LE_ADDR_MAKE_DOUT(static_cast<quint16>(channel)), static_cast<quint32>(seconds * 1000.0f));
    logInfo(tr("Sent a pulse of %1 s to %2.").arg(seconds).arg(output));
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

void HardwareController::toggleLiveMonitoring(bool enabled)
{
    if (!m_comms) return;
    if (enabled && !m_comms->isConnected()) {
        if (m_parentWindow) QMessageBox::information(m_parentWindow, "Telemetry", "Connect to microcontroller first to stream live telemetry.");
        if (m_toolBars) m_toolBars->monitorAction()->setChecked(false);
        return;
    }
    m_comms->setLiveMonitoringEnabled(enabled, 100);
    logInfo(enabled ? "Live telemetry monitoring STARTED." : "Live telemetry monitoring STOPPED.");
}

void HardwareController::sendTerminalCommand()
{
    if (!m_panels.terminalInput || !m_comms) return;
    const QString cmd = m_panels.terminalInput->text().trimmed();
    if (cmd.isEmpty()) return;

    m_comms->sendCliCommand(cmd);
    m_panels.terminalInput->clear();
}

int HardwareController::resolveTargetSlot(int requestedSlot) const
{
    if (requestedSlot >= 0) return requestedSlot;
    return BoardComms::safeSlot(m_comms ? m_comms->lastProfile() : BoardProfile());
}

bool HardwareController::isTargetSlotRunning(int requestedSlot) const
{
    // Only the connected board knows which slot runs. The one in the config of the project means nothing.
    return isConnected() && resolveTargetSlot(requestedSlot) == m_comms->lastProfile().activeSlot();
}

// Note: uploadCircuit() and runSilSimulation() are in HardwareController_Upload.cpp,
// and what Connect & Upload and the toolbar say in HardwareController_Status.cpp.

// --- What the board answers

void HardwareController::onCommsConnecting(const QString& port)
{
    m_boardWindow->portCombo()->setEnabled(false);
    QPushButton* button = m_boardWindow->connectButton();
    button->setText(tr("Cancel"));
    button->setToolTip(tr("Stop waiting for an answer"));
    updateBoardStatus();
    logInfo(tr("Opened %1. Waiting for the board to answer...").arg(port));
    updateBoardWindow();
}

void HardwareController::onNoAnswer(const QString& port)
{
    const QString message = tr("Nothing on %1 answered as a LogicElements board.").arg(port);
    logError(message);
    if (m_parentWindow && m_parentWindow->isVisible()) {
        QMessageBox::warning(m_parentWindow, tr("Connect"),
                             message + tr("\n\nCheck that this is the right port, that the board has power, and that it has the LogicElements firmware."));
    }
}

void HardwareController::onCommsConnected(const QString& port)
{
    updateHardwareToolbarState(true);
    QPushButton* button = m_boardWindow->connectButton();
    button->setText("Disconnect");
    button->setToolTip(tr("Close the connection to the board"));
    const auto& theme = ThemeManager::instance()->currentTheme();
    button->setStyleSheet(QString("background-color: %1; color: %2; border: 1px solid %3; font-weight: bold;")
                              .arg(theme.surfaceVariantBg.name(), theme.textPrimary.name(), theme.primaryAccent.name()));
    updateBoardStatus();
    logInfo(QString("Connected to target device on %1 @ 115200 baud.").arg(port));
    updateBoardWindow();
}

void HardwareController::onCommsDisconnected()
{
    updateHardwareToolbarState(false);
    QPushButton* button = m_boardWindow->connectButton();
    button->setText("Connect");
    button->setToolTip(tr("Connect to target microcontroller"));
    button->setStyleSheet("");
    if (m_toolBars) m_toolBars->monitorAction()->setChecked(false);
    if (m_panels.board) m_panels.board->clearLiveBoard();
    updateBoardStatus();
    logInfo("Serial port disconnected.");
    updateBoardWindow();
}

void HardwareController::onCommsError(const QString& error)
{
    logError(QString("Serial Comms Error: %1").arg(error));
}

void HardwareController::onCapsReceived(const BoardProfile& profile)
{
    if (m_panels.board) m_panels.board->showDiscoveredBoard(profile);
    updateBoardStatus();
    offerSlots(profile);

    logInfo(QString("Discovered target hardware on serial: %1 (v%2, DIN:%3, DOUT:%4, AIN:%5, Floats:%6, Active Slot:%7)")
                .arg(profile.name()).arg(profile.firmwareVersion())
                .arg(profile.limits().digitalInputs).arg(profile.limits().digitalOutputs)
                .arg(profile.limits().analogInputs).arg(profile.limits().floats)
                .arg(profile.activeSlot()));
    if (m_panels.board) {
        for (const QString& difference : BoardMatch::compare(m_panels.board->currentProfile(), profile).differences) logWarning(difference);
    }
    updateBoardWindow();
}

void HardwareController::offerSlots(const BoardProfile& board)
{
    QComboBox* combo = m_boardWindow->slotCombo();
    const QSignalBlocker blocker(combo);
    const int chosen = combo->currentData().toInt();
    const int slotCount = qMax(1, board.limits().configSlots);
    const int active = board.activeSlot();

    combo->clear();
    combo->addItem("Auto (Safe Slot)", -1);
    for (int i = 0; i < slotCount; ++i) {
        combo->addItem(i == active ? QString("Slot %1 (Running)").arg(i) : QString("Slot %1").arg(i), i);
        if (i == active && slotCount > 1) combo->setItemData(i + 1, 0, Qt::UserRole - 1); // can't be chosen
    }
    const bool runsNow = chosen == active && slotCount > 1;
    combo->setCurrentIndex(runsNow ? 0 : qMax(0, combo->findData(chosen)));
}

void HardwareController::onUploadProgress(int percent, const QString& message)
{
    m_boardWindow->progressBar()->setValue(percent);
    if (m_toolBars) m_toolBars->statusLabel()->setText(message);
    logInfo(message);
    if (percent == 0 && !m_boardWindow->state().uploading) updateBoardWindow();
}

void HardwareController::onUploadFinished(bool success, const QString& message)
{
    updateBoardWindow(); // before the message box, which waits for the user
    m_boardWindow->progressBar()->setVisible(false);
    if (success) logInfo(QString("[SUCCESS] %1").arg(message));
    else logError(QString("[FAILED] %1").arg(message));
    if (m_parentWindow && m_parentWindow->isVisible()) {
        if (success) {
            QMessageBox::information(m_parentWindow, "Upload Complete", message);
        } else {
            QMessageBox::critical(m_parentWindow, "Upload Error", message);
        }
    }
}

void HardwareController::onSlotActivated(bool success, const QString& message)
{
    updateBoardWindow();
    if (success) {
        logInfo(QString("[SLOT] %1").arg(message));
        if (isConnected()) m_comms->queryCapabilities();
    } else {
        logError(QString("[SLOT ERROR] %1").arg(message));
        if (m_parentWindow && m_parentWindow->isVisible()) {
            QMessageBox::critical(m_parentWindow, "Slot Activation Error", message);
        }
    }
}

void HardwareController::onPulseRefused()
{
    logWarning(tr("The board refused the pulse. Its program has to run, because a stopped one keeps its outputs as they are."));
}

void HardwareController::onTimingReport(const LiveTimingReport& rep)
{
    // A measurement of the compiled circuit is kept with its numbers; of another circuit, it is only shown
    CompileStats stats = m_projectModel ? m_projectModel->compileStats() : CompileStats();
    if (stats.valid && m_panels.board && !m_panels.board->statisticsOutdated()) {
        stats.hasTiming = true;
        stats.measured = true;
        stats.measuredAt = QDateTime::currentDateTime();
        stats.scanPeriodUs = rep.scanPeriodUs; stats.worstCaseUs = rep.worstCaseUs; stats.marginUs = rep.marginUs;
        stats.abstractCycles = rep.abstractCycles; stats.marginPct = rep.marginPct;
        stats.safetyMarginPct = rep.safetyMarginPct; stats.feasible = rep.feasible;
        m_projectModel->setCompileStats(stats);
        m_projectModel->setModified(true);
        m_panels.board->showStatistics(stats, false);
    } else if (m_panels.board) {
        m_panels.board->updateTimingReport(rep.scanPeriodUs, rep.worstCaseUs, rep.marginUs,
                                           rep.abstractCycles, rep.marginPct, rep.safetyMarginPct, rep.feasible);
    }
    const QString period = rep.scanPeriodUs > 0 ? QString("%1 µs").arg(rep.scanPeriodUs) : "Continuous";
    const QString status = rep.scanPeriodUs == 0 ? "Continuous" : (rep.feasible ? "Timing OK" : "Timing Overrun");
    logInfo(QString("Live Timing: Loop Window: %1, Execution: %2 µs, Headroom: %3% (%4 µs), Steps: %5, Status: %6")
                .arg(period).arg(rep.worstCaseUs).arg(rep.marginPct).arg(rep.marginUs).arg(rep.abstractCycles).arg(status));
}

void HardwareController::onProcessImageUpdated(const QByteArray& din, const QByteArray& dout, const QByteArray& boolRegs)
{
    const NodeGraphicsScene* scene = m_sheets ? m_sheets->currentScene() : nullptr;
    if (!scene) return;

    for (QGraphicsItem* item : scene->items()) {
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
    QTextEdit* output = m_panels.terminalOutput;
    if (!output) return;
    if (text == "\b") {
        QTextCursor cur = output->textCursor();
        cur.deletePreviousChar();
        output->setTextCursor(cur);
    } else {
        output->moveCursor(QTextCursor::End);
        output->insertPlainText(text);
        output->ensureCursorVisible();
    }
}
