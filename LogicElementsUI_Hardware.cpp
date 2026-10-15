#include "stdafx.h"
#include "LogicElementsUI.h"
#include "src/compiler/CircuitCompiler.h"
#include "src/comms/BoardComms.h"
#include "src/boards/BoardProfile.h"
#include "src/boards/BoardPanel.h"
#include "src/panels/ConsolePanel.h"
#include "src/viewers/InteractiveDisassemblyViewer.h"
#include "src/models/ProjectModel.h"
#include "src/models/NodeGraph.h"
#include "src/nodes/NodeBase.h"
#include "src/nodes/NodePin.h"
#include "src/nodes/NodeConnection.h"
#include "src/canvas/NodeGraphicsScene.h"
#include "src/canvas/NodeGraphicsView.h"
#include "src/styles/ThemeManager.h"
#include <QtWidgets/QProgressBar>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QTextEdit>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QApplication>
#include <QtGui/QTextCursor>
#include <QtCore/QProcess>
#include <QtCore/QDir>
#include <QtCore/QFile>

void LogicElementsUI::compileCircuit()
{
    // Collect all nodes and connections across all open project sheets
    QList<NodeBase*> allNodes;
    QList<NodeConnection*> allConnections;

    for (int i = 0; i < m_tabWidget->count(); ++i) {
        QWidget* w = m_tabWidget->widget(i);
        if (w && w->property("isModuleTab").toBool()) continue;
        NodeGraphicsView* view = qobject_cast<NodeGraphicsView*>(w);
        if (view && view->scene()) {
            for (QGraphicsItem* item : view->scene()->items()) {
                NodeBase* n = dynamic_cast<NodeBase*>(item);
                if (n && !allNodes.contains(n)) {
                    allNodes.append(n);
                }
                NodeConnection* c = dynamic_cast<NodeConnection*>(item);
                if (c && !allConnections.contains(c)) {
                    allConnections.append(c);
                }
            }
        }
    }

    if (allNodes.isEmpty()) {
        m_consolePanel->logWarning("Cannot compile: No elements found in project sheets.");
        return;
    }

    m_consolePanel->logInfo(QString("Compiling project (%1 sheet%2, %3 elements, %4 connections)...")
        .arg(m_tabWidget->count())
        .arg(m_tabWidget->count() == 1 ? "" : "s")
        .arg(allNodes.size())
        .arg(allConnections.size()));

    int opt = m_projectModel ? m_projectModel->optLevel() : 2;
    int scanRate = m_projectModel ? m_projectModel->scanRateHz() : 0;
    int safetyMargin = m_projectModel ? m_projectModel->safetyMarginPct() : 150;
    CompileResult res = m_compiler->compile(
        allNodes,
        allConnections,
        m_boardPanel->currentProfile(),
        opt,
        m_projectModel ? m_projectModel->pinAliases() : QMap<QString, QString>{},
        {},
        scanRate,
        safetyMargin,
        m_projectModel ? m_projectModel->eventRecorderConfig() : EventRecorderConfig{},
        m_projectModel ? m_projectModel->serConfig() : SerConfig{},
        m_projectModel);

    // Update board panel usage bars
    bool usesProt = false, usesBus = false, usesDsp = false, usesComplex = (res.complexCount > 0);
    int dspCount = 0;
    for (NodeBase* n : allNodes) {
        if (!n) continue;
        QString t = n->nodeType().toUpper();
        if (t == "PID" || t == "OVERCURRENT" || t == "OVERCURRENT_51" || t == "PHASOR_1P" || t == "PHASOR_3P" || t == "FREQ_EST" || t == "SYM_COMP" || t == "DIFF_87" || t == "DIST_21" || t == "PHASE_COMP") usesProt = true;
        if (t == "I2C" || t == "SPI") usesBus = true;
        if (t.contains("FILTER") || t == "MOVING_AVG" || t == "RATE_LIMITER" || t == "DEADBAND" || t == "WASHOUT" || t == "PEAK_DETECTOR" || t == "RMS" || t == "MEDIAN" || t == "DERIVATIVE" || t == "ZERO_CROSSING" || t == "LUT_1D" || t == "LUT" || t == "TOTALIZER" || t == "MIN_MAX_HOLD") {
            usesDsp = true;
            dspCount++;
        }
        if (t == "COMPLEXREGISTER" || t == "COMPLEX_REGISTER" || t == "RECT2POLAR" || t == "POLAR2RECT" || t == "PHASOR_SHIFT" || t == "PHASOR_1P" || t == "PHASOR_3P" || t == "OVERCURRENT" || t == "OVERCURRENT_51" || t == "SYM_COMP" || t == "DIFF_87" || t == "DIST_21" || t == "PHASE_COMP") {
            usesComplex = true;
        }
    }
    int nvramBytes = m_projectModel ? static_cast<int>(m_projectModel->calculateTotalNvramBytes()) : 0;
    m_boardPanel->updateUsage(res.dinCount, res.doutCount, res.boolRegCount, res.floatCount,
                              res.timerCount, res.counterCount, res.binaryData.size(),
                              usesProt, usesBus, res.ainCount,
                              res.intCount, res.complexCount, res.totalRamWorkspaceBytes,
                              usesDsp, dspCount, usesComplex, nvramBytes);

    QMap<QString, QString> allAliases;
    if (m_projectModel) {
        allAliases = m_projectModel->pinAliases();
    }
    if (m_boardPanel) {
        const auto& prof = m_boardPanel->currentProfile();
        for (const auto& pin : prof.inputPins()) {
            if (!pin.alias.isEmpty() && !allAliases.contains(pin.address)) {
                allAliases[pin.address] = pin.alias;
            }
        }
        for (const auto& pin : prof.outputPins()) {
            if (!pin.alias.isEmpty() && !allAliases.contains(pin.address)) {
                allAliases[pin.address] = pin.alias;
            }
        }
        for (const auto& pin : prof.analogPins()) {
            if (!pin.alias.isEmpty() && !allAliases.contains(pin.address)) {
                allAliases[pin.address] = pin.alias;
            }
        }
        for (const auto& pin : prof.analogOutputPins()) {
            if (!pin.alias.isEmpty() && !allAliases.contains(pin.address)) {
                allAliases[pin.address] = pin.alias;
            }
        }
    }

    if (res.success) {
        if (m_boardPanel && res.abstractCycles > 0) {
            quint32 scanPeriodUs = 0;
            if (res.scanRateHz > 0) {
                scanPeriodUs = static_cast<quint32>(1000000 / res.scanRateHz);
            }
            quint32 worstCaseUs = static_cast<quint32>(qMax(0.0, res.estimatedExecUs));
            quint32 marginUs = (scanPeriodUs > worstCaseUs) ? (scanPeriodUs - worstCaseUs) : 0;
            quint16 marginPct = (scanPeriodUs > 0) ? static_cast<quint16>(marginUs * 100 / scanPeriodUs) : 0;
            bool feasible = (scanPeriodUs == 0) || (worstCaseUs <= scanPeriodUs);
            m_boardPanel->updateTimingReport(scanPeriodUs, worstCaseUs, marginUs,
                                             res.abstractCycles, marginPct,
                                             static_cast<quint16>(res.safetyMarginPct), feasible);
        }

        m_latestBinary = res.binaryData;
        m_latestCHeader = res.cHeaderCode;
        m_disasmText->setDisassembly(res.disassemblyText, allAliases);
        m_disasmDock->raise();

        QString optMsg;
        if (res.eliminatedInstructions > 0 || res.eliminatedRegisters > 0) {
            optMsg = QString(" [Optimized: -%1 instrs, -%2 regs]").arg(res.eliminatedInstructions).arg(res.eliminatedRegisters);
        }
        QString timingMsg;
        if (res.abstractCycles > 0) {
            timingMsg = QString(" | Timing: %1 abstract cycles").arg(res.abstractCycles);
            if (res.estimatedExecUs > 0.0) {
                timingMsg += QString(", est. scan %1 µs").arg(res.estimatedExecUs, 0, 'f', 1);
            }
            if (res.scanRateHz > 0) {
                double periodUs = 1000000.0 / res.scanRateHz;
                double marginUs = periodUs - res.estimatedExecUs;
                timingMsg += QString(" (Fixed %1 Hz, %2 µs period, margin: %3 µs / %4%)")
                             .arg(res.scanRateHz)
                             .arg(periodUs, 0, 'f', 1)
                             .arg(marginUs, 0, 'f', 1)
                             .arg(marginUs > 0 ? (marginUs / periodUs * 100.0) : 0.0, 0, 'f', 1);
            }
        }
        QString crcStr = QString("%1").arg(res.crc32, 8, 16, QChar('0')).toUpper();
        m_consolePanel->logInfo(QString("Compilation SUCCEEDED (-O%1): %2 instructions, %3 bytes (.lebin), CRC32: 0x%4%5%6")
                                .arg(opt)
                                .arg(res.instructionCount).arg(res.binaryData.size())
                                .arg(crcStr)
                                .arg(optMsg)
                                .arg(timingMsg));

        QString containerType = res.isChunkedContainer ? "v13 Chunked Container (LEB2)" : "v12 Flat Container (LEB1)";
        QString secMsg = res.isSigned ? QString(" | Signed [Ed25519: %1...]").arg(res.signatureHex.left(16)) : " | Unsigned";
        QString mrMsg = res.multiRateEnabled ? QString(" | Multi-Rate: Fast (%1 instrs), Med (/%2), Slow (/%3)").arg(res.rateFastCount).arg(res.rateMedDiv).arg(res.rateSlowDiv) : "";
        m_consolePanel->logInfo(QString("  Container Format: %1%2%3").arg(containerType, secMsg, mrMsg));

        if (m_boardPanel) {
            m_boardPanel->updateSecurityStatus(res.isSigned, res.isChunkedContainer);
            m_boardPanel->updateMultiRateCadence(res.multiRateEnabled, res.scanRateHz, res.rateMedDiv, res.rateSlowDiv);
        }
        for (const QString& w : res.warnings) {
            m_consolePanel->logWarning((w.startsWith("Warning:") || w.startsWith("[")) ? w : QString("Warning: %1").arg(w));
        }
        m_statusLabel->setText(QString("Compiled (-O%1): %2 instructions, CRC32: 0x%3%4")
                               .arg(opt)
                               .arg(res.instructionCount).arg(crcStr)
                               .arg(optMsg));
    } else {
        m_latestBinary.clear();
        m_latestCHeader.clear();
        m_disasmText->setDisassembly(res.disassemblyText, allAliases);

        m_consoleDock->show();
        m_consoleDock->raise();

        m_consolePanel->logError(QString("COMPILATION FAILED [%1 | -O%2]:")
                                 .arg(m_boardPanel->currentProfile().name())
                                 .arg(opt));

        QStringList errLines = res.errorMessage.split('\n', Qt::SkipEmptyParts);
        for (const QString& line : errLines) {
            m_consolePanel->logError(QString("  [Error] %1").arg(line.trimmed()));
        }

        for (const QString& w : res.warnings) {
            m_consolePanel->logWarning(QString("  [Warning] %1").arg(w.trimmed()));
        }

        m_consolePanel->logInfo(QString("  Circuit Scope: %1 sheet%2, %3 elements, %4 connections | Target: %5 (%6)")
                                .arg(m_tabWidget->count())
                                .arg(m_tabWidget->count() == 1 ? "" : "s")
                                .arg(allNodes.size())
                                .arg(allConnections.size())
                                .arg(m_boardPanel->currentProfile().name())
                                .arg(m_boardPanel->currentProfile().targetArch()));

        QStringList budgetErrors;
        if (!m_boardPanel->currentProfile().validateCircuit(
                res.dinCount, res.doutCount, res.boolRegCount, res.floatCount,
                res.timerCount, res.counterCount, res.binaryData.size(),
                usesProt, usesBus, budgetErrors, res.ainCount, usesDsp, dspCount,
                res.complexCount, res.intCount, res.totalRamWorkspaceBytes, usesComplex,
                res.abstractCycles, res.scanRateHz, res.safetyMarginPct)) {
            for (const QString& bErr : budgetErrors) {
                m_consolePanel->logError(QString("  [Hardware Budget Exceeded] %1").arg(bErr));
            }
        }

        m_statusLabel->setText(QString("Compilation FAILED (-O%1) — See System Log for details").arg(opt));
    }
}

