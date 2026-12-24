#include "stdafx.h"
#include "HardwareController.h"
#include "CompilationController.h"
#include "../comms/BoardComms.h"
#include "../boards/BoardPanel.h"
#include "../compiler/ElementExpansion.h"
#include "../panels/ConsolePanel.h"
#include "../utils/FormatBytes.h"
#include <QtWidgets/QWidget>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QProgressBar>
#include <QtCore/QProcess>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>

void HardwareController::uploadCircuit()
{
    if (!isConnected()) {
        if (m_parentWindow) QMessageBox::warning(m_parentWindow, "Upload", "Target microcontroller is not connected. Please select a serial port and connect first.");
        return;
    }

    if (!m_compilation) return;
    const CompileResult program = m_compilation->compileCircuit();
    const QByteArray& binary = program.binaryData;
    if (!program.success || binary.isEmpty()) {
        logError("Upload aborted: compile produced no binary.");
        return;
    }

    const int slot = resolveTargetSlot(m_boardWindow->slotCombo() ? m_boardWindow->slotCombo()->currentData().toInt() : -1);
    BoardMatch match = checkProgram(program);
    if (isTargetSlotRunning(slot) && m_comms->lastProfile().limits().configSlots > 1) {
        match.problems << tr("The board is running slot %1. Choose another slot.").arg(slot);
    }
    if (!match.problems.isEmpty()) {
        for (const QString& problem : match.problems) logError(tr("Upload aborted: %1").arg(problem));
        if (m_parentWindow && m_parentWindow->isVisible()) {
            QMessageBox::critical(m_parentWindow, tr("Upload"),
                                  tr("This program can't go on the connected board.\n\n%1").arg(match.problems.join("\n")));
        }
        return;
    }

    const UploadChoice choice = askHowToUpload(program, slot, match.differences);
    if (choice == UploadChoice::Cancel) {
        logInfo(tr("Upload cancelled."));
        return;
    }

    if (hasSafeOutputs(binary) && !m_comms->lastProfile().features().safeOutputs) {
        logWarning(tr("The firmware of this board ignores safe states. When the program stops, its outputs keep their last value. Update the firmware."));
    }

    m_boardWindow->progressBar()->setValue(0);
    m_boardWindow->progressBar()->setVisible(true);
    m_comms->uploadProgram(binary, slot, choice == UploadChoice::StoreAndRun);
}

BoardMatch HardwareController::checkProgram(const CompileResult& program) const
{
    const BoardProfile project = m_panels.board ? m_panels.board->currentProfile() : BoardProfile();
    BoardProfile connected = m_comms->lastProfile();
    BoardMatch match = BoardMatch::compare(project, connected);
    match.checkCustomElements(program, connected);
    if (program.memory.eventRecorder > 0 && !connected.features().eventRecorder) {
        match.differences << tr("This board has no event recorder, so it won't record anything.");
    }
    if (program.memory.ser > 0 && !connected.features().ser) {
        match.differences << tr("The firmware of this board keeps no sequence of events, so it won't list the changes of your marked signals.");
    }

    // The board doesn't say these. The compiler has already checked them against the project's board.
    BoardLimits limits = connected.limits();
    limits.dspFilters = project.limits().dspFilters;
    limits.analogOutputs = project.limits().analogOutputs;
    limits.nsPerAbstractCycle = project.limits().nsPerAbstractCycle;
    connected.setLimits(limits);
    match.problems << m_compilation->conflictsWith(connected);
    if (program.binaryData.size() > BoardComms::MAX_UPLOAD_BYTES) {
        match.problems << tr("The program has %1 bytes. The protocol can transfer %2 at most.")
                              .arg(program.binaryData.size()).arg(BoardComms::MAX_UPLOAD_BYTES);
    }
    return match;
}

