#include "stdafx.h"
#include "HardwareController.h"
#include "CompilationController.h"
#include "../comms/BoardComms.h"
#include "../boards/BoardPanel.h"
#include "../compiler/ElementExpansion.h"
#include "../panels/ConsolePanel.h"
#include "../simulation/SimulatedProgram.h"
#include "../utils/FormatBytes.h"
#include "../widgets/Messages.h"
#include <QtWidgets/QWidget>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QProgressBar>
#include <algorithm>
#include <array>

void HardwareController::uploadCircuit()
{
    if (!isConnected()) {
        if (m_parentWindow) Messages::warn(m_parentWindow, "Upload", "Target microcontroller is not connected. Please select a serial port and connect first.");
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
            Messages::error(m_parentWindow, tr("Upload"),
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

    Messages::Message question;
    question.name = "uploadDialog";
    question.icon = differences.isEmpty() ? Messages::Icon::Question : Messages::Icon::Warning;
    question.title = tr("Upload");
    question.text = tr("Upload %1 to %2?").arg(LogicElements::formatBytes(static_cast<int>(program.binaryData.size())), board.name());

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
    question.details = info;

    const QString store = tr("Store Only");
    const QString run = onlySlot ? tr("Replace and Run") : tr("Store and Run");
    question.buttons = onlySlot ? QStringList{run, "Cancel"} : QStringList{store, run, "Cancel"};
    question.defaultButton = !onlySlot && differences.isEmpty() ? store : QString("Cancel");
    const QString answer = Messages::ask(m_parentWindow, question);
    return answer == run ? UploadChoice::StoreAndRun : answer == store ? UploadChoice::Store : UploadChoice::Cancel;
}

void HardwareController::runSilSimulation()
{
    if (!m_compilation) return;
    m_compilation->compileCircuit();
    const QByteArray& binary = m_compilation->latestBinary();
    if (binary.isEmpty()) {
        logError(tr("There is nothing to simulate, because the circuit doesn't compile."));
        return;
    }
    constexpr int Scans = 50;
    logInfo(tr("Simulating %1 scans, with all inputs off...").arg(Scans));
    try {
        SimulatedProgram program(binary);
        std::array<bool, LE_MAX_DIGITAL_OUT> on{};
        for (int scan = 1; scan <= Scans; ++scan) {
            program.scan();
            for (int i = 0; i < int(on.size()); ++i) {
                const QString pin = QString("%DOUT%1").arg(i);
                const bool now = program.value(SimulatedProgram::placeOfPin(pin)).real() != 0.0;
                if (now != on[i]) logInfo(tr("[SIL Sim] Scan %1: %2 turns %3").arg(QString::number(scan), pin, now ? tr("on") : tr("off")));
                on[i] = now;
            }
        }
        const int stillOn = int(std::count(on.begin(), on.end(), true));
        logInfo(tr("[SIL Sim] The program ran without an error. Outputs that are on at the end: %1.").arg(stillOn));
    } catch (const std::exception& error) {
        logError("[SIL Sim] " + QString::fromUtf8(error.what()));
    }
}

void HardwareController::startSlot(int slot)
{
    if (!isConnected()) {
        logWarning(tr("Can't start a slot: no board is connected."));
        return;
    }
    const int running = m_comms->lastProfile().activeSlot();
    const QString start = tr("Start Slot %1").arg(slot);
    Messages::Message question;
    question.name = "startSlotDialog";
    question.icon = Messages::Icon::Warning;
    question.title = start;
    question.text = tr("Start the program in slot %1?").arg(slot);
    question.details = tr("The board stops the program in slot %1 and runs the one in slot %2 at once. Its outputs can change.")
                           .arg(running).arg(slot);
    question.buttons = {start, "Cancel"};
    question.defaultButton = "Cancel";
    if (Messages::ask(m_boardWindow->isVisible() ? m_boardWindow.get() : m_parentWindow, question) != start) return;
    logInfo(tr("Asking the board to start the program in slot %1...").arg(slot));
    m_comms->activateSlot(static_cast<quint8>(slot));
}