void LogicElementsUI::uploadCircuit()
{
    if (!m_comms->isConnected()) {
        QMessageBox::warning(this, "Upload", "Target microcontroller is not connected. Please select a serial port and connect first.");
        return;
    }

    compileCircuit();
    if (m_latestBinary.isEmpty()) {
        m_consolePanel->logError("Upload aborted: compile produced no binary.");
        return;
    }

    int targetSlot = -1;
    if (m_slotCombo) {
        targetSlot = m_slotCombo->currentData().toInt();
    }

    // Check if user explicitly selected the currently active slot
    if (targetSlot >= 0 && m_boardPanel) {
        int activeSlot = m_boardPanel->currentProfile().activeSlot();
        if (targetSlot == activeSlot) {
            int numSlots = m_boardPanel->currentProfile().limits().configSlots;
            int safeSlot = (numSlots > 1) ? ((activeSlot + 1) % numSlots) : 1;
            QMessageBox::StandardButton reply = QMessageBox::warning(
                this,
                "Active Slot Selected",
                QString("Slot %1 is currently the active running configuration on the microcontroller.\n\n"
                        "The microcontroller protects active execution by rejecting uploads into the active slot.\n\n"
                        "Would you like to automatically upload to safe Slot %2 instead?")
                    .arg(targetSlot).arg(safeSlot),
                QMessageBox::Yes | QMessageBox::Cancel,
                QMessageBox::Yes
            );
            if (reply == QMessageBox::Yes) {
                targetSlot = -1; // Auto-select safe slot
                if (m_slotCombo) {
                    m_slotCombo->setCurrentIndex(0); // Switch combo to Auto
                }
            } else {
                m_consolePanel->logWarning("Upload cancelled by user: active slot selected.");
                return;
            }
        }
    }

    m_uploadProgressBar->setValue(0);
    m_uploadProgressBar->setVisible(true);
    m_comms->uploadProgram(m_latestBinary, targetSlot);
}

