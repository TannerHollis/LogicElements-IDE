#include "stdafx.h"
#include "HardwareController.h"
#include "CompilationController.h"
#include "../comms/BoardComms.h"
#include "../compiler/ElementExpansion.h"
#include "../panels/ConsolePanel.h"
#include <QtWidgets/QWidget>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QProgressBar>
#include <QtCore/QProcess>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>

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

    if (m_consolePanel && hasSafeOutputs(binary) && !m_comms->lastProfile().features().safeOutputs) {
        m_consolePanel->logWarning(tr("The firmware of this board ignores safe states. When the program stops, its outputs keep their last value. Update the firmware."));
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
        if (m_consolePanel) m_consolePanel->logError(QString("SIL Simulation aborted: canonical LogicElements CLI '%1' not found.").arg(BoardComms::cliName()));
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