HardwareController::UploadChoice HardwareController::askHowToUpload(const CompileResult& program, int slot, const QStringList& differences)
{
    const BoardProfile& board = m_comms->lastProfile();
    const bool onlySlot = board.limits().configSlots <= 1;

    QMessageBox box(m_parentWindow);
    box.setObjectName("uploadDialog");
    box.setWindowTitle(tr("Upload"));
    box.setIcon(differences.isEmpty() ? QMessageBox::Question : QMessageBox::Warning);
    box.setText(tr("Upload %1 to %2?").arg(LogicElements::formatBytes(static_cast<int>(program.binaryData.size())), board.name()));

    QString info;
    if (!differences.isEmpty()) {
        info = tr("This may be the wrong board:") + "\n";
        for (const QString& difference : differences) info += QStringLiteral("\u2022 ") + difference + "\n";
        info += "\n";
    }
    info += onlySlot
        ? tr("This board has only one slot. The upload replaces the program in it. The board stops for a moment, and then runs the new one.")
        : tr("The program goes to slot %1. The one in slot %2 stays as it is, and the board keeps using it unless you choose Store and Run.").arg(slot).arg(board.activeSlot());
    info += "\n\n" + tr("When a program starts, the outputs can change at once.");
    box.setInformativeText(info);

    QPushButton* store = onlySlot ? nullptr : box.addButton(tr("Store Only"), QMessageBox::AcceptRole);
    QPushButton* run = box.addButton(onlySlot ? tr("Replace and Run") : tr("Store and Run"), QMessageBox::AcceptRole);
    QPushButton* cancel = box.addButton(QMessageBox::Cancel);
    box.setDefaultButton(store && differences.isEmpty() ? store : cancel);
    box.setEscapeButton(cancel);
    box.exec();
    if (box.clickedButton() == run) return UploadChoice::StoreAndRun;
    return store && box.clickedButton() == store ? UploadChoice::Store : UploadChoice::Cancel;
}

void HardwareController::runSilSimulation()
{
    if (!m_compilation) return;
    m_compilation->compileCircuit();
    const QByteArray& binary = m_compilation->latestBinary();
    if (binary.isEmpty()) {
        logError("SIL Simulation aborted: circuit compilation failed or produced no binary.");
        return;
    }

    QString cliPath = BoardComms::findCliExecutable();
    if (cliPath.isEmpty() || !QFile::exists(cliPath)) {
        logError(QString("SIL Simulation aborted: canonical LogicElements CLI '%1' not found.").arg(BoardComms::cliName()));
        return;
    }

    QString tempBinPath = QDir::temp().filePath("le_sil_sim.lebin");
    QFile f(tempBinPath);
    if (!f.open(QIODevice::WriteOnly)) {
        logError(QString("SIL Simulation aborted: cannot write temporary binary '%1'.").arg(tempBinPath));
        return;
    }
    f.write(binary);
    f.close();

    logInfo("Starting Software-In-The-Loop (SIL) Desktop Simulation (50 cycles)...");

    QProcess* proc = new QProcess(this);
    connect(proc, &QProcess::readyReadStandardOutput, this, [this, proc]() {
        QString out = QString::fromUtf8(proc->readAllStandardOutput());
        QStringList lines = out.split('\n', Qt::SkipEmptyParts);
        for (const QString& line : lines) {
            logInfo(QString("[SIL Sim] %1").arg(line.trimmed()));
        }
    });
    connect(proc, &QProcess::readyReadStandardError, this, [this, proc]() {
        QString err = QString::fromUtf8(proc->readAllStandardError());
        QStringList lines = err.split('\n', Qt::SkipEmptyParts);
        for (const QString& line : lines) {
            logError(QString("[SIL Sim] %1").arg(line.trimmed()));
        }
    });
    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this, [this, proc, tempBinPath](int exitCode) {
        if (exitCode == 0) {
            logInfo("Software-In-The-Loop (SIL) simulation completed successfully.");
        } else {
            logWarning(QString("Software-In-The-Loop (SIL) simulation exited with code %1.").arg(exitCode));
        }
        QFile::remove(tempBinPath);
        proc->deleteLater();
    });

    QStringList args;
    args << "sim" << tempBinPath << "50";
    proc->setWorkingDirectory(QFileInfo(cliPath).absolutePath());
    proc->start(cliPath, args);
}

void HardwareController::startSlot(int slot)
{
    if (!isConnected()) {
        logWarning(tr("Can't start a slot: no board is connected."));
        return;
    }
    const int running = m_comms->lastProfile().activeSlot();
    QMessageBox box(m_boardWindow->isVisible() ? m_boardWindow.get() : m_parentWindow);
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
    logInfo(tr("Asking the board to start the program in slot %1...").arg(slot));
    m_comms->activateSlot(static_cast<quint8>(slot));
}