void LogicElementsUI::onRefreshPortsClicked()
{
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

void LogicElementsUI::onConnectClicked()
{
    if (m_comms->isConnected()) {
        m_comms->disconnectFromPort();
    } else {
        QString port = m_portCombo->currentText();
        if (port.isEmpty() || port.contains("No COM")) {
            QMessageBox::information(this, "Connect", "No serial port available.");
            return;
        }
        m_comms->connectToPort(port, 115200);
    }
}

void LogicElementsUI::onQueryBoardClicked()
{
    if (!m_comms->isConnected()) {
        m_consolePanel->logWarning("Cannot query board: Not connected.");
        return;
    }
    m_consolePanel->logInfo("Querying board capabilities over UART (LE_CMD_GET_CAPS)...");
    m_comms->queryCapabilities();
}

void LogicElementsUI::onRunClicked()
{
    if (m_comms->isConnected()) {
        m_comms->startPLC();
        m_consolePanel->logInfo("Sent RUN command to PLC scan loop.");
    }
}

void LogicElementsUI::onStopClicked()
{
    if (m_comms->isConnected()) {
        m_comms->stopPLC();
        m_consolePanel->logInfo("Sent STOP command to PLC scan loop.");
    }
}

void LogicElementsUI::onResetClicked()
{
    if (m_comms->isConnected()) {
        m_comms->resetPLC();
        m_consolePanel->logInfo("Sent RESET command to clear process image.");
    }
}

void LogicElementsUI::onToggleLiveMonitoring(bool checked)
{
    if (checked && !m_comms->isConnected()) {
        QMessageBox::information(this, "Telemetry", "Connect to microcontroller first to stream live telemetry.");
        m_monitorAction->setChecked(false);
        return;
    }
    m_comms->setLiveMonitoringEnabled(checked, 100);
    m_consolePanel->logInfo(checked ? "Live telemetry monitoring STARTED." : "Live telemetry monitoring STOPPED.");
}

void LogicElementsUI::onSendTerminalCommand()
{
    QString cmd = m_terminalInput->text().trimmed();
    if (cmd.isEmpty()) return;

    m_comms->sendCliCommand(cmd);
    m_terminalInput->clear();
}

void LogicElementsUI::runSilSimulation()
{
    compileCircuit();
    if (m_latestBinary.isEmpty()) {
        m_consolePanel->logError("SIL Simulation aborted: circuit compilation failed or produced no binary.");
        return;
    }

    QString cliPath = BoardComms::findCliExecutable();
    if (cliPath.isEmpty() || !QFile::exists(cliPath)) {
        m_consolePanel->logError("SIL Simulation aborted: canonical LogicElements CLI 'le.exe' not found.");
        return;
    }

    QString tempBinPath = QDir::temp().filePath("le_sil_sim.lebin");
    QFile f(tempBinPath);
    if (!f.open(QIODevice::WriteOnly)) {
        m_consolePanel->logError(QString("SIL Simulation aborted: cannot write temporary binary '%1'.").arg(tempBinPath));
        return;
    }
    f.write(m_latestBinary);
    f.close();

    m_consolePanel->logInfo(QString("Starting Software-In-The-Loop (SIL) Desktop Simulation (50 cycles)..."));
    m_consoleDock->show();
    m_consoleDock->raise();

    QProcess* proc = new QProcess(this);
    connect(proc, &QProcess::readyReadStandardOutput, this, [this, proc]() {
        QString out = QString::fromUtf8(proc->readAllStandardOutput());
        QStringList lines = out.split('\n', Qt::SkipEmptyParts);
        for (const QString& line : lines) {
            m_consolePanel->logInfo(QString("[SIL Sim] %1").arg(line.trimmed()));
        }
    });
    connect(proc, &QProcess::readyReadStandardError, this, [this, proc]() {
        QString err = QString::fromUtf8(proc->readAllStandardError());
        QStringList lines = err.split('\n', Qt::SkipEmptyParts);
        for (const QString& line : lines) {
            m_consolePanel->logError(QString("[SIL Sim] %1").arg(line.trimmed()));
        }
    });
    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this, [this, proc, tempBinPath](int exitCode) {
        if (exitCode == 0) {
            m_consolePanel->logInfo("Software-In-The-Loop (SIL) simulation completed successfully.");
        } else {
            m_consolePanel->logWarning(QString("Software-In-The-Loop (SIL) simulation exited with code %1.").arg(exitCode));
        }
        QFile::remove(tempBinPath);
        proc->deleteLater();
    });

    QStringList args;
    args << "sim" << tempBinPath << "50";
    proc->start(cliPath, args);
}

void LogicElementsUI::onCommsConnected(const QString& port)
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

void LogicElementsUI::onCommsDisconnected()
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

void LogicElementsUI::onCommsError(const QString& error)
{
    if (m_consolePanel) {
        m_consolePanel->logError(QString("Serial Comms Error: %1").arg(error));
    }
}

void LogicElementsUI::onCapsReceived(const BoardProfile& profile)
{
    if (m_boardPanel) {
        m_boardPanel->showDiscoveredBoard(profile);
    }
    syncCustomNodesFromProfile(profile);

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

void LogicElementsUI::onUploadProgress(int percent, const QString& message)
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

void LogicElementsUI::onUploadFinished(bool success, const QString& message)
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
    if (isVisible()) {
        if (success) {
            QMessageBox::information(this, "Upload Complete", message);
        } else {
            QMessageBox::critical(this, "Upload Error", message);
        }
    }
}

void LogicElementsUI::onProcessImageUpdated(const QByteArray& din, const QByteArray& dout, const QByteArray& boolRegs)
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

void LogicElementsUI::onCliOutputReceived(const QString& text)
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
